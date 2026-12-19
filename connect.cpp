#include "connect.hpp"
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <regex>
#include <stdexcept>

using namespace std;

Connection::~Connection() {
    if (!mb) return;
    modbus_close(mb);
    modbus_free(mb);
}

void Connection::Fail(const string &what) {
    string msg = what + ": " + modbus_strerror(errno);
    if (mb) {
        modbus_free(mb);
        mb = nullptr;
    }
    throw runtime_error(msg);
}

void Connection::Read(int index, int count, uint16_t *buf) {
    if (index < 0 || index + count > 0x10000)
        throw runtime_error("register index out of range: " + to_string(index));
    int res = modbus_read_registers(mb, index, count, buf);
    if (res != count)
        throw runtime_error("modbus_read_registers index:" + to_string(index) + ": " +
                            (res == -1 ? modbus_strerror(errno) : "short read"));
}

string Connection::Read(int index, const string &format, char order) {
    uint16_t regs[2] = {0, 0};
    const int count = (order >= 'a' && order <= 'd') ? 2 : 1;

    if (order < 'a' || order > 'f')
        throw runtime_error(string("unknown byte order: ") + order);

    Read(index, count, regs);

    // Bytes exactly as they appear in the modbus frame (independent of host endianness).
    const uint32_t f0 = regs[0] >> 8, f1 = regs[0] & 0xff, f2 = regs[1] >> 8, f3 = regs[1] & 0xff;

    uint32_t value;
    switch (order) {
        case 'a': value = f0 << 24 | f1 << 16 | f2 << 8 | f3; break;  // ABCD
        case 'b': value = f1 << 24 | f0 << 16 | f3 << 8 | f2; break;  // BADC
        case 'c': value = f2 << 24 | f3 << 16 | f0 << 8 | f1; break;  // CDAB
        case 'd': value = f3 << 24 | f2 << 16 | f1 << 8 | f0; break;  // DCBA
        case 'e': value = f0 << 8 | f1; break;                        // AB
        default:  value = f1 << 8 | f0; break;                        // BA
    }

    return Format(value, count * 16, format);
}

string Connection::Format(uint32_t value, int bits, const string &format) {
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
        memcpy(&fl, &value, sizeof(fl));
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

Connection::Connection(const Config &cfg) {
    if (cfg.rtu) {
        mb = modbus_new_rtu(cfg.interface.c_str(), cfg.baud, 'N', 8, 1);
        if (mb == nullptr) Fail("Unable to create the libmodbus RTU context");
    } else {
        mb = modbus_new_tcp(cfg.interface.c_str(), cfg.port);
        if (mb == nullptr) Fail("Unable to create the libmodbus TCP context");
    }

    if (cfg.modbusid != -1 && modbus_set_slave(mb, cfg.modbusid) == -1)
        Fail("modbus_set_slave " + to_string(cfg.modbusid));

    if (modbus_connect(mb) == -1)
        Fail("Connection " + cfg.interface + " failed");
}
