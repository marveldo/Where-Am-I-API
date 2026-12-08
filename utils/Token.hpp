#pragma once
#include <sodium.h>
#include <stdexcept>
#include <string>

// Edit tokens for shared trails (libsodium's random generator and SHA-256). Ids are UUIDs.
//
// A trail has no owner account. Whoever creates it gets an edit token once; the database keeps
// only its SHA-256. The token is 256 random bits, so a plain hash is enough: there's nothing to
// guess, unlike a password, and no slow hashing (argon2) is needed.
namespace token {

inline void init() {
    if (sodium_init() < 0) throw std::runtime_error("libsodium failed to initialise");
}

// 32 random bytes as URL-safe base64 (43 characters).
inline std::string newSecret() {
    unsigned char bytes[32];
    randombytes_buf(bytes, sizeof(bytes));
    char out[sodium_base64_ENCODED_LEN(sizeof(bytes), sodium_base64_VARIANT_URLSAFE_NO_PADDING)];
    sodium_bin2base64(out, sizeof(out), bytes, sizeof(bytes), sodium_base64_VARIANT_URLSAFE_NO_PADDING);
    return out;
}

inline std::string sha256Hex(const std::string& value) {
    unsigned char hash[crypto_hash_sha256_BYTES];
    crypto_hash_sha256(hash, reinterpret_cast<const unsigned char*>(value.data()), value.size());
    char hex[crypto_hash_sha256_BYTES * 2 + 1];
    sodium_bin2hex(hex, sizeof(hex), hash, sizeof(hash));
    return hex;
}

// Constant time, so response timing says nothing about how much of the token was right.
inline bool matches(const std::string& secret, const std::string& storedHash) {
    const std::string hash = sha256Hex(secret);
    return hash.size() == storedHash.size() && sodium_memcmp(hash.data(), storedHash.data(), hash.size()) == 0;
}

}
