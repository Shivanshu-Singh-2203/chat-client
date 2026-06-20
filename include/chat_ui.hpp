#pragma once

#include <cstdint>
#include <mutex>
#include <string>

#define CLR_RESET "\033[0m"
#define CLR_BOLD "\033[1m"
#define CLR_DIM "\033[2m"
#define CLR_RED "\033[31m"
#define CLR_GREEN "\033[32m"
#define CLR_YELLOW "\033[33m"
#define CLR_CYAN "\033[36m"
#define CLR_MAGENTA "\033[35m"
#define CLR_BLUE "\033[34m"

extern std::mutex g_print_mtx;

void banner();
void info(const std::string &msg);
void ok(const std::string &msg);
void err(const std::string &msg);
void show_hex(const std::string &label, uint64_t val);
