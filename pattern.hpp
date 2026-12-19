#ifndef _PATTERN_HPP_
#define _PATTERN_HPP_

#include <string>
#include <vector>

// One element of a parsed pattern string: either literal text or a
// placeholder {format:orderINDEX}.
struct PatternItem {
    bool placeholder = false;
    std::string text;      // literal text, or the whole placeholder as written
    std::string format;    // e.g. "%08x"
    char order = 0;        // 'a'..'f'
    int index = 0;         // first register
    int count = 0;         // number of registers (1 or 2)
};

// Splits a pattern into literal text and placeholders. Formats, byte orders
// and register ranges are validated here, before anything is read.
// Throws std::runtime_error on an invalid placeholder.
std::vector<PatternItem> ParsePattern(const std::string &pattern);

#endif
