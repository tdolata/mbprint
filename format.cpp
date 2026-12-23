#include "format.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <regex>
#include <stdexcept>

using namespace std;

int RegisterCount(char order) {
    if (order >= 'a' && order <= 'd') return 2;
    if (order == 'e' || order == 'f') return 1;
    if (order >= 'g' && order <= 'j') return 4;
    throw runtime_error(string("unknown byte order: ") + order);
}

uint64_t Decode(const uint16_t *regs, char order) {
    const int n = RegisterCount(order);
    // b, d, f, h, j: bytes swapped inside each register; c, d, i, j: registers in reverse order
    const bool byteSwap = strchr("bdfhj", order) != nullptr;
    const bool wordSwap = strchr("cdij", order) != nullptr;

    uint64_t v = 0;
    for (int k = 0; k < n; k++) {
        uint16_t r = regs[wordSwap ? n - 1 - k : k];
        if (byteSwap) r = (uint16_t)(r << 8 | r >> 8);
        v = v << 16 | r;
    }
    return v;
}

static string Binary(uint64_t v, int bits) {
    string s;
    for (int i = bits - 1; i >= 0; i--) s += ((v >> i) & 1) ? '1' : '0';
    return s;
}

static long long SignExtend(uint64_t v, int bits) {
    switch (bits) {
        case 16: return (int16_t)v;
        case 32: return (int32_t)v;
        case 64: return (long long)(int64_t)v;
        default: return (long long)v;
    }
}

static double IeeeValue(uint64_t v, int bits) {
    if (bits == 32) {
        float f;
        uint32_t u = (uint32_t)v;
        memcpy(&f, &u, sizeof(f));
        return f;
    }
    double d;
    memcpy(&d, &v, sizeof(d));
    return d;
}

string FormatValue(uint64_t raw, const ValueSpec &spec, const string &format) {
    int bits = spec.bits;
    uint64_t v = bits >= 64 ? raw : raw & ((1ULL << bits) - 1);
    if (spec.bit >= 0) {
        if (spec.bit >= bits)
            throw runtime_error("bit " + to_string(spec.bit) + " out of range for a " + to_string(bits) + "-bit value");
        v = (v >> spec.bit) & 1;
        bits = 1;
    }

    if (format == "%b") {
        if (spec.scaled) throw runtime_error("scaling cannot be used with %b");
        return Binary(v, bits);
    }

    // %[flags][width][.precision][length]conversion -- exactly one conversion, nothing else.
    static const regex re("^%([-+ #0]*[0-9]*(?:\\.[0-9]*)?)(?:hh|h|ll|l|L|q|j|z|t)?([diouxXcfFeEgGaA])$");
    smatch m;
    if (!regex_match(format, m, re))
        throw runtime_error("unsupported display format: '" + format + "'");

    const string flags = m.str(1);
    const char conv = m.str(2).front();
    const bool floatConv = strchr("fFeEgGaA", conv) != nullptr;

    char type = spec.type;
    if (bits == 1) type = 'u';
    if (!type) {
        if (conv == 'd' || conv == 'i') type = 's';
        else if (floatConv) type = bits >= 32 ? 'f' : 's';
        else type = 'u';
    }
    if (type == 'f' && bits < 32)
        throw runtime_error("float type requires a 32 or 64-bit byte order (a-d, g-j)");

    // The value as a number
    double number;
    if (type == 'f') number = IeeeValue(v, bits);
    else if (type == 's') number = (double)SignExtend(v, bits);
    else number = (double)v;
    if (spec.scaled) number = number * spec.scale + spec.offset;

    char sbuf[512];
    if (floatConv) {
        snprintf(sbuf, sizeof(sbuf), ("%" + flags + conv).c_str(), number);
        return sbuf;
    }

    // Integer conversions: exact for unscaled integers, rounded otherwise.
    const bool exact = (!spec.scaled || (spec.scale == 1 && spec.offset == 0)) && type != 'f';
    if (!exact && !isfinite(number)) return isnan(number) ? "nan" : (number < 0 ? "-inf" : "inf");

    // llround() of a number that does not fit has no defined result.
    const double rounded = exact ? 0 : round(number);
    const bool fitsSigned = rounded >= -9223372036854775808.0 && rounded < 9223372036854775808.0;
    const bool fitsUnsigned = fitsSigned || (rounded >= 0 && rounded < 18446744073709551616.0);
    if (!exact && !(conv == 'd' || conv == 'i' ? fitsSigned : fitsUnsigned)) {
        if (conv != 'd' && conv != 'i' && conv != 'u')
            throw runtime_error("the value does not fit in 64 bits, which %" + string(1, conv) + " needs");
        // Decimal digits can be printed all the same; the precision and # mean something else for %f.
        string f = flags.substr(0, flags.find('.'));
        f.erase(remove(f.begin(), f.end(), '#'), f.end());
        snprintf(sbuf, sizeof(sbuf), ("%" + f + ".0f").c_str(), rounded);
        return sbuf;
    }

    if (conv == 'c') {
        int c = exact ? (int)(v & 0xff) : (int)(llround(number) & 0xff);
        snprintf(sbuf, sizeof(sbuf), ("%" + flags + conv).c_str(), c);
    } else if (conv == 'd' || conv == 'i') {
        long long s = exact ? (type == 's' ? SignExtend(v, bits) : (long long)v) : llround(number);
        snprintf(sbuf, sizeof(sbuf), ("%" + flags + "ll" + conv).c_str(), s);
    } else {
        unsigned long long u = exact ? (type == 's' ? (unsigned long long)SignExtend(v, bits) : v)
                                     : fitsSigned ? (unsigned long long)llround(number) : (unsigned long long)rounded;
        if (exact && type == 's' && bits < 64) u &= (1ULL << bits) - 1;   // keep %x of a negative value short
        snprintf(sbuf, sizeof(sbuf), ("%" + flags + "ll" + conv).c_str(), u);
    }
    return sbuf;
}

string FormatText(const uint16_t *regs, int count, char order, const string &format) {
    static const regex re("^%(-?[0-9]*(?:\\.[0-9]*)?)s$");
    smatch m;
    if (!regex_match(format, m, re))
        throw runtime_error("unsupported text format: '" + format + "' (use %s with optional -, width, precision)");
    if (order != 'e' && order != 'f')
        throw runtime_error("text requires byte order e (AB) or f (BA)");

    string text;
    for (int i = 0; i < count; i++) {
        const char hi = (char)(regs[i] >> 8), lo = (char)(regs[i] & 0xff);
        const char c1 = order == 'e' ? hi : lo, c2 = order == 'e' ? lo : hi;
        if (c1 == '\0') break;
        text += c1;
        if (c2 == '\0') break;
        text += c2;
    }
    while (!text.empty() && text.back() == ' ') text.pop_back();
    for (char &c : text)
        if ((unsigned char)c < 0x20 || (unsigned char)c > 0x7e) c = '?';

    char sbuf[1024];
    snprintf(sbuf, sizeof(sbuf), ("%" + m.str(1) + "s").c_str(), text.c_str());
    return sbuf;
}

string Format(uint64_t value, int bits, const string &format) {
    ValueSpec spec;
    spec.bits = bits;
    return FormatValue(value, spec, format);
}
