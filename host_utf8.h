#pragma once

// UTF-8 without a library: cutting a text to a size and reading its characters.

#include <cstddef>
#include <cstdint>

// How much of `text` (`length` bytes) fits in `max` bytes without cutting a
// character in half: `length` when it all fits.
size_t host_utf8_cut(const char* text, size_t length, size_t max);

// The next code point of *text, which moves past it; 0 at the end. What isn't
// a character (a stray byte, one cut short, an overlong form, a surrogate)
// comes out as U+FFFD.
uint32_t host_utf8_next(const char** text);
