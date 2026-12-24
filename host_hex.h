#pragma once

// Bytes as hex text and back: keys, signatures and hashes in our files.

#include <cstddef>
#include <cstdint>

// "6f1c...e2" -> `size` bytes. False unless `text` is exactly 2 * size hex
// digits (`text_size` characters, upper or lower case); `out` is then not to
// be used.
bool host_hex_to_bytes(const char* text, size_t text_size, uint8_t* out, size_t size);

// `size` bytes -> lower case hex, always terminated: 2 * size + 1 of `capacity`
// for all of them; with less room, as many whole bytes as fit.
void host_bytes_to_hex(const uint8_t* data, size_t size, char* out, size_t capacity);
