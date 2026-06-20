#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace DH {

extern const std::string P_HEX;
extern const uint64_t G;

extern const uint64_t P_SMALL;
extern const uint64_t G_SMALL;
}

__uint128_t u128(uint64_t v);

uint64_t powmod(uint64_t base, uint64_t exp, uint64_t mod);

struct DHSession {
        uint64_t private_key;
        uint64_t public_key;
        uint64_t shared_secret;

        DHSession();
        void compute_shared(uint64_t peer_public);
};

namespace ChaCha20 {
uint32_t rotl32(uint32_t v, int n);

struct State {
        uint32_t s[16];
};

State block(const uint32_t key[8], uint64_t counter, const uint32_t nonce[3]);

void derive_key(uint64_t secret, uint32_t key_out[8]);

void crypt(const uint32_t key[8], uint64_t counter, const uint32_t nonce[3],
          uint8_t *data, size_t len);
}

struct EncryptedMessage {
        uint64_t nonce_counter = 0;
        std::vector<uint8_t> ciphertext;
};

std::vector<uint8_t> encrypt_message(const std::string &plaintext,
                                     const uint32_t key[8], uint64_t &counter);

std::string decrypt_message(const std::vector<uint8_t> &packet,
                            const uint32_t key[8]);
