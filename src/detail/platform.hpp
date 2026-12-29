// filepath: src/detail/platform.hpp
/**
 * @file platform.hpp
 * @brief Platform detection and low-level WinSock2/POSIX socket abstraction layer.
 *        平台偵測與底層 WinSock2/POSIX Socket 抽象層。
 */
#pragma once

// ============================================================================
// Platform Detection & Socket Abstraction Layer
// ============================================================================

#if defined(_WIN32) || defined(_WIN64)
    #define HTTPLIB23_PLATFORM_WINDOWS
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #ifndef _WINSOCK_DEPRECATED_NO_WARNINGS
        #define _WINSOCK_DEPRECATED_NO_WARNINGS
    #endif

    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <mswsock.h>
    #include <cstddef>
#if defined(_MSC_VER)
    #pragma warning(disable: 4324)
#endif

    #pragma comment(lib, "ws2_32.lib")

    using socket_t = SOCKET;
    using ssize_t = std::ptrdiff_t;
    static constexpr socket_t invalid_socket = INVALID_SOCKET;
    static constexpr int socket_error_val = SOCKET_ERROR;

    inline void close_socket(socket_t s) noexcept {
        if (s != invalid_socket) {
            ::closesocket(s);
        }
    }

    inline int get_last_socket_error() noexcept {
        return ::WSAGetLastError();
    }

    inline bool set_nonblocking(socket_t s) noexcept {
        u_long mode = 1;
        return ::ioctlsocket(s, FIONBIO, &mode) == 0;
    }
#else
    #define HTTPLIB23_PLATFORM_POSIX

    #include <sys/socket.h>
    #include <sys/types.h>
    #include <sys/uio.h>
    #include <netinet/in.h>
    #include <netinet/tcp.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <fcntl.h>
    #include <netdb.h>
    #include <errno.h>
    #include <signal.h>

    #if defined(__APPLE__) || defined(__MACH__)
        #define HTTPLIB23_PLATFORM_MACOS
        #include <sys/event.h>
        #include <sys/time.h>
    #elif defined(__linux__)
        #define HTTPLIB23_PLATFORM_LINUX
        #include <sys/epoll.h>
        #include <sys/eventfd.h>
        #include <sys/sendfile.h>
        #include <poll.h>
        #if __has_include(<linux/io_uring.h>)
            #include <linux/io_uring.h>
            #include <sys/syscall.h>
            #include <sys/mman.h>
            #define HTTPLIB23_HAS_IO_URING 1
        #else
            #define HTTPLIB23_HAS_IO_URING 0
        #endif
    #endif

    using socket_t = int;
    static constexpr socket_t invalid_socket = -1;
    static constexpr int socket_error_val = -1;

    inline void close_socket(socket_t s) noexcept {
        if (s != invalid_socket) {
            ::close(s);
        }
    }

    inline int get_last_socket_error() noexcept {
        return errno;
    }

    inline bool set_nonblocking(socket_t s) noexcept {
        const int flags = ::fcntl(s, F_GETFL, 0);
        if (flags == -1) return false;
        return ::fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0;
    }
#endif

#ifdef DELETE
#undef DELETE
#endif
#ifdef ERROR
#undef ERROR
#endif
