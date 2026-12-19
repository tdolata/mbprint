#include "connect.hpp"
#include <cerrno>
#include <iostream>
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

void Connection::Read(Area area, int index, int count, uint16_t *buf) {
    static const char *const names[] = {"modbus_read_registers", "modbus_read_input_registers", "modbus_read_bits",
                                        "modbus_read_input_bits"};
    static const char *const areaNames[] = {"", " input", " coils", " discrete"};
    const int max = IsBitArea(area) ? MODBUS_MAX_READ_BITS : MODBUS_MAX_READ_REGISTERS;
    if (index < 0 || count < 1 || count > max || index + count > 0x10000)
        throw ModbusError("address range out of bounds: " + to_string(index) + "+" + to_string(count));

    if (verbose) cerr << "read" << areaNames[(int)area] << " index:" << index << " count:" << count << endl;

    int res;
    uint8_t bits[MODBUS_MAX_READ_BITS];
    switch (area) {
        case Area::Holding: res = modbus_read_registers(mb, index, count, buf); break;
        case Area::Input: res = modbus_read_input_registers(mb, index, count, buf); break;
        case Area::Coil: res = modbus_read_bits(mb, index, count, bits); break;
        default: res = modbus_read_input_bits(mb, index, count, bits); break;
    }
    if (res == count) {
        if (IsBitArea(area))
            for (int i = 0; i < count; i++) buf[i] = bits[i];
        return;
    }

    const int err = errno;
    const string where = string(names[(int)area]) + " index:" + to_string(index) + " count:" + to_string(count) + ": ";
    if (res != -1) throw ModbusError(where + "short read");

    const bool exception = err > MODBUS_ENOBASE && err <= EMBXGTAR;
    throw ModbusError(where + modbus_strerror(err), exception, err == EMBXILADD);
}

void Connection::Recover() {
    modbus_close(mb);
    if (modbus_connect(mb) == -1 && verbose)
        cerr << "reconnect failed: " << modbus_strerror(errno) << endl;
    else if (verbose)
        cerr << "reconnected" << endl;
}

Connection::Connection(const Config &cfg) : verbose(cfg.verbose) {
    if (cfg.rtu) {
        mb = modbus_new_rtu(cfg.interface.c_str(), cfg.baud, cfg.parity, cfg.dataBits, cfg.stopBits);
        if (mb == nullptr) Fail("Unable to create the libmodbus RTU context");
    } else {
        mb = modbus_new_tcp(cfg.interface.c_str(), cfg.port);
        if (mb == nullptr) Fail("Unable to create the libmodbus TCP context");
    }

    // The standard allows serial addresses up to 247; 248-255 are reserved but used by some devices.
    if (cfg.rtu && cfg.modbusid > 247) {
#if LIBMODBUS_VERSION_CHECK(3, 1, 8)
        if (modbus_enable_quirks(mb, MODBUS_QUIRK_MAX_SLAVE) == -1) Fail("modbus_enable_quirks");
#else
        modbus_free(mb);
        mb = nullptr;
        throw runtime_error("serial slave address " + to_string(cfg.modbusid) +
                            " (above 247) needs libmodbus 3.1.8 or newer");
#endif
    }

    if (cfg.modbusid != -1 && modbus_set_slave(mb, cfg.modbusid) == -1)
        Fail("modbus_set_slave " + to_string(cfg.modbusid));

    if (cfg.timeoutMs > 0 &&
        modbus_set_response_timeout(mb, cfg.timeoutMs / 1000, (cfg.timeoutMs % 1000) * 1000) == -1)
        Fail("modbus_set_response_timeout");

    if (modbus_connect(mb) == -1)
        Fail("Connection " + cfg.interface + " failed");
}
