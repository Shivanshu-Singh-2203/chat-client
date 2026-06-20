#pragma once

#include <string>
#include <vector>
#include <cstdint>

using namespace std;

// send and recieve
void send_all(int fd, const uint8_t* buf, size_t len);
void recv_all(int fd, uint8_t* buf, size_t len);


// framing
void send_frame(int fd, const vector<uint8_t>& data);
vector<uint8_t> recv_frame(int fd);
uint8_t recv_u64(int fd);

// server
int create_server(uint8_t port);
int connect_to(const string& host, uint16_t port);