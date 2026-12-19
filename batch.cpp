#include "batch.hpp"
#include <algorithm>

using namespace std;

vector<Block> PlanBlocks(vector<Block> ranges, int maxGap, int maxCount) {
    sort(ranges.begin(), ranges.end(), [](const Block &a, const Block &b) {
        if (a.area != b.area) return a.area < b.area;
        return a.index < b.index || (a.index == b.index && a.count < b.count);
    });

    vector<Block> blocks;
    for (const Block &r : ranges) {
        if (r.count <= 0) continue;
        if (!blocks.empty() && blocks.back().area == r.area) {
            Block &cur = blocks.back();
            const int limit = maxCount > 0 ? maxCount : MaxPerRequest(r.area);
            const int newEnd = max(cur.end(), r.end());
            if (r.index - cur.end() <= maxGap && newEnd - cur.index <= limit) {
                cur.count = newEnd - cur.index;
                continue;
            }
        }
        blocks.push_back(r);
    }
    return blocks;
}
