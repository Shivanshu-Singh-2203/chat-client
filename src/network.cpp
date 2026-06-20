#include "../include/network.hpp"

#include <cstring>
#include <stdexcept>

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

void send_all(int fd, const uint8_t *buf, size_t len) {
        size_t sent = 0;
        while (sent < len) {
                ssize_t n = ::send(fd, buf + sent, len - sent, MSG_NOSIGNAL);
                if (n <= 0)
                        throw std::runtime_error(
                            "send() failed: connection lost");
                sent += n;
        }
}

void recv_all(int fd, uint8_t *buf, size_t len) {
        size_t got = 0;
        while (got < len) {
                ssize_t n = ::recv(fd, buf + got, len - got, 0);
                if (n <= 0)
                        throw std::runtime_error(
                            "recv() failed: connection lost");
                got += n;
        }
}

void send_frame(int fd, const std::vector<uint8_t> &data) {
        send_all(fd, data.data(), data.size());
}

std::vector<uint8_t> recv_frame(int fd) {
        uint8_t hdr[4];
        recv_all(fd, hdr, 4);
        uint32_t len = ((uint32_t)hdr[0] << 24) | ((uint32_t)hdr[1] << 16) |
                       ((uint32_t)hdr[2] << 8) | (uint32_t)hdr[3];
        if (len > 10 * 1024 * 1024)
                throw std::runtime_error("Frame too large");
        std::vector<uint8_t> payload(len + 4);
        payload[0] = hdr[0];
        payload[1] = hdr[1];
        payload[2] = hdr[2];
        payload[3] = hdr[3];
        recv_all(fd, payload.data() + 4, len);
        return payload;
}

void send_u64(int fd, uint64_t val) {
        uint8_t buf[8];
        for (int i = 7; i >= 0; i--) {
                buf[i] = val & 0xFF;
                val >>= 8;
        }
        send_all(fd, buf, 8);
}

uint64_t recv_u64(int fd) {
        uint8_t buf[8];
        recv_all(fd, buf, 8);
        uint64_t val = 0;
        for (int i = 0; i < 8; i++)
                val = (val << 8) | buf[i];
        return val;
}

int create_server(uint16_t port) {
        int srv = ::socket(AF_INET, SOCK_STREAM, 0);
        if (srv < 0)
                throw std::runtime_error("socket() failed");

        int opt = 1;
        setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = INADDR_ANY;
        addr.sin_port = htons(port);

        if (::bind(srv, (sockaddr *)&addr, sizeof(addr)) < 0)
                throw std::runtime_error("bind() failed – port " +
                                         std::to_string(port) + " in use?");
        if (::listen(srv, 1) < 0)
                throw std::runtime_error("listen() failed");

        return srv;
}

int connect_to(const std::string &host, uint16_t port) {
        int fd = ::socket(AF_INET, SOCK_STREAM, 0);
        if (fd < 0)
                throw std::runtime_error("socket() failed");

        addrinfo hints{}, *res;
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_STREAM;
        if (::getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints,
                          &res) != 0)
                throw std::runtime_error("getaddrinfo() failed for host: " +
                                         host);

        if (::connect(fd, res->ai_addr, res->ai_addrlen) < 0) {
                freeaddrinfo(res);
                throw std::runtime_error(
                    "connect() failed – is the server running?");
        }
        freeaddrinfo(res);
        return fd;
}
