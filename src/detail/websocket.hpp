// filepath: src/detail/websocket.hpp
/**
 * @file websocket.hpp
 * @brief Server-Sent Events (SSE) writer and WebSocket (RFC 6455) framing/session abstractions.
 *        伺服器推送事件（SSE）寫入器與 WebSocket（RFC 6455）訊框編解碼/連線抽象。
 */
#pragma once

#include "http_message.hpp"
#include "utils.hpp"

namespace httplib23 {

// ============================================================================
// 11. Server-Sent Events (SSE) Streaming Writer
// ============================================================================

/// <summary>
/// Asynchronous SSE event writer emitting RFC-compliant chunked text/event-stream frames.
/// 非同步 SSE 事件寫入器，輸出符合規範之 Chunked text/event-stream 訊框。
/// </summary>
class SseWriter {
public:
    using SendFunc = std::function<bool(std::string)>;
    using IsOpenFunc = std::function<bool()>;
    using CloseFunc = std::function<void()>;

private:
    SendFunc m_send{};
    IsOpenFunc m_is_open{};
    CloseFunc m_close{};
    std::atomic<bool> m_finished{false};

public:
    SseWriter(SendFunc send_fn, IsOpenFunc open_fn, CloseFunc close_fn)
        : m_send(std::move(send_fn)), m_is_open(std::move(open_fn)), m_close(std::move(close_fn)) {}

    COMPAT_NODISCARD auto is_open() const noexcept -> bool {
        return !m_finished.load(std::memory_order_acquire) && m_is_open && m_is_open();
    }

    auto send_event(const string_view data, const string_view event_name = "", const string_view id = "") -> bool {
        if (!is_open()) return false;
        std::string frame;
        frame.reserve(data.size() + event_name.size() + id.size() + 32);
        if (!id.empty() && !detail::contains_crlf(id)) {
            frame += "id: ";
            frame.append(id.data(), id.size());
            frame += "\n";
        }
        if (!event_name.empty() && !detail::contains_crlf(event_name)) {
            frame += "event: ";
            frame.append(event_name.data(), event_name.size());
            frame += "\n";
        }
        std::size_t pos = 0;
        while (pos <= data.size()) {
            const std::size_t nl = data.find('\n', pos);
            const std::size_t end = (nl == string_view::npos) ? data.size() : nl;
            string_view line = data.substr(pos, end - pos);
            if (!line.empty() && line[line.size() - 1] == '\r') {
                line = line.substr(0, line.size() - 1);
            }
            frame += "data: ";
            frame.append(line.data(), line.size());
            frame += "\n";
            if (nl == string_view::npos) break;
            pos = nl + 1;
        }
        frame += "\n";
        return m_send(detail::encode_chunk(frame));
    }

    auto send_comment(const string_view comment) -> bool {
        if (!is_open() || detail::contains_crlf(comment)) return false;
        std::string frame = ": ";
        frame.append(comment.data(), comment.size());
        frame += "\n\n";
        return m_send(detail::encode_chunk(frame));
    }

    auto close() -> void {
        if (!m_finished.exchange(true, std::memory_order_acq_rel)) {
            if (m_send) {
                const bool sent = m_send("0\r\n\r\n");
                (void)sent;
            }
            if (m_close) m_close();
        }
    }
};

using SseHandler = std::function<void(const Request&, SseWriter&)>;

// ============================================================================
// 12. WebSocket (RFC 6455) Framing & Session
// ============================================================================

enum class WsOpcode : std::uint8_t {
    Continuation = 0x0,
    Text         = 0x1,
    Binary       = 0x2,
    Close        = 0x8,
    Ping         = 0x9,
    Pong         = 0xA
};

struct WsFrame {
    bool fin{true};
    WsOpcode opcode{WsOpcode::Text};
    std::string payload{};
};

/// <summary>
/// Encodes a server-to-client unmasked RFC 6455 WebSocket frame.
/// 編碼伺服器至客戶端之未遮罩 RFC 6455 WebSocket 訊框。
/// </summary>
COMPAT_NODISCARD inline auto encode_ws_frame(
    const WsOpcode opcode,
    const string_view payload,
    const bool fin = true
) -> std::string {
    std::string out;
    out.reserve(payload.size() + 10u);

    const std::uint8_t b0 = static_cast<std::uint8_t>((fin ? 0x80u : 0x00u) | (static_cast<std::uint8_t>(opcode) & 0x0Fu));
    out.push_back(static_cast<char>(b0));

    const std::size_t len = payload.size();
    if (len <= 125u) {
        out.push_back(static_cast<char>(static_cast<std::uint8_t>(len)));
    } else if (len <= 65535u) {
        out.push_back(static_cast<char>(126u));
        out.push_back(static_cast<char>((len >> 8u) & 0xFFu));
        out.push_back(static_cast<char>(len & 0xFFu));
    } else {
        out.push_back(static_cast<char>(127u));
        const std::uint64_t len64 = static_cast<std::uint64_t>(len);
        for (std::int32_t shift = 56; shift >= 0; shift -= 8) {
            out.push_back(static_cast<char>((len64 >> shift) & 0xFFu));
        }
    }

    if (len > 0) {
        out.append(payload.data(), len);
    }
    return out;
}

/// <summary>
/// Incremental RFC 6455 WebSocket frame decoder with payload size protection.
/// 具負載上限防護之增量式 RFC 6455 WebSocket 訊框解碼器。
/// </summary>
class WsFrameDecoder {
public:
    enum class Result : std::uint8_t {
        NeedMore,
        FrameReady,
        ProtocolError,
        PayloadTooLarge
    };

private:
    std::string m_buf{};

public:
    auto reset() noexcept -> void {
        m_buf.clear();
    }

    auto append(const string_view bytes) -> void {
        m_buf.append(bytes.data(), bytes.size());
    }

    COMPAT_NODISCARD auto next_frame(WsFrame& out_frame, const std::size_t max_payload_size) -> Result {
        if (m_buf.size() < 2u) return Result::NeedMore;

        const std::uint8_t b0 = static_cast<std::uint8_t>(m_buf[0]);
        const std::uint8_t b1 = static_cast<std::uint8_t>(m_buf[1]);
        const bool fin = (b0 & 0x80u) != 0;
        const std::uint8_t op = static_cast<std::uint8_t>(b0 & 0x0Fu);
        const bool masked = (b1 & 0x80u) != 0;
        std::uint64_t payload_len = static_cast<std::uint64_t>(b1 & 0x7Fu);

        std::size_t offset = 2u;
        if (payload_len == 126u) {
            if (m_buf.size() < offset + 2u) return Result::NeedMore;
            payload_len = (static_cast<std::uint64_t>(static_cast<std::uint8_t>(m_buf[offset])) << 8u) |
                          static_cast<std::uint64_t>(static_cast<std::uint8_t>(m_buf[offset + 1u]));
            offset += 2u;
        } else if (payload_len == 127u) {
            if (m_buf.size() < offset + 8u) return Result::NeedMore;
            payload_len = 0;
            for (std::size_t i = 0; i < 8u; ++i) {
                payload_len = (payload_len << 8u) | static_cast<std::uint64_t>(static_cast<std::uint8_t>(m_buf[offset + i]));
            }
            if ((payload_len & (1ULL << 63u)) != 0) return Result::ProtocolError;
            offset += 8u;
        }

        if (payload_len > max_payload_size) {
            return Result::PayloadTooLarge;
        }

        // Reject invalid reserved opcodes.
        if ((op >= 3u && op <= 7u) || op >= 11u) {
            return Result::ProtocolError;
        }

        std::uint8_t mask_key[4]{};
        if (masked) {
            if (m_buf.size() < offset + 4u) return Result::NeedMore;
            for (std::size_t i = 0; i < 4u; ++i) {
                mask_key[i] = static_cast<std::uint8_t>(m_buf[offset + i]);
            }
            offset += 4u;
        }

        const std::size_t total_len = offset + static_cast<std::size_t>(payload_len);
        if (m_buf.size() < total_len) return Result::NeedMore;

        out_frame.fin = fin;
        out_frame.opcode = static_cast<WsOpcode>(op);
        out_frame.payload.resize(static_cast<std::size_t>(payload_len));
        for (std::size_t i = 0; i < static_cast<std::size_t>(payload_len); ++i) {
            const std::uint8_t c = static_cast<std::uint8_t>(m_buf[offset + i]);
            out_frame.payload[i] = static_cast<char>(masked ? (c ^ mask_key[i & 3u]) : c);
        }

        m_buf.erase(0, total_len);
        return Result::FrameReady;
    }
};

/// <summary>
/// Thread-safe handle for sending WebSocket messages on an upgraded connection.
/// 用於已升級連線之執行緒安全 WebSocket 訊息傳送控制項。
/// </summary>
class WebSocketSession {
public:
    using SendRawFunc = std::function<bool(std::string)>;
    using IsOpenFunc = std::function<bool()>;
    using CloseFunc = std::function<void()>;

private:
    SendRawFunc m_send{};
    IsOpenFunc m_is_open{};
    CloseFunc m_close{};
    std::string m_remote_ip{};
    std::atomic<bool> m_closed{false};

public:
    WebSocketSession(SendRawFunc send_fn, IsOpenFunc open_fn, CloseFunc close_fn, std::string ip = "")
        : m_send(std::move(send_fn)), m_is_open(std::move(open_fn)), m_close(std::move(close_fn)), m_remote_ip(std::move(ip)) {}

    COMPAT_NODISCARD auto is_open() const noexcept -> bool {
        return !m_closed.load(std::memory_order_acquire) && m_is_open && m_is_open();
    }

    COMPAT_NODISCARD auto remote_ip() const noexcept -> const std::string& {
        return m_remote_ip;
    }

    auto send_text(const string_view msg) -> bool {
        if (!is_open()) return false;
        return m_send(encode_ws_frame(WsOpcode::Text, msg, true));
    }

    auto send_binary(const string_view data) -> bool {
        if (!is_open()) return false;
        return m_send(encode_ws_frame(WsOpcode::Binary, data, true));
    }

    auto send_ping(const string_view payload = "") -> bool {
        if (!is_open()) return false;
        return m_send(encode_ws_frame(WsOpcode::Ping, payload, true));
    }

    auto send_pong(const string_view payload = "") -> bool {
        if (!is_open()) return false;
        return m_send(encode_ws_frame(WsOpcode::Pong, payload, true));
    }

    auto close(const std::uint16_t code = 1000u, const string_view reason = "") -> void {
        if (!m_closed.exchange(true, std::memory_order_acq_rel)) {
            std::string payload;
            payload.push_back(static_cast<char>((code >> 8u) & 0xFFu));
            payload.push_back(static_cast<char>(code & 0xFFu));
            payload.append(reason.data(), reason.size());
            if (m_send) {
                const bool ok = m_send(encode_ws_frame(WsOpcode::Close, payload, true));
                (void)ok;
            }
            if (m_close) m_close();
        }
    }
};

struct WebSocketCallbacks {
    std::function<void(WebSocketSession&)> on_open{};
    std::function<void(WebSocketSession&, string_view, bool)> on_message{};
    std::function<void(WebSocketSession&, std::uint16_t, string_view)> on_close{};
    std::function<void(WebSocketSession&, string_view)> on_error{};
};

} // namespace httplib23
