#pragma once

// FNV-1a, 64 bits: a number that changes when what it was made from does (a
// summary compared each loop, a cache's key). Not for security. Start from
// HOST_HASH_START and mix each value in, always in the same order:
//
//   uint64_t hash = HOST_HASH_START;
//   hash = host_hash_mix(hash, value);

#include <cstdint>

constexpr uint64_t HOST_HASH_START = 14695981039346656037ull;

// One step, over a whole value (a byte at a time, it is FNV-1a as published).
inline uint64_t host_hash_mix(uint64_t hash, uint64_t value)
{
    return (hash ^ value) * 1099511628211ull;
}
