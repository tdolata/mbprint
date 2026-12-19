#include "pattern.hpp"
#include "format.hpp"
#include <regex>
#include <stdexcept>

using namespace std;

vector<PatternItem> ParsePattern(const string &pattern) {
    // {format:orderINDEX}, e.g. {%08x:a16}
    static const regex R("\\{(%[^:{}]+):([a-f])(\\d+)\\}");

    vector<PatternItem> items;
    auto literal = [&items](string::const_iterator b, string::const_iterator e) {
        if (b == e) return;
        PatternItem it;
        it.text.assign(b, e);
        items.push_back(it);
    };

    auto last = pattern.cbegin();
    for (sregex_iterator it(pattern.cbegin(), pattern.cend(), R), end; it != end; ++it) {
        const smatch &m = *it;
        literal(last, m[0].first);

        PatternItem p;
        p.placeholder = true;
        p.text = m.str(0);
        p.format = m.str(1);
        p.order = m.str(2).front();
        p.count = RegisterCount(p.order);

        const string idx = m.str(3);
        if (idx.size() > 5 || stoi(idx) + p.count > 0x10000)
            throw runtime_error("register index out of range in " + p.text);
        p.index = stoi(idx);

        try {
            ValidateFormat(p.format, p.count * 16);
        } catch (const exception &e) {
            throw runtime_error(string(e.what()) + " in " + p.text);
        }

        items.push_back(p);
        last = m[0].second;
    }
    literal(last, pattern.cend());

    return items;
}
