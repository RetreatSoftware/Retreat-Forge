#include "retreat_forge_generator/files.hpp"

#include <cstdint>
#include <format>
#include <string_view>

namespace retreat::forge_generator {

std::string fingerprint_of(std::string_view bytes) {
    constexpr std::uint64_t offset_basis = 14695981039346656037ULL;
    constexpr std::uint64_t prime = 1099511628211ULL;
    std::uint64_t hash = offset_basis;
    for (const char byte : bytes) {
        hash ^= static_cast<std::uint8_t>(byte);
        hash *= prime;
    }
    return std::format("fnv1a64:{:016x}", hash);
}

}  // namespace retreat::forge_generator
