#ifndef _PATTERN_HPP_
#define _PATTERN_HPP_

#include "format.hpp"
#include <string>
#include <vector>

// One element of a parsed pattern string: either literal text or a placeholder
//   {[name=]FORMAT:[ORDER][TYPE]INDEX[.BIT][#COUNT][SCALE][@AREA]}
struct PatternItem {
    bool placeholder = false;
    std::string text;        // literal text, or the whole placeholder as written
    std::string name;        // optional name (used by the csv/json/influx outputs)
    std::string format;      // e.g. "%08x"
    char order = 0;          // 'a'..'j' (0 for coils / discrete inputs)
    Area area = Area::Holding;
    int index = 0;           // first register / bit address
    int count = 0;           // number of registers or bits read
    bool isText = false;     // %s: `count` registers as text
    ValueSpec spec;          // interpretation of numeric values
};

// Splits a pattern into literal text and placeholders. Formats, byte orders
// and address ranges are validated here, before anything is read.
// Throws std::runtime_error on an invalid placeholder.
std::vector<PatternItem> ParsePattern(const std::string &pattern);

#endif
