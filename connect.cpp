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

void Connection::Read(int index, int count, uint16_t *buf) {
    if (index < 0 || count < 1 || count > MODBUS_MAX_READ_REGISTERS || index + count > 0x10000)
        throw ModbusError("register range out of bounds: " + to_string(index) + "+" + to_string(count));

    if (verbose) cerr << "read index:" << index << " count:" << count << endl;
    int res = modbus_read_registers(mb, index, count, buf);
    if (res == count) return;

    const int err = errno;
    const string where = "modbus_read_registers index:" + to_string(index) + " count:" + to_string(count) + ": ";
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
