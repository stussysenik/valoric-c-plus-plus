// hash.hpp — FNV-1a 64-bit content hash, rendered as hex.
//
// The reference uses SHA-256 for op and version hashes. For the port, FNV-1a
// provides the same properties we need (deterministic, well-distributed,
// content-addressed) without a crypto dependency. The hash names an op or a
// version; it is not a security boundary.

#pragma once

#include <cstdint>
#include <string>

namespace valoric {

// FNV-1a 64-bit. Returns a 16-hex-char string.
inline std::string fnv1a_hex(const std::string& bytes) {
    uint64_t h = 14695981039346656037ull; // FNV offset basis
    for (unsigned char c : bytes) {
        h ^= static_cast<uint64_t>(c);
        h *= 1099511628211ull; // FNV prime
    }
    // Mix the length in so "" and "0" differ.
    h ^= bytes.size() * 0x9E3779B97F4A7C15ull;
    h *= 1099511628211ull;

    const char* hex = "0123456789abcdef";
    std::string out(16, '0');
    for (int i = 15; i >= 0; --i) {
        out[i] = hex[h & 0xF];
        h >>= 4;
    }
    return out;
}

} // namespace valoric
