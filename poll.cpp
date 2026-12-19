#include "poll.hpp"
#include "format.hpp"
#include <map>

using namespace std;

string Poll::Render(RegisterReader &reader) const {
    string out;
    map<string, string> cache;   // the same placeholder is read only once

    for (const PatternItem &it : Items) {
        if (!it.placeholder) {
            out += it.text;
            continue;
        }
        auto c = cache.find(it.text);
        if (c == cache.end()) {
            uint16_t regs[2] = {0, 0};
            reader.Read(it.index, it.count, regs);
            c = cache.emplace(it.text, Format(Decode(regs, it.order), it.count * 16, it.format)).first;
        }
        out += c->second;
    }
    return out;
}
