#include "poll.hpp"
#include "format.hpp"
#include <cstring>
#include <set>

using namespace std;

static PollOptions WithGap(int maxGap) {
    PollOptions o;
    o.maxGap = maxGap;
    return o;
}

Poll::Poll(const string &pattern, int maxGap) : Poll(pattern, WithGap(maxGap)) {}

static string DefaultName(const PatternItem &it) {
    static const char *const prefix[] = {"hr", "ir", "co", "di"};
    string n = prefix[(int)it.area] + to_string(it.index);
    if (it.spec.bit >= 0) n += "_" + to_string(it.spec.bit);
    return n;
}

Poll::Poll(const string &pattern, const PollOptions &options) : Items(ParsePattern(pattern)), Options(options) {
    map<string, bool> seenText;
    set<string> seenName;
    for (size_t i = 0; i < Items.size(); i++) {
        const PatternItem &it = Items[i];
        if (!it.placeholder) continue;
        Ranges.push_back({it.index, it.count, it.area});

        if (seenText[it.text]) continue;   // the same placeholder twice is one field
        seenText[it.text] = true;
        const string base = it.name.empty() ? DefaultName(it) : it.name;
        string name = base;
        for (int n = 2; !seenName.insert(name).second; n++) name = base + "_" + to_string(n);
        Columns.emplace_back(name, i);
    }
    Plan = PlanBlocks(Ranges, Options.maxGap);
}

vector<string> Poll::FieldNames() const {
    vector<string> names;
    for (auto &c : Columns) names.push_back(c.first);
    return names;
}

void Poll::CheckStop() const {
    if (Options.stopped && Options.stopped()) throw Interrupted();
}

// Errors where the device answered (modbus exceptions) are not retried.
void Poll::ReadWithRetry(RegisterReader &reader, const Block &b, uint16_t *buf) {
    for (int attempt = 0;; attempt++) {
        try {
            reader.Read(b.area, b.index, b.count, buf);
            return;
        } catch (const ModbusError &e) {
            if (e.exception || attempt >= Options.retries) throw;
            CheckStop();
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
            if (!e.exception) LinkBroken = true;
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

Sample Poll::Read(RegisterReader &reader) {
    Data data;
    LastErrors.clear();
    LinkBroken = false;
    for (size_t i = 0; i < Plan.size();) {
        if (i > 0) CheckStop();
        i += ReadBlock(reader, i, data);
    }

    vector<string> values(Items.size());
    vector<bool> ok(Items.size(), true);
    string out;
    for (size_t n = 0; n < Items.size(); n++) {
        const PatternItem &it = Items[n];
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
            ok[n] = false;
            out += Options.errorText;
            continue;
        }

        if (it.isText) values[n] = FormatText(v.data(), it.count, it.order, it.format);
        else if (IsBitArea(it.area)) values[n] = FormatValue(v[0] ? 1 : 0, it.spec, it.format);
        else values[n] = FormatValue(Decode(v.data(), it.order), it.spec, it.format);
        out += values[n];
    }

    Sample s;
    s.text = out;
    for (auto &c : Columns) {
        const PatternItem &it = Items[c.second];
        Field f;
        f.name = c.first;
        f.value = values[c.second];
        f.ok = ok[c.second];
        const char conv = it.format.back();
        if (it.isText || it.format == "%b") f.kind = FieldKind::Text;
        else if (conv == 'd' || conv == 'i') f.kind = FieldKind::Integer;
        else if (conv == 'u') f.kind = FieldKind::Unsigned;
        else if (strchr("fFeEgG", conv)) f.kind = FieldKind::Float;
        s.fields.push_back(f);
    }
    return s;
}
