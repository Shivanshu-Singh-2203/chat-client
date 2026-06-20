#include <arpa/inet.h>
#include <atomic>
#include <csignal>
#include <cstring>
#include <iostream>
#include <mutex>
#include <netinet/in.h>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

#include "../include/chat_ui.hpp"
#include "../include/crypto.hpp"
#include "../include/network.hpp"

static std::atomic<bool> g_running{true};

static void perform_handshake(int fd, bool is_server, uint32_t key_out[8]) {
        std::cout << "\n";
        info("Starting Diffie-Hellman key exchange…");

        DHSession dh;
        show_hex("My private key (secret!)", dh.private_key);
        show_hex("My public key  (sent  )", dh.public_key);

        if (is_server) {
                send_u64(fd, dh.public_key);
                uint64_t peer_pub = recv_u64(fd);
                show_hex("Peer public key (recv )", peer_pub);
                dh.compute_shared(peer_pub);
        } else {
                uint64_t peer_pub = recv_u64(fd);
                show_hex("Peer public key (recv )", peer_pub);
                dh.compute_shared(peer_pub);
                send_u64(fd, dh.public_key);
        }

        show_hex("Shared secret  (match?)", dh.shared_secret);

        ChaCha20::derive_key(dh.shared_secret, key_out);
        ok("Shared secret established. Channel is encrypted.");
}

static void listener_thread(int fd, const uint32_t key[8],
                            const std::string &peer_name) {
        uint32_t k[8];
        std::memcpy(k, key, 32);

        while (g_running.load()) {
                try {
                        auto frame = recv_frame(fd);
                        std::string plain = decrypt_message(frame, k);

                        {
                                std::lock_guard<std::mutex> lk(g_print_mtx);
                                std::cout << "\r\033[2K" << CLR_MAGENTA CLR_BOLD
                                          << "  " << peer_name << ": "
                                          << CLR_RESET << plain << "\n"
                                          << CLR_CYAN "  You: " CLR_RESET
                                          << std::flush;
                        }
                } catch (const std::exception &e) {
                        if (g_running.load()) {
                                err(std::string("Peer disconnected – ") +
                                    e.what());
                                g_running = false;
                        }
                        break;
                }
        }
}

static void chat_loop(int fd, const std::string &my_name,
                      const std::string &peer_name, const uint32_t key[8]) {
        uint32_t k[8];
        std::memcpy(k, key, 32);
        uint64_t send_counter = 0;

        std::thread listener(listener_thread, fd, k, peer_name);

        {
                std::lock_guard<std::mutex> lk(g_print_mtx);
                std::cout << CLR_GREEN CLR_BOLD << "  ✓ Connected to "
                          << peer_name << " – type messages and press Enter\n"
                          << "  ✓ Type /quit to exit\n"
                          << CLR_RESET "\n";
        }

        std::string line;
        while (g_running.load()) {
                {
                        std::lock_guard<std::mutex> lk(g_print_mtx);
                        std::cout << CLR_CYAN "  You: " CLR_RESET << std::flush;
                }

                if (!std::getline(std::cin, line))
                        break;
                if (line == "/quit" || line == "/exit") {
                        g_running = false;
                        break;
                }
                if (line.empty())
                        continue;

                try {
                        auto packet = encrypt_message(line, k, send_counter);
                        send_frame(fd, packet);

                        std::lock_guard<std::mutex> lk(g_print_mtx);
                        std::cout << "\033[A\r\033[2K" << CLR_BLUE CLR_BOLD
                                  << "  " << my_name << ": " << CLR_RESET
                                  << line << "\n";
                } catch (const std::exception &e) {
                        err(std::string("Send failed – ") + e.what());
                        g_running = false;
                        break;
                }
        }

        g_running = false;
        ::shutdown(fd, SHUT_RDWR);
        if (listener.joinable())
                listener.join();
        ::close(fd);

        std::cout << "\n" CLR_DIM "  [chat ended]\n" CLR_RESET "\n";
}

int main(int argc, char *argv[]) {
        signal(SIGPIPE, SIG_IGN);

        banner();

        if (argc < 3) {
                std::cerr << "  Usage:\n"
                          << "    " << argv[0] << " server <port>\n"
                          << "    " << argv[0] << " client <host> <port>\n\n";
                return 1;
        }

        std::string mode(argv[1]);

        bool is_server = (mode == "server");

        int peer_fd = -1;

        int server_listen_fd = -1;

        try {
                if (is_server) {
                        uint16_t port = (uint16_t)std::stoi(argv[2]);

                        info("Listening on port " + std::to_string(port) +
                             " …");

                        server_listen_fd = create_server(port);

                        sockaddr_in client_addr{};
                        socklen_t client_len = sizeof(client_addr);
                        peer_fd =
                            ::accept(server_listen_fd, (sockaddr *)&client_addr,
                                     &client_len);
                        if (peer_fd < 0)
                                throw std::runtime_error("accept() failed");
                        ::close(server_listen_fd);
                        server_listen_fd = -1;

                        char peer_ip[INET_ADDRSTRLEN];
                        inet_ntop(AF_INET, &client_addr.sin_addr, peer_ip,
                                  sizeof(peer_ip));
                        ok("Peer connected from " + std::string(peer_ip));
                } else {
                        if (argc < 4) {
                                std::cerr << "  client mode requires: <host> "
                                             "<port>\n";
                                return 1;
                        }
                        std::string host = argv[2];
                        uint16_t port = (uint16_t)std::stoi(argv[3]);
                        info("Connecting to " + host + ":" +
                             std::to_string(port) + " …");
                        peer_fd = connect_to(host, port);
                        ok("Connected!");
                }

                uint32_t session_key[8];
                perform_handshake(peer_fd, is_server, session_key);

                std::string my_name = is_server ? "Alice" : "Bob";
                std::string peer_name = is_server ? "Bob" : "Alice";
                chat_loop(peer_fd, my_name, peer_name, session_key);

        } catch (const std::exception &e) {
                err(e.what());
                if (peer_fd >= 0)
                        ::close(peer_fd);
                if (server_listen_fd >= 0)
                        ::close(server_listen_fd);
                return 1;
        }

        return 0;
}
