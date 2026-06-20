# Encrypted P2P Chat Client

A fully working, encrypted peer-to-peer chat application written in C++. Two instances connect directly over raw TCP sockets,
perform a Diffie-Hellman key exchange, then encrypt every message with
ChaCha20 before it ever leaves your machine.

---

## Screenshots

![p2p-chat-client](assets/p2p-client.png)

---

## Architecture at a Glance

```
┌──────────────────────────────────────────────────────────────────┐
│                        Alice's Process                           │
│                                                                  │
│   ┌──────────────┐    encrypt     ┌──────────────────────────┐   │
│   │  Thread B    │  (ChaCha20)    │     POSIX TCP Socket     │   │
│   │  "Talker"    │ ─────────────► │  send() ──► recv()       │   │
│   │  std::cin    │                │                          │   │
│   └──────────────┘                └────────────┬─────────────┘   │
│                                                │ decrypt         │
│   ┌──────────────┐                             ▼                 │
│   │  Thread A    │ ◄────────────── (ChaCha20)                    │
│   │  "Listener"  │                                               │
│   │  console out │                                               │
│   └──────────────┘                                               │
└──────────────────────────────────────────────────────────────────┘
```

---

## How the Three Pillars Work

### 1 · Multi-threading (`std::thread`)

Without threads, `std::cin` blocks the entire program — you can't receive a
message while typing. Two threads solve this:

| Thread | Nickname | Job |
|--------|----------|-----|
| Thread A | **Listener** | Loops on `recv()` → decrypts → prints to console |
| Thread B | **Talker**   | Loops on `std::cin` → encrypts → calls `send()` |

A `std::mutex` (`g_print_mtx`) ensures they never corrupt each other's
console output.

---

### 2 · Diffie-Hellman Key Exchange

Neither side ever sends a password. Instead:

```
Alice                                  Bob
  │                                      │
  │  private_a  = random secret          │  private_b = random secret
  │  public_A   = g^private_a mod p      │  public_B  = g^private_b mod p
  │                                      │
  │ ──────── public_A ─────────────────► │
  │ ◄──────── public_B ───────────────── │
  │                                      │
  │  shared = public_B^private_a mod p   │  shared = public_A^private_b mod p
  │                                      │
  └────── Both arrive at the SAME shared secret ──────────────────────┘
```

An attacker watching the wire only sees `public_A` and `public_B`, which are
mathematically infeasible to reverse without the private keys.

We use a 64-bit safe prime for portability (no OpenSSL dependency). In
production, use **X25519** (Curve25519) via libsodium or OpenSSL EVP.

---

### 3 · ChaCha20 Symmetric Encryption

After the handshake, the 64-bit shared secret is expanded into a 256-bit key
via a simple hash KDF. Every message is then encrypted with **ChaCha20**
(RFC 7539), a fast, secure stream cipher:

```
plaintext  ──► ChaCha20(key, counter) ──► ciphertext  ──► socket
socket     ──► ChaCha20(key, counter) ──► plaintext   ──► console
```

Each message carries a monotonically increasing **nonce counter** in its
header to prevent replay attacks.

---

## Wire Protocol

```
┌─────────────────────────────────────────────────────┐
│  4 bytes │ 8 bytes       │ N bytes                  │
│  length  │ nonce counter │ ChaCha20 ciphertext       │
└─────────────────────────────────────────────────────┘
```

---

## Building

**Requirements:** g++ with C++17 support (GCC 7+), Linux
No external libraries needed.

```bash
make          # builds ./chat
make clean    # remove binary
```

---

## Running

Open **two terminals** (or two machines on the same network):

**Terminal 1 – Server side (waits for connection):**
```bash
./chat server 9000
```

**Terminal 2 – Client side (connects to server):**
```bash
./chat client 127.0.0.1 9000
# or across a network:
./chat client 192.168.1.42 9000
```

You'll see the DH handshake play out, then start typing!

```
  [ DH ]  My private key (secret!): 3F2A1B9C7E4D5F80
  [ DH ]  My public key  (sent  ): A1C3E5F7B9D2E4F6
  [ DH ]  Peer public key (recv ): 7B3D5F1A9C2E4B6D
  [ DH ]  Shared secret  (match?): 2D4F6A8C1B3E5D7F
  [ ok ]  Shared secret established. Channel is encrypted.

  ✓ Connected to Bob – type messages and press Enter
  ✓ Type /quit to exit

  You: hello!
  Bob: hey, this is encrypted!
```

**Commands:**
- `/quit` or `/exit` — gracefully disconnect
- `Ctrl+D` — EOF disconnect

---

## File Structure

```
p2p-chat/
├── include/
│   ├── crypto.hpp    — DH session, ChaCha20, message encrypt/decrypt
│   └── network.hpp   — POSIX socket wrappers (send_all, recv_frame, etc.)
├── src/
│   └── main.cpp      — Threads, handshake, chat loop, ANSI UI
├── Makefile
└── README.md
```

---

## Security Notes

This is an **educational project** demonstrating the concepts. For production:

| This project | Production alternative |
|---|---|
| 64-bit DH over small prime | X25519 (Curve25519) via libsodium |
| Simple KDF (hash chain) | HKDF-SHA256 |
| ChaCha20 (no MAC) | ChaCha20-Poly1305 (authenticated) |
| No peer authentication | Certificate pinning or SRP |

The most important missing piece is **authentication** — DH alone prevents
passive eavesdropping but not a man-in-the-middle who intercepts both
connections.

---