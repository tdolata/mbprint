#ifndef _BATCH_HPP_
#define _BATCH_HPP_

#include <vector>

// A range of holding registers.
struct Block {
    int index = 0;
    int count = 0;

    int end() const { return index + count; }
    bool operator==(const Block &o) const { return index == o.index && count == o.count; }
};

// Maximum number of registers in one "read holding registers" request.
constexpr int MaxRegistersPerRequest = 125;

// Merges the ranges into as few requests as possible. Two ranges end up in
// one request when the number of unused registers between them is at most
// `maxGap` and the request stays within `maxCount` registers.
std::vector<Block> PlanBlocks(std::vector<Block> ranges, int maxGap, int maxCount = MaxRegistersPerRequest);

#endif
