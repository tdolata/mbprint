#ifndef _BATCH_HPP_
#define _BATCH_HPP_

#include "format.hpp"
#include <vector>

// A range of registers or bits of one area.
struct Block {
    int index = 0;
    int count = 0;
    Area area = Area::Holding;

    int end() const { return index + count; }
    bool operator==(const Block &o) const { return index == o.index && count == o.count && area == o.area; }
};

// Maximum number of registers / bits in one read request.
constexpr int MaxRegistersPerRequest = 125;
constexpr int MaxBitsPerRequest = 2000;

inline int MaxPerRequest(Area a) { return IsBitArea(a) ? MaxBitsPerRequest : MaxRegistersPerRequest; }

// Merges the ranges into as few requests as possible. Two ranges of the same
// area end up in one request when the number of unused addresses between them
// is at most `maxGap` and the request stays within `maxCount` (0 = the
// protocol limit of the area).
std::vector<Block> PlanBlocks(std::vector<Block> ranges, int maxGap, int maxCount = 0);

#endif
