#pragma once

#include <atomic>
#include <cstring>
#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using ryu_socket_t = SOCKET;
inline constexpr ryu_socket_t RYU_INVALID_SOCKET = INVALID_SOCKET;
inline void ryu_close_socket(ryu_socket_t s) { closesocket(s); }
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using ryu_socket_t = int;
inline constexpr ryu_socket_t RYU_INVALID_SOCKET = -1;
inline void ryu_close_socket(ryu_socket_t s) { close(s); }
#endif

namespace ryu_rt {

namespace http_detail {
inline void ensure_socket_init() {
#if defined(_WIN32)
    static bool initialized = false;
    if (!initialized) {
        WSADATA wsa{};
        WSAStartup(MAKEWORD(2, 2), &wsa);
        initialized = true;
    }
#endif
}

inline std::string read_http_request(ryu_socket_t sock) {
    std::string data;
    char buf[4096];
    while (true) {
        int n = static_cast<int>(recv(sock, buf, sizeof(buf), 0));
        if (n <= 0) break;
        data.append(buf, n);
        if (data.find("\r\n\r\n") != std::string::npos) {
            break;
        }
    }
    return data;
}
} // namespace http_detail

// 1. http.server.BaseHTTPRequestHandler
class BaseHTTPRequestHandler {
public:
    std::string command;
    std::string path;
    std::string request_version = "HTTP/1.1";
    std::unordered_map<std::string, std::string> headers;

    virtual ~BaseHTTPRequestHandler() = default;

    // 継承先でオーバーライドするメソッド
    virtual void do_GET() {
        send_response(404);
        send_header("Content-Type", "text/plain");
        end_headers();
        wfile_write("Not Found\n");
    }

    virtual void do_POST() {
        send_response(404);
        send_header("Content-Type", "text/plain");
        end_headers();
        wfile_write("Not Found\n");
    }

    void send_response(int code, const std::string& message = "") {
        status_code_ = code;
        status_msg_ = message.empty() ? default_reason(code) : message;
        resp_headers_.clear();
    }

    void send_header(const std::string& key, const std::string& value) {
        resp_headers_.emplace_back(key, value);
    }

    void end_headers() {
        std::ostringstream oss;
        oss << "HTTP/1.1 " << status_code_ << " " << status_msg_ << "\r\n";
        for (const auto& [k, v] : resp_headers_) {
            oss << k << ": " << v << "\r\n";
        }
        oss << "Connection: close\r\n\r\n";
        std::string head = oss.str();
        send(client_sock_, head.c_str(), static_cast<int>(head.size()), 0);
        headers_sent_ = true;
    }

    void wfile_write(const std::string& body) {
        if (!headers_sent_) end_headers();
        send(client_sock_, body.c_str(), static_cast<int>(body.size()), 0);
    }

    void _handle_socket(ryu_socket_t sock) {
        client_sock_ = sock;
        headers_sent_ = false;
        std::string raw = http_detail::read_http_request(sock);
        if (raw.empty()) return;

        std::istringstream iss(raw);
        std::string line;
        if (!std::getline(iss, line)) return;
        if (!line.empty() && line.back() == '\r') line.pop_back();

        std::istringstream rl(line);
        rl >> command >> path >> request_version;

        while (std::getline(iss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) break;
            auto pos = line.find(':');
            if (pos != std::string::npos) {
                std::string k = line.substr(0, pos);
                std::string v = line.substr(pos + 1);
                while (!v.empty() && v.front() == ' ') v.erase(v.begin());
                headers[k] = v;
            }
        }

        if (command == "GET") {
            do_GET();
        } else if (command == "POST") {
            do_POST();
        } else {
            send_response(405);
            end_headers();
            wfile_write("Method Not Allowed\n");
        }
    }

protected:
    ryu_socket_t client_sock_ = RYU_INVALID_SOCKET;
    int status_code_ = 200;
    std::string status_msg_ = "OK";
    bool headers_sent_ = false;
    std::vector<std::pair<std::string, std::string>> resp_headers_;

    static std::string default_reason(int code) {
        switch (code) {
            case 200: return "OK";
            case 201: return "Created";
            case 400: return "Bad Request";
            case 404: return "Not Found";
            case 405: return "Method Not Allowed";
            case 500: return "Internal Server Error";
            default:  return "OK";
        }
    }
};

// 2. http.server.ThreadingHTTPServer
class ThreadingHTTPServer {
public:
    using HandlerFactory = std::function<std::unique_ptr<BaseHTTPRequestHandler>()>;

    ThreadingHTTPServer(const std::string& host, int port, HandlerFactory factory)
        : host_(host), port_(port), factory_(std::move(factory)) {}

    void serve_forever() {
        http_detail::ensure_socket_init();
        server_sock_ = socket(AF_INET, SOCK_STREAM, 0);
        if (server_sock_ == RYU_INVALID_SOCKET) {
            throw std::runtime_error("ThreadingHTTPServer: failed to create socket");
        }

        int opt = 1;
#if defined(_WIN32)
        setsockopt(server_sock_, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));
#else
        setsockopt(server_sock_, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(static_cast<uint16_t>(port_));
        if (host_.empty() || host_ == "0.0.0.0") {
            addr.sin_addr.s_addr = INADDR_ANY;
        } else {
            inet_pton(AF_INET, host_.c_str(), &addr.sin_addr);
        }

        if (bind(server_sock_, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
            ryu_close_socket(server_sock_);
            throw std::runtime_error("ThreadingHTTPServer: bind failed on port " + std::to_string(port_));
        }

        if (listen(server_sock_, 16) != 0) {
            ryu_close_socket(server_sock_);
            throw std::runtime_error("ThreadingHTTPServer: listen failed");
        }

        running_ = true;
        while (running_) {
            sockaddr_in cli{};
            socklen_t cli_len = sizeof(cli);
            ryu_socket_t client_sock = accept(server_sock_, reinterpret_cast<sockaddr*>(&cli), &cli_len);
            if (client_sock == RYU_INVALID_SOCKET) continue;

            std::thread([this, client_sock]() {
                try {
                    auto handler = factory_();
                    if (handler) handler->_handle_socket(client_sock);
                } catch (...) {
                }
                ryu_close_socket(client_sock);
            }).detach();
        }
    }

    void server_close() {
        running_ = false;
        if (server_sock_ != RYU_INVALID_SOCKET) {
            ryu_close_socket(server_sock_);
            server_sock_ = RYU_INVALID_SOCKET;
        }
    }

private:
    std::string host_;
    int port_;
    HandlerFactory factory_;
    ryu_socket_t server_sock_ = RYU_INVALID_SOCKET;
    std::atomic<bool> running_{false};
};

// 3. http.client
struct HTTPResponse {
    int status = 0;
    std::string body;
    std::string read() const { return body; }
};

class HTTPConnection {
public:
    HTTPConnection(std::string host, int port = 80)
        : host_(std::move(host)), port_(port) {}

    void request(const std::string& method,
                 const std::string& path,
                 const std::string& body = "") {
        http_detail::ensure_socket_init();
        ryu_socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock == RYU_INVALID_SOCKET) {
            throw std::runtime_error("HTTPConnection: failed to create socket");
        }

        addrinfo hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        addrinfo* res = nullptr;
        std::string port_str = std::to_string(port_);
        if (getaddrinfo(host_.c_str(), port_str.c_str(), &hints, &res) != 0 || !res) {
            ryu_close_socket(sock);
            throw std::runtime_error("HTTPConnection: failed to resolve host " + host_);
        }

        if (connect(sock, res->ai_addr, static_cast<int>(res->ai_addrlen)) != 0) {
            freeaddrinfo(res);
            ryu_close_socket(sock);
            throw std::runtime_error("HTTPConnection: connect failed");
        }
        freeaddrinfo(res);

        std::ostringstream req;
        req << method << " " << path << " HTTP/1.1\r\n"
            << "Host: " << host_ << "\r\n";
        if (!body.empty()) {
            req << "Content-Length: " << body.size() << "\r\n";
        }
        req << "Connection: close\r\n\r\n" << body;
        std::string req_str = req.str();
        send(sock, req_str.c_str(), static_cast<int>(req_str.size()), 0);

        std::string raw;
        char buf[4096];
        while (true) {
            int n = static_cast<int>(recv(sock, buf, sizeof(buf), 0));
            if (n <= 0) break;
            raw.append(buf, n);
        }
        ryu_close_socket(sock);

        last_response_ = {};
        auto hdr_end = raw.find("\r\n\r\n");
        std::string header_part = (hdr_end != std::string::npos) ? raw.substr(0, hdr_end) : raw;
        last_response_.body = (hdr_end != std::string::npos) ? raw.substr(hdr_end + 4) : "";

        std::istringstream iss(header_part);
        std::string ver;
        iss >> ver >> last_response_.status;
    }

    HTTPResponse getresponse() const { return last_response_; }
    void close() {}

private:
    std::string host_;
    int port_;
    HTTPResponse last_response_;
};

template <typename HandlerT>
inline ThreadingHTTPServer ryu_http_threading_server(const std::string& host, int port) {
    return ThreadingHTTPServer(host, port, []() {
        return std::make_unique<HandlerT>();
    });
}

inline HTTPConnection ryu_http_client_connection(const std::string& host, int port = 80) {
    return HTTPConnection(host, port);
}

} // namespace ryu_rt

namespace ryu::import_sys::modules::http {

template <typename Sig, typename Kind>
inline const std::unordered_map<std::string, Sig>& exports() {
    static const std::unordered_map<std::string, Sig> table = {
        {"server.BaseHTTPRequestHandler", {"ryu_rt::BaseHTTPRequestHandler", {}, Kind::Unknown}},
        {"server.ThreadingHTTPServer",    {"ryu_rt::ThreadingHTTPServer",    {}, Kind::Unknown}},
        {"client.HTTPConnection",         {"ryu_rt::HTTPConnection",         {}, Kind::Unknown}},
    };
    return table;
}

} // namespace ryu::import_sys::modules::http
