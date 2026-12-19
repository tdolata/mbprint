#include "poll.hpp"
#include "format.hpp"

using namespace std;

static PollOptions WithGap(int maxGap) {
    PollOptions o;
    o.maxGap = maxGap;
    return o;
}

Poll::Poll(const string &pattern, int maxGap) : Poll(pattern, WithGap(maxGap)) {}

Poll::Poll(const string &pattern, const PollOptions &options) : Items(ParsePattern(pattern)), Options(options) {
    for (const PatternItem &it : Items)
        if (it.placeholder) Ranges.push_back({it.index, it.count, it.area});
    Plan = PlanBlocks(Ranges, Options.maxGap);
}

// Errors where the device answered (modbus exceptions) are not retried.
void Poll::ReadWithRetry(RegisterReader &reader, const Block &b, uint16_t *buf) {
    for (int attempt = 0;; attempt++) {
        try {
            reader.Read(b.area, b.index, b.count, buf);
            return;
        } catch (const ModbusError &e) {
            if (e.exception || attempt >= Options.retries) throw;
            reader.Recover();
        }
    }
}

// Reads Plan[planIndex]. If the device rejects it because the gaps contain
// addresses it does not have, the block is split permanently into parts
// that contain only adjacent addresses actually used by the pattern.
size_t Poll::ReadBlock(RegisterReader &reader, size_t planIndex, Data &data) {
    const Block b = Plan[planIndex];
    vector<uint16_t> buf(b.count);
    try {
        ReadWithRetry(reader, b, buf.data());
    } catch (const ModbusError &e) {
        if (!e.illegalAddress) {
            if (!Options.useErrorText) throw;
            LastErrors.push_back(e.what());
            return 1;   // the addresses stay missing
        }

        vector<Block> inside;
        for (const Block &r : Ranges)
            if (r.area == b.area && r.index >= b.index && r.end() <= b.end()) inside.push_back(r);
        vector<Block> parts = PlanBlocks(inside, 0);
        if (parts.size() == 1 && parts[0] == b) {   // nothing left to split
            if (!Options.useErrorText) throw;
            LastErrors.push_back(e.what());
            return 1;
        }

        Plan.erase(Plan.begin() + planIndex);
        Plan.insert(Plan.begin() + planIndex, parts.begin(), parts.end());
        size_t n = 0;
        while (n < parts.size()) n += ReadBlock(reader, planIndex + n, data);
        return n;
    }
    auto &area = data[(int)b.area];
    for (int i = 0; i < b.count; i++) area[b.index + i] = buf[i];
    return 1;
}

string Poll::Render(RegisterReader &reader) {
    Data data;
    LastErrors.clear();
    for (size_t i = 0; i < Plan.size();) i += ReadBlock(reader, i, data);

    string out;
    for (const PatternItem &it : Items) {
        if (!it.placeholder) {
            out += it.text;
            continue;
        }
        auto &area = data[(int)it.area];
        vector<uint16_t> v(it.count);
        bool missing = false;
        for (int i = 0; i < it.count; i++) {
            auto a = area.find(it.index + i);
            if (a == area.end()) missing = true;
            else v[i] = a->second;
        }
        if (missing) {
            out += Options.errorText;
            continue;
        }

        if (it.isText) out += FormatText(v.data(), it.count, it.order, it.format);
        else if (IsBitArea(it.area)) out += FormatValue(v[0] ? 1 : 0, it.spec, it.format);
        else out += FormatValue(Decode(v.data(), it.order), it.spec, it.format);
    }
    return out;
}
