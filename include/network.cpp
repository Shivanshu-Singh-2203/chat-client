#include "socket.hpp"

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>

#include <stdexcept>
#include <string>
#include <vector>

#include <sys/socket.h>
#include <unistd.h>

// low level send
void send_all(int fd, const uint8_t *buf, size_t len) {
        size_t curr_sent = 0;
        while (curr_sent < len) {
                ssize_t n =
                    ::send(fd, buf + curr_sent, len - curr_sent, MSG_NOSIGNAL);
                if (n <= 0) {
                        throw std::runtime_error(
                            "send() failed : connection lost");
                }
                curr_sent += n;
        }
}

// low level recieve
void recv_all(int fd, uint8_t *buf, size_t len) {
        size_t curr_recv = 0;

        while (curr_recv < len) {

                ssize_t n = ::recv(fd, buf + curr_recv, len - curr_recv, 0);

                if (n <= 0) {
                        throw std::runtime_error(
                            "recv() failed : connection lost");
                }

                curr_recv += n;
        }
}

void send_frame(int fd, const std::vector<uint8_t> &data) {
        uint32_t len = data.size();
        uint8_t hdr[4];

        hdr[0] = (len >> 24) & 0xff;
        hdr[1] = (len >> 16) & 0xff;
        hdr[2] = (len >> 8) & 0xff;
        hdr[3] = len & 0xff;
        send_all(fd, hdr, 4);
        send_all(fd, data.data(), data.size());
}

// =====================================================
// Receive framed message
//
// Reads:
//
// [4 bytes length]
//
// then:
//
// [payload]
//
// =====================================================

std::vector<uint8_t> recv_frame(int fd) {

        uint8_t hdr[4];
        recv_all(fd, hdr, 4);
        uint32_t len = ((uint32_t)hdr[0] << 24) | ((uint32_t)hdr[1] << 16) |
                       ((uint32_t)hdr[2] << 8) | (uint32_t)hdr[3];
        // maximum 10 MB frame
        if (len > 10 * 1024 * 1024) {
                throw std::runtime_error("Frame too large");
        }

        std::vector<uint8_t> payload(len);
        recv_all(fd, payload.data(), len);
        return payload;
}

// tcp server
int create_server(uint16_t port) {
        int server = ::socket(AF_INET, SOCK_STREAM, 0);
        if (server < 0) {
                throw std::runtime_error("socket() failed");
        }

        int opt = 1;
        setsockopt(server, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = INADDR_ANY;
        addr.sin_port = htons(port);

        if (::bind(server, (sockaddr *)&addr, sizeof(addr)) < 0) {
                close(server);
                throw std::runtime_error("bind() failed - port " +
                                         std::to_string(port) + " in use?");
        }

        if (::listen(server, 5) < 0) {
                close(server);
                throw std::runtime_error("listen() failed");
        }

        return server;
}

// connect client to server
int connect_to(const std::string &host, uint16_t port) {

        int fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0) {
                throw std::runtime_error("socket() failed");
        }

        addrinfo hints{}, *res;
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;

        if (::getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints,
                          &res) != 0) {
                close(fd);
                throw std::runtime_error("getaddrinfo() failed for host: " +
                                         host);
        }

        if (::connect(fd, res->ai_addr, res->ai_addrlen) < 0) {
                freeaddrinfo(res);
                close(fd);
                throw std::runtime_error("connect() failed");
        }

        freeaddrinfo(res);
        return fd;
}
