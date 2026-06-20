#include "../include/chat_ui.hpp"

#include <iomanip>
#include <iostream>
#include <sstream>

std::mutex g_print_mtx;

void banner() {
        std::cout << "\n"
                  << CLR_CYAN CLR_BOLD
                  << "  ╔════════════════════════════════════════╗\n"
                  << "  ║          Encrypted P2P Chat            ║\n"
                  << "  ║  ChaCha20  •  Diffie-Hellman  •  POSIX ║\n"
                  << "  ╚════════════════════════════════════════╝\n"
                  << CLR_RESET "\n";
}

void info(const std::string &msg) {
        std::lock_guard<std::mutex> lk(g_print_mtx);
        std::cout << CLR_DIM "  [info]  " CLR_RESET << msg << "\n";
}

void ok(const std::string &msg) {
        std::lock_guard<std::mutex> lk(g_print_mtx);
        std::cout << CLR_GREEN "  [ ok ]  " CLR_RESET << msg << "\n";
}

void err(const std::string &msg) {
        std::lock_guard<std::mutex> lk(g_print_mtx);
        std::cerr << CLR_RED "  [ERR ]  " CLR_RESET << msg << "\n";
}

void show_hex(const std::string &label, uint64_t val) {
        std::ostringstream oss;
        oss << std::hex << std::uppercase << std::setw(16) << std::setfill('0')
            << val;
        std::lock_guard<std::mutex> lk(g_print_mtx);
        std::cout << CLR_YELLOW "  [ DH ]  " CLR_RESET << label << ": " CLR_BOLD
                  << oss.str() << CLR_RESET "\n";
}
