#include "../include/crypto.hpp"
#include <algorithm>
#include <random>
#include <stdexcept>

namespace DH {
const std::string P_HEX = "FFFFFFFFFFFFFFFFC90FDAA22168C234C4C6628B80DC1CD1"
                          "29024E088A67CC74020BBEA63B139B22514A08798E3404DD"
                          "EF9519B3CD3A431B302B0A6DF25F14374FE1356D6D51C245"
                          "E485B576625E7EC6F44C42E9A637ED6B0BFF5CB6F406B7ED"
                          "EE386BFB5A899FA5AE9F24117C4B1FE649286651ECE45B3D"
                          "C2007CB8A163BF0598DA48361C55D39A69163FA8FD24CF5F"
                          "83655D23DCA3AD961C62F356208552BB9ED529077096966D"
                          "670C354E4ABC9804F1746C08CA18217C32905E462E36CE3B"
                          "E39E772C180E86039B2783A2EC07A28FB5C55DF06F4C52C9"
                          "DE2BCBF6955817183995497CEA956AE515D2261898FA0510"
                          "15728E5A8AACAA68FFFFFFFFFFFFFFFF";
const uint64_t G = 2;

const uint64_t P_SMALL = 0xFFFFFFFFFFFFFFC5ULL;
const uint64_t G_SMALL = 5;
} // namespace DH

__uint128_t u128(uint64_t v) { return (__uint128_t)v; }

uint64_t powmod(uint64_t base, uint64_t exp, uint64_t mod) {
        __uint128_t result = 1;
        __uint128_t b = base % mod;
        while (exp > 0) {
                if (exp & 1)
                        result = result * b % mod;
                b = b * b % mod;
                exp >>= 1;
        }
        return (uint64_t)result;
}

DHSession::DHSession() {
        std::random_device rd;
        std::mt19937_64 rng(rd());

        private_key = (rng() % (DH::P_SMALL - 3)) + 2;
        public_key = powmod(DH::G_SMALL, private_key, DH::P_SMALL);
        shared_secret = 0;
}

void DHSession::compute_shared(uint64_t peer_public) {
        shared_secret = powmod(peer_public, private_key, DH::P_SMALL);
}

namespace ChaCha20 {

uint32_t rotl32(uint32_t v, int n) { return (v << n) | (v >> (32 - n)); }

#define QR(a, b, c, d)                                                         \
        a += b;                                                                \
        d ^= a;                                                                \
        d = rotl32(d, 16);                                                     \
        c += d;                                                                \
        b ^= c;                                                                \
        b = rotl32(b, 12);                                                     \
        a += b;                                                                \
        d ^= a;                                                                \
        d = rotl32(d, 8);                                                      \
        c += d;                                                                \
        b ^= c;                                                                \
        b = rotl32(b, 7);

State block(const uint32_t key[8], uint64_t counter, const uint32_t nonce[3]) {
        State st;

        st.s[0] = 0x61707865;
        st.s[1] = 0x3320646e;
        st.s[2] = 0x79622d32;
        st.s[3] = 0x6b206574;
        for (int i = 0; i < 8; i++)
                st.s[4 + i] = key[i];
        st.s[12] = (uint32_t)(counter & 0xFFFFFFFF);
        st.s[13] = (uint32_t)(counter >> 32);
        st.s[14] = nonce[0];
        st.s[15] = nonce[1];

        State working = st;
        auto &w = working.s;
        for (int i = 0; i < 10; i++) {
                QR(w[0], w[4], w[8], w[12])
                QR(w[1], w[5], w[9], w[13])
                QR(w[2], w[6], w[10], w[14]) QR(w[3], w[7], w[11], w[15])
                    QR(w[0], w[5], w[10], w[15]) QR(w[1], w[6], w[11], w[12])
                        QR(w[2], w[7], w[8], w[13]) QR(w[3], w[4], w[9], w[14])
        }
        for (int i = 0; i < 16; i++)
                working.s[i] += st.s[i];
        return working;
}
#undef QR

void derive_key(uint64_t secret, uint32_t key_out[8]) {

        uint64_t h = secret;
        for (int i = 0; i < 8; i++) {
                h ^= (h >> 33);
                h *= 0xff51afd7ed558ccdULL;
                h ^= (h >> 33);
                h *= 0xc4ceb9fe1a85ec53ULL;
                h ^= (h >> 33);
                key_out[i] = (uint32_t)(h ^ (h >> 32));
        }
}

void crypt(const uint32_t key[8], uint64_t counter, const uint32_t nonce[3],
           uint8_t *data, size_t len) {
        size_t offset = 0;
        while (offset < len) {
                State blk = block(key, counter++, nonce);

                std::array<uint8_t, 64> keystream;
                for (int i = 0; i < 16; i++) {
                        keystream[i * 4 + 0] = blk.s[i] & 0xFF;
                        keystream[i * 4 + 1] = (blk.s[i] >> 8) & 0xFF;
                        keystream[i * 4 + 2] = (blk.s[i] >> 16) & 0xFF;
                        keystream[i * 4 + 3] = (blk.s[i] >> 24) & 0xFF;
                }
                size_t chunk = std::min((size_t)64, len - offset);
                for (size_t j = 0; j < chunk; j++)
                        data[offset + j] ^= keystream[j];
                offset += chunk;
        }
}

} // namespace ChaCha20

std::vector<uint8_t> encrypt_message(const std::string &plaintext,
                                     const uint32_t key[8], uint64_t &counter) {
        EncryptedMessage msg;
        msg.nonce_counter = counter++;
        msg.ciphertext.assign(plaintext.begin(), plaintext.end());

        uint32_t nonce[3] = {0x4e6f6e63, 0x65202020, 0x00000000};
        ChaCha20::crypt(key, msg.nonce_counter, nonce, msg.ciphertext.data(),
                        msg.ciphertext.size());

        uint32_t total_len = (uint32_t)(8 + msg.ciphertext.size());
        std::vector<uint8_t> packet;
        packet.push_back((total_len >> 24) & 0xFF);
        packet.push_back((total_len >> 16) & 0xFF);
        packet.push_back((total_len >> 8) & 0xFF);
        packet.push_back((total_len) & 0xFF);
        for (int i = 7; i >= 0; i--)
                packet.push_back((msg.nonce_counter >> (i * 8)) & 0xFF);
        for (auto b : msg.ciphertext)
                packet.push_back(b);
        return packet;
}

std::string decrypt_message(const std::vector<uint8_t> &packet,
                            const uint32_t key[8]) {
        if (packet.size() < 12)
                throw std::runtime_error("Packet too small");
        uint64_t nc = 0;
        for (int i = 0; i < 8; i++)
                nc = (nc << 8) | packet[4 + i];
        std::vector<uint8_t> ct(packet.begin() + 12, packet.end());
        uint32_t nonce[3] = {0x4e6f6e63, 0x65202020, 0x00000000};
        ChaCha20::crypt(key, nc, nonce, ct.data(), ct.size());
        return std::string(ct.begin(), ct.end());
}
