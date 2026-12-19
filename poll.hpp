#ifndef _POLL_HPP_
#define _POLL_HPP_

#include "batch.hpp"
#include "pattern.hpp"
#include "reader.hpp"
#include <cstdint>
#include <map>
#include <string>
#include <vector>

class Poll {
private:
    const std::vector<PatternItem> Items;
    std::vector<Block> Ranges;   // registers used by the placeholders
    std::vector<Block> Plan;     // requests sent to the device

    // Returns how many entries of Plan now cover the block that was read.
    size_t ReadBlock(RegisterReader &reader, size_t planIndex, std::map<int, uint16_t> &regs);

public:
    // maxGap: how many unused registers may be read to join two placeholders
    // into one request (0 = only adjacent registers).
    explicit Poll(const std::string &pattern, int maxGap = MaxRegistersPerRequest);

    const std::vector<Block> &Requests() const { return Plan; }

    // Reads all registers used by the pattern and returns the filled-in text.
    std::string Render(RegisterReader &reader);
};

#endif
