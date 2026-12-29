// filepath: src/detail/tls.hpp
/**
 * @file tls.hpp
 * @brief Optional dual-backend TLS transport layer (Windows Schannel / POSIX OpenSSL)
 *        gated by -DHTTPLIB23_ENABLE_TLS (strictly zero-dependency when disabled).
 *        可選式雙後端 TLS 傳輸層（Windows Schannel / POSIX OpenSSL），
 *        透過 -DHTTPLIB23_ENABLE_TLS 啟用（預設關閉，維持零外部相依）。
 */
#pragma once

#include "platform.hpp"
#include "compat.hpp"

#if defined(HTTPLIB23_ENABLE_TLS)
    #if defined(HTTPLIB23_PLATFORM_WINDOWS) && !defined(HTTPLIB23_TLS_BACKEND_OPENSSL)
        #define HTTPLIB23_TLS_SCHANNEL 1
        #ifndef SECURITY_WIN32
            #define SECURITY_WIN32
        #endif
        #include <security.h>
        #include <schannel.h>
        #include <wincrypt.h>
        #pragma comment(lib, "secur32.lib")
        #pragma comment(lib, "crypt32.lib")
        #pragma comment(lib, "advapi32.lib")
    #else
        #define HTTPLIB23_TLS_OPENSSL 1
        #include <openssl/ssl.h>
        #include <openssl/err.h>
        #include <openssl/x509.h>
        #include <openssl/x509v3.h>
        #include <openssl/pem.h>
        #include <openssl/evp.h>
        #include <openssl/rsa.h>
        #include <openssl/bn.h>
    #endif
#endif

namespace httplib23 {

/// <summary>
/// Server-side TLS configuration supporting PEM (OpenSSL), PFX/CertStore (Schannel),
/// and ephemeral self-signed certificates for local testing.
/// 伺服器端 TLS 設定，支援 PEM（OpenSSL）、PFX/CertStore（Schannel）與測試用臨時自簽憑證。
/// </summary>
struct TlsServerOptions {
    bool enabled{false};
    std::string cert_file{};
    std::string key_file{};
    std::string cert_pem{};
    std::string key_pem{};
    std::string pfx_file{};
    std::string pfx_password{};
    std::string cert_subject{};
    bool generate_self_signed_for_test{false};
};

/// <summary>
/// Client-side TLS configuration controlling peer verification, CA bundle, and SNI.
/// 客戶端 TLS 設定，控制憑證驗證、CA 信任清單與 SNI 主機名稱。
/// </summary>
struct TlsClientOptions {
    bool enabled{false};
    bool verify_peer{true};
    std::string ca_file{};
    std::string sni_hostname{};
};

#if defined(HTTPLIB23_ENABLE_TLS)
namespace detail {

COMPAT_NODISCARD inline auto is_ip_address_literal(const std::string& host) noexcept -> bool {
    sockaddr_in a4{};
    sockaddr_in6 a6{};
    return (::inet_pton(AF_INET, host.c_str(), &a4.sin_addr) == 1) ||
           (::inet_pton(AF_INET6, host.c_str(), &a6.sin6_addr) == 1);
}

#if defined(HTTPLIB23_TLS_OPENSSL)

// ============================================================================
// OpenSSL Backend (Linux / macOS / optional Windows)
// ============================================================================

/// <summary>
/// Non-blocking memory-BIO OpenSSL server session safe across IOCP, epoll, kqueue, and io_uring.
/// 基於記憶體 BIO 之非阻塞 OpenSSL 伺服器工作階段，相容於 IOCP、epoll、kqueue 與 io_uring。
/// </summary>
class TlsServerSession final {
private:
    std::mutex m_mutex{};
    SSL* m_ssl{nullptr};
    BIO* m_rbio{nullptr};
    BIO* m_wbio{nullptr};
    bool m_handshake_done{false};
    std::string m_pending_plain{};

    auto drain_wbio_locked(std::string& out_to_wire) -> void {
        char buf[8192]{};
        while (true) {
            const int n = ::BIO_read(m_wbio, buf, static_cast<int>(sizeof(buf)));
            if (n > 0) {
                out_to_wire.append(buf, static_cast<std::size_t>(n));
            } else {
                break;
            }
        }
    }

    auto flush_pending_locked(std::string& out_to_wire) -> bool {
        if (m_pending_plain.empty()) return true;
        std::size_t off = 0u;
        while (off < m_pending_plain.size()) {
            const int chunk = static_cast<int>((m_pending_plain.size() - off) > 16384u ? 16384u : (m_pending_plain.size() - off));
            const int w = ::SSL_write(m_ssl, m_pending_plain.data() + off, chunk);
            if (w > 0) {
                off += static_cast<std::size_t>(w);
                drain_wbio_locked(out_to_wire);
            } else {
                const int err = ::SSL_get_error(m_ssl, w);
                if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) {
                    m_pending_plain.erase(0u, off);
                    return true;
                }
                return false;
            }
        }
        m_pending_plain.clear();
        return true;
    }

public:
    explicit TlsServerSession(SSL_CTX* ctx) noexcept {
        if (!ctx) return;
        m_ssl = ::SSL_new(ctx);
        if (!m_ssl) return;
        m_rbio = ::BIO_new(::BIO_s_mem());
        m_wbio = ::BIO_new(::BIO_s_mem());
        if (!m_rbio || !m_wbio) {
            if (m_rbio) ::BIO_free(m_rbio);
            if (m_wbio) ::BIO_free(m_wbio);
            ::SSL_free(m_ssl);
            m_ssl = nullptr;
            m_rbio = nullptr;
            m_wbio = nullptr;
            return;
        }
        ::SSL_set_bio(m_ssl, m_rbio, m_wbio);
        ::SSL_set_accept_state(m_ssl);
    }

    ~TlsServerSession() {
        if (m_ssl) {
            ::SSL_free(m_ssl);
            m_ssl = nullptr;
        }
    }

    TlsServerSession(const TlsServerSession&) = delete;
    auto operator=(const TlsServerSession&) -> TlsServerSession& = delete;

    COMPAT_NODISCARD auto is_valid() const noexcept -> bool { return m_ssl != nullptr; }

    COMPAT_NODISCARD auto is_handshake_complete() noexcept -> bool {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_handshake_done;
    }

    auto process_incoming(
        const char* data,
        const std::size_t len,
        std::string& out_to_wire,
        std::string& out_plaintext
    ) -> bool {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_ssl) return false;

        if (len > 0u) {
            std::size_t off = 0u;
            while (off < len) {
                const int chunk = static_cast<int>((len - off) > 65536u ? 65536u : (len - off));
                const int w = ::BIO_write(m_rbio, data + off, chunk);
                if (w <= 0) return false;
                off += static_cast<std::size_t>(w);
            }
        }

        if (!m_handshake_done) {
            const int rc = ::SSL_do_handshake(m_ssl);
            drain_wbio_locked(out_to_wire);
            if (rc == 1) {
                m_handshake_done = true;
                if (!flush_pending_locked(out_to_wire)) return false;
            } else {
                const int err = ::SSL_get_error(m_ssl, rc);
                if (err != SSL_ERROR_WANT_READ && err != SSL_ERROR_WANT_WRITE) {
                    return false;
                }
                return true;
            }
        }

        char buf[8192]{};
        while (true) {
            const int r = ::SSL_read(m_ssl, buf, static_cast<int>(sizeof(buf)));
            if (r > 0) {
                out_plaintext.append(buf, static_cast<std::size_t>(r));
                drain_wbio_locked(out_to_wire);
            } else {
                drain_wbio_locked(out_to_wire);
                const int err = ::SSL_get_error(m_ssl, r);
                if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) {
                    return true;
                }
                return false;
            }
        }
    }

    auto encrypt(const char* data, const std::size_t len, std::string& out_to_wire) -> bool {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_ssl) return false;
        if (!m_handshake_done) {
            m_pending_plain.append(data, len);
            return true;
        }
        std::size_t off = 0u;
        while (off < len) {
            const int chunk = static_cast<int>((len - off) > 16384u ? 16384u : (len - off));
            const int w = ::SSL_write(m_ssl, data + off, chunk);
            if (w > 0) {
                off += static_cast<std::size_t>(w);
                drain_wbio_locked(out_to_wire);
            } else {
                const int err = ::SSL_get_error(m_ssl, w);
                if (err == SSL_ERROR_WANT_READ || err == SSL_ERROR_WANT_WRITE) {
                    m_pending_plain.append(data + off, len - off);
                    return true;
                }
                return false;
            }
        }
        return true;
    }
};

/// <summary>
/// Owns OpenSSL SSL_CTX and creates per-connection TlsServerSession instances.
/// 持有 OpenSSL SSL_CTX 並建立每連線 TlsServerSession 實例。
/// </summary>
class TlsServerContext final {
private:
    SSL_CTX* m_ctx{nullptr};

    static auto generate_self_signed(SSL_CTX* ctx) noexcept -> bool {
        EVP_PKEY* pkey = nullptr;
#if OPENSSL_VERSION_NUMBER >= 0x30000000L
        pkey = ::EVP_RSA_gen(2048);
#else
        EVP_PKEY_CTX* pctx = ::EVP_PKEY_CTX_new_id(EVP_PKEY_RSA, nullptr);
        if (pctx) {
            if (::EVP_PKEY_keygen_init(pctx) > 0 && ::EVP_PKEY_CTX_set_rsa_keygen_bits(pctx, 2048) > 0) {
                (void)::EVP_PKEY_keygen(pctx, &pkey);
            }
            ::EVP_PKEY_CTX_free(pctx);
        }
#endif
        if (!pkey) return false;

        X509* x509 = ::X509_new();
        if (!x509) {
            ::EVP_PKEY_free(pkey);
            return false;
        }
        ::X509_set_version(x509, 2);
        ::ASN1_INTEGER_set(::X509_get_serialNumber(x509), 1);
        ::X509_gmtime_adj(::X509_get_notBefore(x509), 0);
        ::X509_gmtime_adj(::X509_get_notAfter(x509), 31536000L);
        ::X509_set_pubkey(x509, pkey);

        X509_NAME* name = ::X509_get_subject_name(x509);
        ::X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC, reinterpret_cast<const unsigned char*>("localhost"), -1, -1, 0);
        ::X509_set_issuer_name(x509, name);

        X509V3_CTX v3ctx{};
        X509V3_set_ctx_nodb(&v3ctx);
        X509V3_set_ctx(&v3ctx, x509, x509, nullptr, nullptr, 0);
        X509_EXTENSION* ext = ::X509V3_EXT_conf_nid(nullptr, &v3ctx, NID_subject_alt_name, "DNS:localhost,IP:127.0.0.1,IP:::1");
        if (ext) {
            ::X509_add_ext(x509, ext, -1);
            ::X509_EXTENSION_free(ext);
        }

        const bool ok = (::X509_sign(x509, pkey, ::EVP_sha256()) != 0) &&
                        (::SSL_CTX_use_certificate(ctx, x509) == 1) &&
                        (::SSL_CTX_use_PrivateKey(ctx, pkey) == 1) &&
                        (::SSL_CTX_check_private_key(ctx) == 1);

        ::X509_free(x509);
        ::EVP_PKEY_free(pkey);
        return ok;
    }

public:
    TlsServerContext() = default;
    ~TlsServerContext() {
        if (m_ctx) {
            ::SSL_CTX_free(m_ctx);
            m_ctx = nullptr;
        }
    }

    TlsServerContext(const TlsServerContext&) = delete;
    auto operator=(const TlsServerContext&) -> TlsServerContext& = delete;

    COMPAT_NODISCARD auto init(const TlsServerOptions& opts) noexcept -> bool {
        if (m_ctx) {
            ::SSL_CTX_free(m_ctx);
            m_ctx = nullptr;
        }
        m_ctx = ::SSL_CTX_new(::TLS_server_method());
        if (!m_ctx) return false;
        ::SSL_CTX_set_min_proto_version(m_ctx, TLS1_2_VERSION);

        if (!opts.cert_file.empty() && !opts.key_file.empty()) {
            if (::SSL_CTX_use_certificate_chain_file(m_ctx, opts.cert_file.c_str()) != 1 ||
                ::SSL_CTX_use_PrivateKey_file(m_ctx, opts.key_file.c_str(), SSL_FILETYPE_PEM) != 1 ||
                ::SSL_CTX_check_private_key(m_ctx) != 1) {
                return false;
            }
            return true;
        }
        if (!opts.cert_pem.empty() && !opts.key_pem.empty()) {
            BIO* cbio = ::BIO_new_mem_buf(opts.cert_pem.data(), static_cast<int>(opts.cert_pem.size()));
            BIO* kbio = ::BIO_new_mem_buf(opts.key_pem.data(), static_cast<int>(opts.key_pem.size()));
            X509* cert = cbio ? ::PEM_read_bio_X509(cbio, nullptr, nullptr, nullptr) : nullptr;
            EVP_PKEY* key = kbio ? ::PEM_read_bio_PrivateKey(kbio, nullptr, nullptr, nullptr) : nullptr;
            const bool ok = cert && key &&
                            (::SSL_CTX_use_certificate(m_ctx, cert) == 1) &&
                            (::SSL_CTX_use_PrivateKey(m_ctx, key) == 1) &&
                            (::SSL_CTX_check_private_key(m_ctx) == 1);
            if (cert) ::X509_free(cert);
            if (key) ::EVP_PKEY_free(key);
            if (cbio) ::BIO_free(cbio);
            if (kbio) ::BIO_free(kbio);
            return ok;
        }
        if (opts.generate_self_signed_for_test) {
            return generate_self_signed(m_ctx);
        }
        return false;
    }

    COMPAT_NODISCARD auto create_session() const -> std::unique_ptr<TlsServerSession> {
        if (!m_ctx) return nullptr;
        auto sess = std::make_unique<TlsServerSession>(m_ctx);
        return sess->is_valid() ? std::move(sess) : nullptr;
    }
};

/// <summary>
/// Blocking OpenSSL client TLS session compatible with httplib23::Client Keep-Alive pooling.
/// 阻塞式 OpenSSL 客戶端 TLS 工作階段，相容於 httplib23::Client Keep-Alive 連線池。
/// </summary>
class TlsClientSession final {
private:
    SSL_CTX* m_ctx{nullptr};
    SSL* m_ssl{nullptr};

public:
    TlsClientSession() = default;
    ~TlsClientSession() {
        close();
    }

    TlsClientSession(const TlsClientSession&) = delete;
    auto operator=(const TlsClientSession&) -> TlsClientSession& = delete;

    COMPAT_NODISCARD auto handshake(const socket_t sock, const std::string& host, const TlsClientOptions& opts) noexcept -> bool {
        close();
        m_ctx = ::SSL_CTX_new(::TLS_client_method());
        if (!m_ctx) return false;
        ::SSL_CTX_set_min_proto_version(m_ctx, TLS1_2_VERSION);

        const std::string target = opts.sni_hostname.empty() ? host : opts.sni_hostname;
        if (opts.verify_peer) {
            if (!opts.ca_file.empty()) {
                if (::SSL_CTX_load_verify_locations(m_ctx, opts.ca_file.c_str(), nullptr) != 1) {
                    close();
                    return false;
                }
            } else {
                (void)::SSL_CTX_set_default_verify_paths(m_ctx);
            }
            ::SSL_CTX_set_verify(m_ctx, SSL_VERIFY_PEER, nullptr);
        } else {
            ::SSL_CTX_set_verify(m_ctx, SSL_VERIFY_NONE, nullptr);
        }

        m_ssl = ::SSL_new(m_ctx);
        if (!m_ssl) {
            close();
            return false;
        }

        if (!is_ip_address_literal(target)) {
            (void)::SSL_set_tlsext_host_name(m_ssl, target.c_str());
        }
        if (opts.verify_peer) {
            if (is_ip_address_literal(target)) {
                X509_VERIFY_PARAM* param = ::SSL_get0_param(m_ssl);
                if (param) (void)::X509_VERIFY_PARAM_set1_ip_asc(param, target.c_str());
            } else {
                (void)::SSL_set1_host(m_ssl, target.c_str());
            }
        }

        ::SSL_set_fd(m_ssl, static_cast<int>(sock));
        if (::SSL_connect(m_ssl) != 1) {
            close();
            return false;
        }
        return true;
    }

    COMPAT_NODISCARD auto send_all(const socket_t /*sock*/, const string_view data) noexcept -> bool {
        if (!m_ssl) return false;
        std::size_t off = 0u;
        while (off < data.size()) {
            const int chunk = static_cast<int>((data.size() - off) > 16384u ? 16384u : (data.size() - off));
            const int n = ::SSL_write(m_ssl, data.data() + off, chunk);
            if (n <= 0) return false;
            off += static_cast<std::size_t>(n);
        }
        return true;
    }

    COMPAT_NODISCARD auto recv_some(const socket_t /*sock*/, char* buf, const std::size_t cap) noexcept -> ssize_t {
        if (!m_ssl) return -1;
        return static_cast<ssize_t>(::SSL_read(m_ssl, buf, static_cast<int>(cap)));
    }

    auto close() noexcept -> void {
        if (m_ssl) {
            (void)::SSL_shutdown(m_ssl);
            ::SSL_free(m_ssl);
            m_ssl = nullptr;
        }
        if (m_ctx) {
            ::SSL_CTX_free(m_ctx);
            m_ctx = nullptr;
        }
    }
};

#elif defined(HTTPLIB23_TLS_SCHANNEL)

// ============================================================================
// Windows Schannel Native Backend (Zero External Dependencies)
// ============================================================================

/// <summary>
/// Non-blocking buffer-based Windows Schannel server TLS session.
/// 基於緩衝區之非阻塞 Windows Schannel 伺服器 TLS 工作階段。
/// </summary>
class TlsServerSession final {
private:
    std::mutex m_mutex{};
    CredHandle* m_cred{nullptr};
    CtxtHandle m_ctxt{};
    bool m_has_ctxt{false};
    bool m_handshake_done{false};
    SecPkgContext_StreamSizes m_sizes{};
    std::string m_enc_in{};
    std::string m_pending_plain{};

    auto encrypt_locked(const char* data, const std::size_t len, std::string& out_to_wire) -> bool {
        std::size_t off = 0u;
        const std::size_t max_msg = (m_sizes.cbMaximumMessage > 0u) ? static_cast<std::size_t>(m_sizes.cbMaximumMessage) : 16384u;
        while (off < len) {
            const std::size_t chunk_len = ((len - off) > max_msg) ? max_msg : (len - off);
            const std::size_t total = static_cast<std::size_t>(m_sizes.cbHeader) + chunk_len + static_cast<std::size_t>(m_sizes.cbTrailer);
            std::string frame;
            frame.resize(total);
            std::memcpy(&frame[m_sizes.cbHeader], data + off, chunk_len);

            SecBuffer bufs[4]{};
            bufs[0].BufferType = SECBUFFER_STREAM_HEADER;
            bufs[0].cbBuffer = m_sizes.cbHeader;
            bufs[0].pvBuffer = &frame[0];

            bufs[1].BufferType = SECBUFFER_DATA;
            bufs[1].cbBuffer = static_cast<unsigned long>(chunk_len);
            bufs[1].pvBuffer = &frame[m_sizes.cbHeader];

            bufs[2].BufferType = SECBUFFER_STREAM_TRAILER;
            bufs[2].cbBuffer = m_sizes.cbTrailer;
            bufs[2].pvBuffer = &frame[m_sizes.cbHeader + chunk_len];

            bufs[3].BufferType = SECBUFFER_EMPTY;

            SecBufferDesc desc{};
            desc.ulVersion = SECBUFFER_VERSION;
            desc.cBuffers = 4;
            desc.pBuffers = bufs;

            const SECURITY_STATUS st = ::EncryptMessage(&m_ctxt, 0, &desc, 0);
            if (st != SEC_E_OK) return false;

            const std::size_t out_len = static_cast<std::size_t>(bufs[0].cbBuffer) +
                                        static_cast<std::size_t>(bufs[1].cbBuffer) +
                                        static_cast<std::size_t>(bufs[2].cbBuffer);
            out_to_wire.append(frame.data(), out_len);
            off += chunk_len;
        }
        return true;
    }

public:
    explicit TlsServerSession(CredHandle* cred) noexcept : m_cred(cred) {}

    ~TlsServerSession() {
        if (m_has_ctxt) {
            ::DeleteSecurityContext(&m_ctxt);
            m_has_ctxt = false;
        }
    }

    TlsServerSession(const TlsServerSession&) = delete;
    auto operator=(const TlsServerSession&) -> TlsServerSession& = delete;

    COMPAT_NODISCARD auto is_valid() const noexcept -> bool { return m_cred != nullptr; }

    COMPAT_NODISCARD auto is_handshake_complete() noexcept -> bool {
        std::lock_guard<std::mutex> lock(m_mutex);
        return m_handshake_done;
    }

    auto process_incoming(
        const char* data,
        const std::size_t len,
        std::string& out_to_wire,
        std::string& out_plaintext
    ) -> bool {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_cred) return false;
        if (len > 0u) {
            m_enc_in.append(data, len);
        }

        while (!m_handshake_done) {
            if (m_enc_in.empty()) return true;

            SecBuffer in_bufs[2]{};
            in_bufs[0].BufferType = SECBUFFER_TOKEN;
            in_bufs[0].cbBuffer = static_cast<unsigned long>(m_enc_in.size());
            in_bufs[0].pvBuffer = &m_enc_in[0];
            in_bufs[1].BufferType = SECBUFFER_EMPTY;

            SecBufferDesc in_desc{};
            in_desc.ulVersion = SECBUFFER_VERSION;
            in_desc.cBuffers = 2;
            in_desc.pBuffers = in_bufs;

            SecBuffer out_bufs[1]{};
            out_bufs[0].BufferType = SECBUFFER_TOKEN;
            out_bufs[0].cbBuffer = 0;
            out_bufs[0].pvBuffer = nullptr;

            SecBufferDesc out_desc{};
            out_desc.ulVersion = SECBUFFER_VERSION;
            out_desc.cBuffers = 1;
            out_desc.pBuffers = out_bufs;

            DWORD ctxt_attr = 0;
            TimeStamp ts{};
            const DWORD req_flags = ASC_REQ_SEQUENCE_DETECT | ASC_REQ_REPLAY_DETECT |
                                    ASC_REQ_CONFIDENTIALITY | ASC_REQ_EXTENDED_ERROR |
                                    ASC_REQ_ALLOCATE_MEMORY | ASC_REQ_STREAM;

            const SECURITY_STATUS st = ::AcceptSecurityContext(
                m_cred,
                m_has_ctxt ? &m_ctxt : nullptr,
                &in_desc,
                req_flags,
                0,
                &m_ctxt,
                &out_desc,
                &ctxt_attr,
                &ts
            );
            if (st == SEC_E_OK || st == SEC_I_CONTINUE_NEEDED) {
                m_has_ctxt = true;
            }

            if (out_bufs[0].pvBuffer && out_bufs[0].cbBuffer > 0) {
                out_to_wire.append(static_cast<const char*>(out_bufs[0].pvBuffer), out_bufs[0].cbBuffer);
                ::FreeContextBuffer(out_bufs[0].pvBuffer);
            }

            if (st == SEC_E_INCOMPLETE_MESSAGE) {
                return true;
            }
            if (in_bufs[1].BufferType == SECBUFFER_EXTRA && in_bufs[1].cbBuffer > 0) {
                const std::size_t extra = static_cast<std::size_t>(in_bufs[1].cbBuffer);
                m_enc_in.erase(0u, m_enc_in.size() - extra);
            } else {
                m_enc_in.clear();
            }

            if (st == SEC_E_OK) {
                if (::QueryContextAttributesA(&m_ctxt, SECPKG_ATTR_STREAM_SIZES, &m_sizes) != SEC_E_OK) {
                    return false;
                }
                m_handshake_done = true;
                if (!m_pending_plain.empty()) {
                    const std::string pend = std::move(m_pending_plain);
                    m_pending_plain.clear();
                    if (!encrypt_locked(pend.data(), pend.size(), out_to_wire)) return false;
                }
                break;
            }
            if (st != SEC_I_CONTINUE_NEEDED) {
                return false;
            }
        }

        // Decrypt loop for post-handshake application data.
        while (!m_enc_in.empty()) {
            SecBuffer bufs[4]{};
            bufs[0].BufferType = SECBUFFER_DATA;
            bufs[0].cbBuffer = static_cast<unsigned long>(m_enc_in.size());
            bufs[0].pvBuffer = &m_enc_in[0];
            bufs[1].BufferType = SECBUFFER_EMPTY;
            bufs[2].BufferType = SECBUFFER_EMPTY;
            bufs[3].BufferType = SECBUFFER_EMPTY;

            SecBufferDesc desc{};
            desc.ulVersion = SECBUFFER_VERSION;
            desc.cBuffers = 4;
            desc.pBuffers = bufs;

            const SECURITY_STATUS st = ::DecryptMessage(&m_ctxt, &desc, 0, nullptr);
            if (st == SEC_E_INCOMPLETE_MESSAGE) {
                return true;
            }
            if (st == SEC_I_CONTEXT_EXPIRED) {
                return false;
            }
            if (st != SEC_E_OK && st != SEC_I_RENEGOTIATE) {
                return false;
            }

            const char* extra_ptr = nullptr;
            std::size_t extra_len = 0u;
            for (std::size_t i = 0u; i < 4u; ++i) {
                if (bufs[i].BufferType == SECBUFFER_DATA && bufs[i].pvBuffer && bufs[i].cbBuffer > 0) {
                    out_plaintext.append(static_cast<const char*>(bufs[i].pvBuffer), bufs[i].cbBuffer);
                } else if (bufs[i].BufferType == SECBUFFER_EXTRA && bufs[i].pvBuffer && bufs[i].cbBuffer > 0) {
                    extra_ptr = static_cast<const char*>(bufs[i].pvBuffer);
                    extra_len = static_cast<std::size_t>(bufs[i].cbBuffer);
                }
            }
            if (extra_ptr && extra_len > 0u) {
                std::string leftover(extra_ptr, extra_len);
                m_enc_in.swap(leftover);
            } else {
                m_enc_in.clear();
            }
        }
        return true;
    }

    auto encrypt(const char* data, const std::size_t len, std::string& out_to_wire) -> bool {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (!m_cred) return false;
        if (!m_handshake_done) {
            m_pending_plain.append(data, len);
            return true;
        }
        return encrypt_locked(data, len, out_to_wire);
    }
};

/// <summary>
/// Owns Windows Schannel server credentials (PFX, MY store subject, or ephemeral self-signed test cert).
/// 持有 Windows Schannel 伺服器憑證（支援 PFX、憑證庫主題或測試用臨時自簽憑證）。
/// </summary>
class TlsServerContext final {
private:
    CredHandle m_cred{};
    bool m_has_cred{false};
    PCCERT_CONTEXT m_cert{nullptr};
    HCERTSTORE m_store{nullptr};
    HCRYPTPROV m_hprov{0};
    HCRYPTKEY m_hkey{0};
    std::string m_temp_container{};

    auto acquire_cred_from_cert() noexcept -> bool {
        if (!m_cert) return false;
        SCHANNEL_CRED sc{};
        sc.dwVersion = SCHANNEL_CRED_VERSION;
        sc.cCreds = 1;
        sc.paCred = &m_cert;
        sc.dwFlags = SCH_CRED_NO_DEFAULT_CREDS | SCH_USE_STRONG_CRYPTO;
#if defined(SP_PROT_TLS1_3_SERVER)
        sc.grbitEnabledProtocols = SP_PROT_TLS1_2_SERVER | SP_PROT_TLS1_3_SERVER;
#else
        sc.grbitEnabledProtocols = SP_PROT_TLS1_2_SERVER;
#endif
        TimeStamp ts{};
        SECURITY_STATUS st = ::AcquireCredentialsHandleA(
            nullptr, const_cast<LPSTR>(UNISP_NAME_A), SECPKG_CRED_INBOUND,
            nullptr, &sc, nullptr, nullptr, &m_cred, &ts);
#if defined(SP_PROT_TLS1_3_SERVER)
        if (st != SEC_E_OK) {
            sc.grbitEnabledProtocols = SP_PROT_TLS1_2_SERVER;
            st = ::AcquireCredentialsHandleA(
                nullptr, const_cast<LPSTR>(UNISP_NAME_A), SECPKG_CRED_INBOUND,
                nullptr, &sc, nullptr, nullptr, &m_cred, &ts);
        }
#endif
        if (st == SEC_E_OK) {
            m_has_cred = true;
            return true;
        }
        return false;
    }

    auto generate_self_signed() noexcept -> bool {
        static std::atomic<std::uint64_t> counter{0u};
        m_temp_container = "httplib23_test_" + std::to_string(::GetCurrentProcessId()) + "_" +
                           std::to_string(counter.fetch_add(1u, std::memory_order_relaxed));

        if (!::CryptAcquireContextA(&m_hprov, m_temp_container.c_str(), MS_ENH_RSA_AES_PROV_A, PROV_RSA_AES, CRYPT_NEWKEYSET)) {
            if (!::CryptAcquireContextA(&m_hprov, m_temp_container.c_str(), MS_ENH_RSA_AES_PROV_A, PROV_RSA_AES, 0)) {
                return false;
            }
        }
        if (!::CryptGenKey(m_hprov, AT_KEYEXCHANGE, (2048u << 16) | CRYPT_EXPORTABLE, &m_hkey)) {
            return false;
        }

        BYTE name_bytes[256]{};
        DWORD name_cb = static_cast<DWORD>(sizeof(name_bytes));
        if (!::CertStrToNameA(X509_ASN_ENCODING, "CN=localhost", CERT_X500_NAME_STR, nullptr, name_bytes, &name_cb, nullptr)) {
            return false;
        }
        CERT_NAME_BLOB subject_blob{};
        subject_blob.cbData = name_cb;
        subject_blob.pbData = name_bytes;

        std::wstring wcontainer(m_temp_container.begin(), m_temp_container.end());
        std::wstring wprov = L"Microsoft Enhanced RSA and AES Cryptographic Provider";
        CRYPT_KEY_PROV_INFO kpi{};
        kpi.pwszContainerName = const_cast<LPWSTR>(wcontainer.c_str());
        kpi.pwszProvName = const_cast<LPWSTR>(wprov.c_str());
        kpi.dwProvType = PROV_RSA_AES;
        kpi.dwKeySpec = AT_KEYEXCHANGE;

        CRYPT_ALGORITHM_IDENTIFIER sig_alg{};
        sig_alg.pszObjId = const_cast<LPSTR>(szOID_RSA_SHA256RSA);

        SYSTEMTIME end_time{};
        ::GetSystemTime(&end_time);
        end_time.wYear = static_cast<WORD>(end_time.wYear + 1);

        m_cert = ::CertCreateSelfSignCertificate(m_hprov, &subject_blob, 0, &kpi, &sig_alg, nullptr, &end_time, nullptr);
        if (!m_cert) return false;
        return acquire_cred_from_cert();
    }

public:
    TlsServerContext() = default;
    ~TlsServerContext() {
        cleanup();
    }

    TlsServerContext(const TlsServerContext&) = delete;
    auto operator=(const TlsServerContext&) -> TlsServerContext& = delete;

    auto cleanup() noexcept -> void {
        if (m_has_cred) {
            ::FreeCredentialsHandle(&m_cred);
            m_has_cred = false;
        }
        if (m_cert) {
            ::CertFreeCertificateContext(m_cert);
            m_cert = nullptr;
        }
        if (m_store) {
            ::CertCloseStore(m_store, 0);
            m_store = nullptr;
        }
        if (m_hkey) {
            ::CryptDestroyKey(m_hkey);
            m_hkey = 0;
        }
        if (m_hprov) {
            ::CryptReleaseContext(m_hprov, 0);
            m_hprov = 0;
        }
        if (!m_temp_container.empty()) {
            HCRYPTPROV tmp = 0;
            (void)::CryptAcquireContextA(&tmp, m_temp_container.c_str(), MS_ENH_RSA_AES_PROV_A, PROV_RSA_AES, CRYPT_DELETEKEYSET);
            m_temp_container.clear();
        }
    }

    COMPAT_NODISCARD auto init(const TlsServerOptions& opts) noexcept -> bool {
        cleanup();
        if (!opts.pfx_file.empty()) {
            std::ifstream ifs(opts.pfx_file, std::ios::binary);
            if (!ifs) return false;
            std::string pfx_data((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
            CRYPT_DATA_BLOB blob{};
            blob.cbData = static_cast<DWORD>(pfx_data.size());
            blob.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(pfx_data.data()));
            std::wstring wpwd(opts.pfx_password.begin(), opts.pfx_password.end());
            m_store = ::PFXImportCertStore(&blob, wpwd.c_str(), 0);
            if (!m_store) return false;
            m_cert = ::CertFindCertificateInStore(m_store, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, 0, CERT_FIND_HAS_PRIVATE_KEY, nullptr, nullptr);
            return acquire_cred_from_cert();
        }
        if (!opts.cert_subject.empty()) {
            m_store = ::CertOpenSystemStoreA(0, "MY");
            if (!m_store) return false;
            m_cert = ::CertFindCertificateInStore(m_store, X509_ASN_ENCODING | PKCS_7_ASN_ENCODING, 0, CERT_FIND_SUBJECT_STR_A, opts.cert_subject.c_str(), nullptr);
            return acquire_cred_from_cert();
        }
        if (opts.generate_self_signed_for_test) {
            return generate_self_signed();
        }
        return false;
    }

    COMPAT_NODISCARD auto create_session() -> std::unique_ptr<TlsServerSession> {
        if (!m_has_cred) return nullptr;
        auto sess = std::make_unique<TlsServerSession>(&m_cred);
        return sess->is_valid() ? std::move(sess) : nullptr;
    }
};

/// <summary>
/// Blocking Windows Schannel client TLS session compatible with httplib23::Client Keep-Alive pooling.
/// 阻塞式 Windows Schannel 客戶端 TLS 工作階段，相容於 httplib23::Client Keep-Alive 連線池。
/// </summary>
class TlsClientSession final {
private:
    CredHandle m_cred{};
    bool m_has_cred{false};
    CtxtHandle m_ctxt{};
    bool m_has_ctxt{false};
    SecPkgContext_StreamSizes m_sizes{};
    std::string m_enc_in{};
    std::string m_plain_out{};

    static auto raw_send_all(const socket_t sock, const char* data, const std::size_t len) noexcept -> bool {
        std::size_t off = 0u;
        while (off < len) {
            const int chunk = static_cast<int>((len - off) > 65536u ? 65536u : (len - off));
            const ssize_t n = ::send(sock, data + off, chunk, 0);
            if (n <= 0) return false;
            off += static_cast<std::size_t>(n);
        }
        return true;
    }

public:
    TlsClientSession() = default;
    ~TlsClientSession() {
        close();
    }

    TlsClientSession(const TlsClientSession&) = delete;
    auto operator=(const TlsClientSession&) -> TlsClientSession& = delete;

    COMPAT_NODISCARD auto handshake(const socket_t sock, const std::string& host, const TlsClientOptions& opts) noexcept -> bool {
        close();
        SCHANNEL_CRED sc{};
        sc.dwVersion = SCHANNEL_CRED_VERSION;
        sc.dwFlags = SCH_USE_STRONG_CRYPTO | (opts.verify_peer
            ? SCH_CRED_AUTO_CRED_VALIDATION
            : (SCH_CRED_MANUAL_CRED_VALIDATION | SCH_CRED_NO_DEFAULT_CREDS));
#if defined(SP_PROT_TLS1_3_CLIENT)
        sc.grbitEnabledProtocols = SP_PROT_TLS1_2_CLIENT | SP_PROT_TLS1_3_CLIENT;
#else
        sc.grbitEnabledProtocols = SP_PROT_TLS1_2_CLIENT;
#endif
        TimeStamp ts{};
        SECURITY_STATUS st = ::AcquireCredentialsHandleA(
            nullptr, const_cast<LPSTR>(UNISP_NAME_A), SECPKG_CRED_OUTBOUND,
            nullptr, &sc, nullptr, nullptr, &m_cred, &ts);
#if defined(SP_PROT_TLS1_3_CLIENT)
        if (st != SEC_E_OK) {
            sc.grbitEnabledProtocols = SP_PROT_TLS1_2_CLIENT;
            st = ::AcquireCredentialsHandleA(
                nullptr, const_cast<LPSTR>(UNISP_NAME_A), SECPKG_CRED_OUTBOUND,
                nullptr, &sc, nullptr, nullptr, &m_cred, &ts);
        }
#endif
        if (st != SEC_E_OK) return false;
        m_has_cred = true;

        const std::string target = opts.sni_hostname.empty() ? host : opts.sni_hostname;
        const DWORD req_flags = ISC_REQ_SEQUENCE_DETECT | ISC_REQ_REPLAY_DETECT |
                                ISC_REQ_CONFIDENTIALITY | ISC_RET_EXTENDED_ERROR |
                                ISC_REQ_ALLOCATE_MEMORY | ISC_REQ_STREAM |
                                (opts.verify_peer ? 0u : ISC_REQ_MANUAL_CRED_VALIDATION);

        std::string in_buf;
        char tmp[8192]{};
        bool first_call = true;

        while (true) {
            SecBuffer in_sbufs[2]{};
            SecBufferDesc in_desc{};
            in_desc.ulVersion = SECBUFFER_VERSION;
            in_desc.cBuffers = 2;
            in_desc.pBuffers = in_sbufs;
            if (!first_call) {
                in_sbufs[0].BufferType = SECBUFFER_TOKEN;
                in_sbufs[0].cbBuffer = static_cast<unsigned long>(in_buf.size());
                in_sbufs[0].pvBuffer = in_buf.empty() ? nullptr : &in_buf[0];
                in_sbufs[1].BufferType = SECBUFFER_EMPTY;
            }

            SecBuffer out_sbufs[1]{};
            out_sbufs[0].BufferType = SECBUFFER_TOKEN;
            SecBufferDesc out_desc{};
            out_desc.ulVersion = SECBUFFER_VERSION;
            out_desc.cBuffers = 1;
            out_desc.pBuffers = out_sbufs;

            DWORD ctxt_attr = 0;
            st = ::InitializeSecurityContextA(
                &m_cred,
                first_call ? nullptr : &m_ctxt,
                const_cast<LPSTR>(target.c_str()),
                req_flags,
                0,
                SECURITY_NATIVE_DREP,
                first_call ? nullptr : &in_desc,
                0,
                &m_ctxt,
                &out_desc,
                &ctxt_attr,
                &ts
            );
            first_call = false;
            if (st == SEC_E_OK || st == SEC_I_CONTINUE_NEEDED) {
                m_has_ctxt = true;
            }

            if (out_sbufs[0].pvBuffer && out_sbufs[0].cbBuffer > 0) {
                const bool sent = raw_send_all(sock, static_cast<const char*>(out_sbufs[0].pvBuffer), out_sbufs[0].cbBuffer);
                ::FreeContextBuffer(out_sbufs[0].pvBuffer);
                if (!sent) {
                    close();
                    return false;
                }
            }

            if (st == SEC_E_OK) {
                if (in_sbufs[1].BufferType == SECBUFFER_EXTRA && in_sbufs[1].cbBuffer > 0) {
                    const std::size_t extra = static_cast<std::size_t>(in_sbufs[1].cbBuffer);
                    m_enc_in.assign(in_buf.data() + (in_buf.size() - extra), extra);
                }
                if (::QueryContextAttributesA(&m_ctxt, SECPKG_ATTR_STREAM_SIZES, &m_sizes) != SEC_E_OK) {
                    close();
                    return false;
                }
                return true;
            }
            if (st == SEC_I_CONTINUE_NEEDED) {
                if (in_sbufs[1].BufferType == SECBUFFER_EXTRA && in_sbufs[1].cbBuffer > 0) {
                    const std::size_t extra = static_cast<std::size_t>(in_sbufs[1].cbBuffer);
                    in_buf.erase(0u, in_buf.size() - extra);
                } else {
                    in_buf.clear();
                }
                if (in_buf.empty()) {
                    const ssize_t n = ::recv(sock, tmp, static_cast<int>(sizeof(tmp)), 0);
                    if (n <= 0) {
                        close();
                        return false;
                    }
                    in_buf.append(tmp, static_cast<std::size_t>(n));
                }
            } else if (st == SEC_E_INCOMPLETE_MESSAGE) {
                const ssize_t n = ::recv(sock, tmp, static_cast<int>(sizeof(tmp)), 0);
                if (n <= 0) {
                    close();
                    return false;
                }
                in_buf.append(tmp, static_cast<std::size_t>(n));
            } else {
                close();
                return false;
            }
        }
    }

    COMPAT_NODISCARD auto send_all(const socket_t sock, const string_view data) noexcept -> bool {
        if (!m_has_ctxt) return false;
        std::size_t off = 0u;
        const std::size_t max_msg = (m_sizes.cbMaximumMessage > 0u) ? static_cast<std::size_t>(m_sizes.cbMaximumMessage) : 16384u;
        while (off < data.size()) {
            const std::size_t chunk_len = ((data.size() - off) > max_msg) ? max_msg : (data.size() - off);
            std::string frame;
            frame.resize(static_cast<std::size_t>(m_sizes.cbHeader) + chunk_len + static_cast<std::size_t>(m_sizes.cbTrailer));
            std::memcpy(&frame[m_sizes.cbHeader], data.data() + off, chunk_len);

            SecBuffer bufs[4]{};
            bufs[0].BufferType = SECBUFFER_STREAM_HEADER;
            bufs[0].cbBuffer = m_sizes.cbHeader;
            bufs[0].pvBuffer = &frame[0];
            bufs[1].BufferType = SECBUFFER_DATA;
            bufs[1].cbBuffer = static_cast<unsigned long>(chunk_len);
            bufs[1].pvBuffer = &frame[m_sizes.cbHeader];
            bufs[2].BufferType = SECBUFFER_STREAM_TRAILER;
            bufs[2].cbBuffer = m_sizes.cbTrailer;
            bufs[2].pvBuffer = &frame[m_sizes.cbHeader + chunk_len];
            bufs[3].BufferType = SECBUFFER_EMPTY;

            SecBufferDesc desc{};
            desc.ulVersion = SECBUFFER_VERSION;
            desc.cBuffers = 4;
            desc.pBuffers = bufs;
            if (::EncryptMessage(&m_ctxt, 0, &desc, 0) != SEC_E_OK) return false;
            const std::size_t out_len = static_cast<std::size_t>(bufs[0].cbBuffer) +
                                        static_cast<std::size_t>(bufs[1].cbBuffer) +
                                        static_cast<std::size_t>(bufs[2].cbBuffer);
            if (!raw_send_all(sock, frame.data(), out_len)) return false;
            off += chunk_len;
        }
        return true;
    }

    COMPAT_NODISCARD auto recv_some(const socket_t sock, char* buf, const std::size_t cap) noexcept -> ssize_t {
        if (!m_has_ctxt) return -1;
        while (m_plain_out.empty()) {
            if (!m_enc_in.empty()) {
                SecBuffer bufs[4]{};
                bufs[0].BufferType = SECBUFFER_DATA;
                bufs[0].cbBuffer = static_cast<unsigned long>(m_enc_in.size());
                bufs[0].pvBuffer = &m_enc_in[0];
                bufs[1].BufferType = SECBUFFER_EMPTY;
                bufs[2].BufferType = SECBUFFER_EMPTY;
                bufs[3].BufferType = SECBUFFER_EMPTY;

                SecBufferDesc desc{};
                desc.ulVersion = SECBUFFER_VERSION;
                desc.cBuffers = 4;
                desc.pBuffers = bufs;

                const SECURITY_STATUS st = ::DecryptMessage(&m_ctxt, &desc, 0, nullptr);
                if (st == SEC_E_OK) {
                    const char* extra_ptr = nullptr;
                    std::size_t extra_len = 0u;
                    for (std::size_t i = 0u; i < 4u; ++i) {
                        if (bufs[i].BufferType == SECBUFFER_DATA && bufs[i].pvBuffer && bufs[i].cbBuffer > 0) {
                            m_plain_out.append(static_cast<const char*>(bufs[i].pvBuffer), bufs[i].cbBuffer);
                        } else if (bufs[i].BufferType == SECBUFFER_EXTRA && bufs[i].pvBuffer && bufs[i].cbBuffer > 0) {
                            extra_ptr = static_cast<const char*>(bufs[i].pvBuffer);
                            extra_len = static_cast<std::size_t>(bufs[i].cbBuffer);
                        }
                    }
                    if (extra_ptr && extra_len > 0u) {
                        std::string leftover(extra_ptr, extra_len);
                        m_enc_in.swap(leftover);
                    } else {
                        m_enc_in.clear();
                    }
                    if (!m_plain_out.empty()) break;
                    continue;
                }
                if (st == SEC_I_CONTEXT_EXPIRED) return 0;
                if (st != SEC_E_INCOMPLETE_MESSAGE) return -1;
            }

            char tmp[8192]{};
            const ssize_t n = ::recv(sock, tmp, static_cast<int>(sizeof(tmp)), 0);
            if (n <= 0) return n;
            m_enc_in.append(tmp, static_cast<std::size_t>(n));
        }

        const std::size_t take = (m_plain_out.size() < cap) ? m_plain_out.size() : cap;
        std::memcpy(buf, m_plain_out.data(), take);
        m_plain_out.erase(0u, take);
        return static_cast<ssize_t>(take);
    }

    auto close() noexcept -> void {
        if (m_has_ctxt) {
            ::DeleteSecurityContext(&m_ctxt);
            m_has_ctxt = false;
        }
        if (m_has_cred) {
            ::FreeCredentialsHandle(&m_cred);
            m_has_cred = false;
        }
        m_enc_in.clear();
        m_plain_out.clear();
    }
};

#endif // HTTPLIB23_TLS_OPENSSL / HTTPLIB23_TLS_SCHANNEL

} // namespace detail
#endif // HTTPLIB23_ENABLE_TLS

} // namespace httplib23
