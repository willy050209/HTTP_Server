// filepath: benchmark/runner/bench_extended.cpp
/**
 * @file bench_extended.cpp
 * @brief Extended Windows benchmark suite measuring:
 *        1) 1,000 concurrent Keep-Alive connections (RPS, p50/p99 latency)
 *        2) Large payload throughput (64 KB and 1 MB)
 *        3) HTTP/1.1 pipelining throughput (batch depth 16)
 *        Windows 擴展效能基準測試：1,000 併發長連線、64 KB / 1 MB 大負載與 HTTP/1.1 Pipelining 壓測。
 */
#include "httplib23.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

static auto connect_loopback(const std::uint16_t port) -> socket_t {
    const socket_t sock = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (sock == invalid_socket) return invalid_socket;
    int nodelay = 1;
    ::setsockopt(sock, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof(nodelay));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    if (::connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == socket_error_val) {
        close_socket(sock);
        return invalid_socket;
    }
    return sock;
}

static auto send_all_raw(const socket_t sock, const char* data, const std::size_t len) -> bool {
    std::size_t off = 0;
    while (off < len) {
        const ssize_t n = ::send(sock, data + off, static_cast<int>(len - off), 0);
        if (n <= 0) return false;
        off += static_cast<std::size_t>(n);
    }
    return true;
}

static auto recv_exact_response(const socket_t sock, std::string& buf, const std::size_t expected_body) -> bool {
    char tmp[16384];
    std::size_t sep = std::string::npos;
    while ((sep = buf.find("\r\n\r\n")) == std::string::npos) {
        const ssize_t n = ::recv(sock, tmp, static_cast<int>(sizeof(tmp)), 0);
        if (n <= 0) return false;
        buf.append(tmp, static_cast<std::size_t>(n));
    }
    const std::size_t total = sep + 4 + expected_body;
    while (buf.size() < total) {
        const ssize_t n = ::recv(sock, tmp, static_cast<int>(sizeof(tmp)), 0);
        if (n <= 0) return false;
        buf.append(tmp, static_cast<std::size_t>(n));
    }
    buf.erase(0, total);
    return true;
}

static auto percentile_ms(std::vector<double>& samples, const double p) -> double {
    if (samples.empty()) return 0.0;
    std::sort(samples.begin(), samples.end());
    const std::size_t idx = static_cast<std::size_t>(p * static_cast<double>(samples.size() - 1));
    return samples[idx];
}

int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);

    const std::string payload_64k(64u * 1024u, 'X');
    const std::string payload_1m(1024u * 1024u, 'Y');

    httplib23::Server server;
    server.enable_docs(false);
    server.Get("/ping").handle([](const httplib23::Request&, httplib23::Response& res) noexcept {
        res.set_content("pong", "text/plain");
    });
    server.Get("/p64k").handle([&payload_64k](const httplib23::Request&, httplib23::Response& res) {
        res.set_content(payload_64k, "application/octet-stream");
    });
    server.Get("/p1m").handle([&payload_1m](const httplib23::Request&, httplib23::Response& res) {
        res.set_content(payload_1m, "application/octet-stream");
    });

    const std::uint16_t port = 18099;
    if (!server.listen("127.0.0.1", port)) {
        std::cerr << "Failed to bind port " << port << "\n";
        return 1;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));

    std::printf("========================================================\n");
    std::printf("httplib23 v2 Extended Windows Benchmark\n");
    std::printf("========================================================\n");

    // 1. 1,000 concurrent Keep-Alive connections (5 requests each = 5,000 requests)
    {
        constexpr std::size_t CONNS = 1000;
        constexpr std::size_t REQS_PER_CONN = 5;
        std::vector<socket_t> socks(CONNS, invalid_socket);
        std::size_t opened = 0;
        for (std::size_t i = 0; i < CONNS; ++i) {
            socks[i] = connect_loopback(port);
            if (socks[i] != invalid_socket) ++opened;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        const char req[] = "GET /ping HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: keep-alive\r\n\r\n";
        const std::size_t req_len = sizeof(req) - 1;
        std::atomic<std::size_t> ok_reqs{0};
        std::mutex lat_mu;
        std::vector<double> lat_ms;
        lat_ms.reserve(opened * REQS_PER_CONN);

        constexpr std::size_t THREADS = 8;
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<std::thread> workers;
        for (std::size_t t = 0; t < THREADS; ++t) {
            workers.emplace_back([&, t]() {
                std::string rbuf;
                rbuf.reserve(512);
                std::vector<double> local_lat;
                local_lat.reserve((opened / THREADS + 1) * REQS_PER_CONN);
                for (std::size_t i = t; i < CONNS; i += THREADS) {
                    if (socks[i] == invalid_socket) continue;
                    for (std::size_t r = 0; r < REQS_PER_CONN; ++r) {
                        rbuf.clear();
                        const auto s0 = std::chrono::steady_clock::now();
                        if (send_all_raw(socks[i], req, req_len) && recv_exact_response(socks[i], rbuf, 4)) {
                            const auto s1 = std::chrono::steady_clock::now();
                            local_lat.push_back(std::chrono::duration<double, std::milli>(s1 - s0).count());
                            ok_reqs.fetch_add(1, std::memory_order_relaxed);
                        }
                    }
                }
                std::lock_guard<std::mutex> lock(lat_mu);
                lat_ms.insert(lat_ms.end(), local_lat.begin(), local_lat.end());
            });
        }
        for (auto& w : workers) w.join();
        const auto t1 = std::chrono::steady_clock::now();
        const double sec = std::chrono::duration<double>(t1 - t0).count();
        for (const socket_t s : socks) close_socket(s);

        std::printf("[1] 1,000 Concurrent Keep-Alive: %zu/%zu opened, %zu reqs in %.3fs -> %.0f RPS | p50=%.3fms p99=%.3fms\n",
                    opened, CONNS, ok_reqs.load(), sec, static_cast<double>(ok_reqs.load()) / sec,
                    percentile_ms(lat_ms, 0.50), percentile_ms(lat_ms, 0.99));
    }

    // 2. Large Payload Throughput (64 KB and 1 MB)
    auto run_payload_bench = [port](const char* label, const char* path, const std::size_t sz, const std::size_t count) {
        std::string req = std::string("GET ") + path + " HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: keep-alive\r\n\r\n";
        const socket_t sock = connect_loopback(port);
        if (sock == invalid_socket) return;
        std::string rbuf;
        rbuf.reserve(sz + 512);
        std::size_t ok = 0;
        const auto t0 = std::chrono::steady_clock::now();
        for (std::size_t i = 0; i < count; ++i) {
            if (send_all_raw(sock, req.data(), req.size()) && recv_exact_response(sock, rbuf, sz)) {
                ++ok;
            }
        }
        const auto t1 = std::chrono::steady_clock::now();
        close_socket(sock);
        const double sec = std::chrono::duration<double>(t1 - t0).count();
        const double mb = (static_cast<double>(ok) * static_cast<double>(sz)) / (1024.0 * 1024.0);
        std::printf("[2] Payload %s: %zu/%zu reqs in %.3fs -> %.0f RPS | %.1f MB/s\n",
                    label, ok, count, sec, static_cast<double>(ok) / sec, mb / sec);
    };
    run_payload_bench("64 KB", "/p64k", 64u * 1024u, 500);
    run_payload_bench("1 MB", "/p1m", 1024u * 1024u, 100);

    // 3. HTTP/1.1 Pipelining (depth 16)
    {
        constexpr std::size_t DEPTH = 16;
        constexpr std::size_t BATCHES = 200;
        constexpr std::size_t THREADS = 4;
        std::string batch;
        for (std::size_t d = 0; d < DEPTH; ++d) {
            batch += "GET /ping HTTP/1.1\r\nHost: 127.0.0.1\r\nConnection: keep-alive\r\n\r\n";
        }
        std::atomic<std::size_t> total_ok{0};
        const auto t0 = std::chrono::steady_clock::now();
        std::vector<std::thread> workers;
        for (std::size_t t = 0; t < THREADS; ++t) {
            workers.emplace_back([&]() {
                const socket_t sock = connect_loopback(port);
                if (sock == invalid_socket) return;
                std::string rbuf;
                rbuf.reserve(4096);
                std::size_t ok = 0;
                for (std::size_t b = 0; b < BATCHES; ++b) {
                    if (!send_all_raw(sock, batch.data(), batch.size())) break;
                    bool batch_ok = true;
                    for (std::size_t d = 0; d < DEPTH; ++d) {
                        if (!recv_exact_response(sock, rbuf, 4)) {
                            batch_ok = false;
                            break;
                        }
                        ++ok;
                    }
                    if (!batch_ok) break;
                }
                close_socket(sock);
                total_ok.fetch_add(ok, std::memory_order_relaxed);
            });
        }
        for (auto& w : workers) w.join();
        const auto t1 = std::chrono::steady_clock::now();
        const double sec = std::chrono::duration<double>(t1 - t0).count();
        std::printf("[3] Pipelining (depth %zu x %zu threads): %zu reqs in %.3fs -> %.0f RPS\n",
                    DEPTH, THREADS, total_ok.load(), sec, static_cast<double>(total_ok.load()) / sec);
    }

    server.stop();
    std::printf("========================================================\n");
    return 0;
}
