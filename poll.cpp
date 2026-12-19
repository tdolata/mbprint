#include "poll.hpp"
#include "format.hpp"

using namespace std;

Poll::Poll(const string &pattern, int maxGap) : Items(ParsePattern(pattern)) {
    for (const PatternItem &it : Items)
        if (it.placeholder) Ranges.push_back({it.index, it.count});
    Plan = PlanBlocks(Ranges, maxGap);
}

// Reads Plan[planIndex]. If the device rejects it because the gaps contain
// registers it does not have, the block is split permanently into parts
// that contain only adjacent registers actually used by the pattern.
size_t Poll::ReadBlock(RegisterReader &reader, size_t planIndex, map<int, uint16_t> &regs) {
    const Block b = Plan[planIndex];
    vector<uint16_t> buf(b.count);
    try {
        reader.Read(b.index, b.count, buf.data());
    } catch (const ModbusError &e) {
        if (!e.illegalAddress) throw;

        vector<Block> inside;
        for (const Block &r : Ranges)
            if (r.index >= b.index && r.end() <= b.end()) inside.push_back(r);
        vector<Block> parts = PlanBlocks(inside, 0);
        if (parts.size() == 1 && parts[0] == b) throw;   // nothing left to split

        Plan.erase(Plan.begin() + planIndex);
        Plan.insert(Plan.begin() + planIndex, parts.begin(), parts.end());
        size_t n = 0;
        while (n < parts.size()) n += ReadBlock(reader, planIndex + n, regs);
        return n;
    }
    for (int i = 0; i < b.count; i++) regs[b.index + i] = buf[i];
    return 1;
}

string Poll::Render(RegisterReader &reader) {
    map<int, uint16_t> regs;
    for (size_t i = 0; i < Plan.size();) i += ReadBlock(reader, i, regs);

    string out;
    for (const PatternItem &it : Items) {
        if (!it.placeholder) {
            out += it.text;
            continue;
        }
        const uint16_t v[2] = {regs[it.index], it.count == 2 ? regs[it.index + 1] : (uint16_t)0};
        out += Format(Decode(v, it.order), it.count * 16, it.format);
    }
    return out;
}
