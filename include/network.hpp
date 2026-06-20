#pragma once
#include <cstdint>
#include <string>
#include <vector>

void send_all(int fd, const uint8_t *buf, size_t len);

void recv_all(int fd, uint8_t *buf, size_t len);

void send_frame(int fd, const std::vector<uint8_t> &data);

std::vector<uint8_t> recv_frame(int fd);

void send_u64(int fd, uint64_t val);

uint64_t recv_u64(int fd);

int create_server(uint16_t port);

int connect_to(const std::string &host, uint16_t port);
