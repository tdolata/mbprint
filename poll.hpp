#ifndef _POLL_HPP_
#define _POLL_HPP_

#include "config.hpp"
#include "pattern.hpp"
#include "reader.hpp"
#include <string>
#include <vector>

class Poll {
private:
    const std::vector<PatternItem> Items;
public:
    explicit Poll(const std::string &pattern) : Items(ParsePattern(pattern)) {}

    // Reads all registers used by the pattern and returns the filled-in text.
    std::string Render(RegisterReader &reader) const;
};

#endif
