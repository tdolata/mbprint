#include "pattern.hpp"
#include <cstdlib>
#include <regex>
#include <stdexcept>

using namespace std;

#define NUM "(?:[0-9]+(?:\\.[0-9]*)?|\\.[0-9]+)(?:[eE][-+]?[0-9]+)?"

static double Number(const string &s) { return strtod(s.c_str(), nullptr); }

static int SmallInt(const string &s, const string &what, const string &where) {
    if (s.size() > 5) throw runtime_error(what + " out of range in " + where);
    return stoi(s);
}

static PatternItem ParsePlaceholder(const smatch &m) {
    PatternItem p;
    p.placeholder = true;
    p.text = m.str(0);
    p.name = m.str(1);
    p.format = m.str(2);
    const string where = p.text;

    const string order = m.str(3), type = m.str(4), bit = m.str(6), count = m.str(7), scale = m.str(8),
                 area = m.str(9);
    p.index = SmallInt(m.str(5), "index", where);

    switch (area.empty() ? 'h' : area.front()) {
        case 'h': p.area = Area::Holding; break;
        case 'i': p.area = Area::Input; break;
        case 'c': p.area = Area::Coil; break;
        default:  p.area = Area::Discrete; break;
    }
    p.isText = p.format.back() == 's';

    if (IsBitArea(p.area)) {
        if (!order.empty() || !type.empty() || !bit.empty() || !count.empty() || p.isText)
            throw runtime_error("coils and discrete inputs take only an address (e.g. {%d:5@c}) in " + where);
        p.count = 1;
        p.spec.bits = 1;
    } else if (p.isText) {
        p.order = order.empty() ? 'e' : order.front();
        if (!type.empty() || !bit.empty() || !scale.empty())
            throw runtime_error("text cannot have a type, bit or scaling in " + where);
        p.count = count.empty() ? 1 : SmallInt(count, "register count", where);
        if (p.count < 1 || p.count > 125) throw runtime_error("text length must be 1..125 registers in " + where);
    } else {
        p.order = order.empty() ? 'e' : order.front();
        if (!count.empty()) throw runtime_error("#count is only used with %s in " + where);
        p.count = RegisterCount(p.order);
        p.spec.bits = p.count * 16;
        p.spec.type = type.empty() ? 0 : type.front();
        if (!bit.empty()) p.spec.bit = SmallInt(bit, "bit", where);
    }

    if (!scale.empty()) {
        static const regex sre("^(?:([*/])(" NUM "))?(?:([-+])(" NUM "))?$");
        smatch s;
        regex_match(scale, s, sre);
        p.spec.scaled = true;
        if (s[1].matched) {
            const double k = Number(s.str(2));
            if (s.str(1) == "/") {
                if (k == 0) throw runtime_error("division by zero in " + where);
                p.spec.scale = 1 / k;
            } else {
                p.spec.scale = k;
            }
        }
        if (s[3].matched) p.spec.offset = (s.str(3) == "-" ? -1 : 1) * Number(s.str(4));
    }

    if (p.index + p.count > 0x10000) throw runtime_error("address out of range in " + where);

    // Validate the format now, not on the first read.
    try {
        if (p.isText) {
            uint16_t zero[125] = {};
            FormatText(zero, p.count, p.order, p.format);
        } else {
            FormatValue(0, p.spec, p.format);
        }
    } catch (const exception &e) {
        throw runtime_error(string(e.what()) + " in " + where);
    }
    return p;
}

vector<PatternItem> ParsePattern(const string &pattern) {
    static const regex R(
        "\\{(?:([A-Za-z_][A-Za-z0-9_]*)=)?(%[^:{}]+):"   // name, format
        "([a-j]?)([suf]?)([0-9]+)"                      // order, type, index
        "(?:\\.([0-9]+))?(?:#([0-9]+))?"                // bit, count
        "((?:[*/]" NUM ")?(?:[-+]" NUM ")?)"            // scale, offset
        "(?:@([hicd]))?\\}");                           // area
    // Anything that looks like a placeholder but did not match is a mistake.
    static const regex Suspicious("\\{(?:[A-Za-z_][A-Za-z0-9_]*=)?%[^{}]*\\}");

    vector<PatternItem> items;
    auto literal = [&items](string::const_iterator b, string::const_iterator e) {
        if (b == e) return;
        PatternItem it;
        it.text.assign(b, e);
        smatch bad;
        if (regex_search(it.text, bad, Suspicious)) throw runtime_error("invalid placeholder " + bad.str(0));
        items.push_back(it);
    };

    auto last = pattern.cbegin();
    for (sregex_iterator it(pattern.cbegin(), pattern.cend(), R), end; it != end; ++it) {
        literal(last, (*it)[0].first);
        items.push_back(ParsePlaceholder(*it));
        last = (*it)[0].second;
    }
    literal(last, pattern.cend());

    return items;
}
