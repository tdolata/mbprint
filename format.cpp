#include "format.hpp"
#include <cstdio>
#include <cstring>
#include <regex>
#include <stdexcept>

using namespace std;

int RegisterCount(char order) {
    if (order >= 'a' && order <= 'd') return 2;
    if (order == 'e' || order == 'f') return 1;
    throw runtime_error(string("unknown byte order: ") + order);
}

uint32_t Decode(const uint16_t *regs, char order) {
    const int count = RegisterCount(order);
    // Bytes exactly as they appear in the modbus frame (independent of host endianness).
    const uint32_t f0 = regs[0] >> 8, f1 = regs[0] & 0xff;
    const uint32_t f2 = count == 2 ? regs[1] >> 8 : 0, f3 = count == 2 ? regs[1] & 0xff : 0;

    switch (order) {
        case 'a': return f0 << 24 | f1 << 16 | f2 << 8 | f3;  // ABCD
        case 'b': return f1 << 24 | f0 << 16 | f3 << 8 | f2;  // BADC
        case 'c': return f2 << 24 | f3 << 16 | f0 << 8 | f1;  // CDAB
        case 'd': return f3 << 24 | f2 << 16 | f1 << 8 | f0;  // DCBA
        case 'e': return f0 << 8 | f1;                        // AB
        default:  return f1 << 8 | f0;                        // BA
    }
}

string Format(uint32_t value, int bits, const string &format) {
    if (format == "%b") {
        string s;
        for (int i = bits - 1; i >= 0; i--) s += ((value >> i) & 1) ? '1' : '0';
        return s;
    }

    // %[flags][width][.precision][length]conversion -- exactly one conversion, nothing else.
    static const regex spec("^%([-+ #0]*[0-9]*(?:\\.[0-9]*)?)(?:hh|h|ll|l|L|q|j|z|t)?([diouxXcfFeEgGaA])$");
    smatch m;
    if (!regex_match(format, m, spec))
        throw runtime_error("unsupported display format: '" + format + "'");

    const string flags = m.str(1);
    const char conv = m.str(2).front();
    char sbuf[256];

    if (strchr("fFeEgGaA", conv)) {
        if (bits != 32)
            throw runtime_error("float format '" + format + "' requires 32-bit byte order (a-d)");
        float fl;
        uint32_t v32 = value;
        memcpy(&fl, &v32, sizeof(fl));
        snprintf(sbuf, sizeof(sbuf), ("%" + flags + conv).c_str(), (double)fl);
    } else if (conv == 'd' || conv == 'i') {
        long long sv = bits == 16 ? (long long)(int16_t)value : (long long)(int32_t)value;
        snprintf(sbuf, sizeof(sbuf), ("%" + flags + "ll" + conv).c_str(), sv);
    } else if (conv == 'c') {
        snprintf(sbuf, sizeof(sbuf), ("%" + flags + conv).c_str(), (int)(value & 0xff));
    } else {
        snprintf(sbuf, sizeof(sbuf), ("%" + flags + "ll" + conv).c_str(), (unsigned long long)value);
    }

    return string(sbuf);
}

void ValidateFormat(const string &format, int bits) {
    Format(0, bits, format);
}
