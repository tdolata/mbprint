#include "batch.hpp"
#include <algorithm>

using namespace std;

vector<Block> PlanBlocks(vector<Block> ranges, int maxGap, int maxCount) {
    sort(ranges.begin(), ranges.end(), [](const Block &a, const Block &b) {
        return a.index < b.index || (a.index == b.index && a.count < b.count);
    });

    vector<Block> blocks;
    for (const Block &r : ranges) {
        if (r.count <= 0) continue;
        if (!blocks.empty()) {
            Block &cur = blocks.back();
            const int newEnd = max(cur.end(), r.end());
            if (r.index - cur.end() <= maxGap && newEnd - cur.index <= maxCount) {
                cur.count = newEnd - cur.index;
                continue;
            }
        }
        blocks.push_back(r);
    }
    return blocks;
}
