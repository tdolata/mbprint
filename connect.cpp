#include "connect.hpp"
#include <cerrno>
#include <iostream>
#include <netdb.h>
#include <stdexcept>
#include <sys/socket.h>
#include <termios.h>
#include <utility>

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

// The speed the serial line really has, 0 if unknown. libmodbus 3.1 replaces
// a baud rate it does not know by 9600 without telling.
static int LineSpeed(modbus_t *mb) {
    static const pair<speed_t, int> known[] = {
        {B50, 50},         {B75, 75},         {B110, 110},       {B134, 134},       {B150, 150},
        {B200, 200},       {B300, 300},       {B600, 600},       {B1200, 1200},     {B1800, 1800},
        {B2400, 2400},     {B4800, 4800},     {B9600, 9600},     {B19200, 19200},   {B38400, 38400},
        {B57600, 57600},   {B115200, 115200}, {B230400, 230400},
#ifdef B460800
        {B460800, 460800},
#endif
#ifdef B500000
        {B500000, 500000},
#endif
#ifdef B576000
        {B576000, 576000},
#endif
#ifdef B921600
        {B921600, 921600},
#endif
#ifdef B1000000
        {B1000000, 1000000},
#endif
#ifdef B1152000
        {B1152000, 1152000},
#endif
#ifdef B1500000
        {B1500000, 1500000},
#endif
#ifdef B2000000
        {B2000000, 2000000},
#endif
#ifdef B2500000
        {B2500000, 2500000},
#endif
#ifdef B3000000
        {B3000000, 3000000},
#endif
#ifdef B3500000
        {B3500000, 3500000},
#endif
#ifdef B4000000
        {B4000000, 4000000},
#endif
    };
    termios t;
    if (tcgetattr(modbus_get_socket(mb), &t) != 0) return 0;
    const speed_t speed = cfgetospeed(&t);
    for (const auto &k : known)
        if (k.first == speed) return k.second;
    return 0;   // a custom rate, which newer versions of libmodbus can set
}

Connection::Connection(const Config &cfg) : verbose(cfg.verbose) {
    if (cfg.rtu) {
        mb = modbus_new_rtu(cfg.interface.c_str(), cfg.baud, cfg.parity, cfg.dataBits, cfg.stopBits);
        if (mb == nullptr) Fail("Unable to create the libmodbus RTU context");
    } else {
        // Tell an unknown name from a device that does not answer.
        const string port = to_string(cfg.port);
        addrinfo hints = {};
        hints.ai_socktype = SOCK_STREAM;
        addrinfo *found = nullptr;
        const int rc = getaddrinfo(cfg.interface.c_str(), port.c_str(), &hints, &found);
        if (rc != 0) throw runtime_error("Unknown host " + cfg.interface + ": " + gai_strerror(rc));
        freeaddrinfo(found);

        // Unlike modbus_new_tcp() this one also takes host names and IPv6 addresses.
        mb = modbus_new_tcp_pi(cfg.interface.c_str(), port.c_str());
        if (mb == nullptr) Fail("Unable to create the libmodbus TCP context");
    }

    // The standard allows addresses up to 247; 248-255 are reserved but used by some devices.
    // Without this libmodbus accepts only 255 of them, and only for TCP.
    if (cfg.modbusid > 247) {
#if LIBMODBUS_VERSION_CHECK(3, 1, 8)
        if (modbus_enable_quirks(mb, MODBUS_QUIRK_MAX_SLAVE) == -1) Fail("modbus_enable_quirks");
#else
        if (cfg.rtu || cfg.modbusid != 255) {
            modbus_free(mb);
            mb = nullptr;
            throw runtime_error("slave address " + to_string(cfg.modbusid) + " (above 247) needs libmodbus 3.1.8 or newer");
        }
#endif
    }

    if (cfg.modbusid != -1 && modbus_set_slave(mb, cfg.modbusid) == -1)
        Fail("modbus_set_slave " + to_string(cfg.modbusid));

    if (cfg.timeoutMs > 0 &&
        modbus_set_response_timeout(mb, cfg.timeoutMs / 1000, (cfg.timeoutMs % 1000) * 1000) == -1)
        Fail("modbus_set_response_timeout");

    if (modbus_connect(mb) == -1)
        Fail("Connection " + cfg.interface + " failed");

    const int speed = cfg.rtu ? LineSpeed(mb) : 0;
    if (speed != 0 && speed != cfg.baud) {
        modbus_close(mb);
        modbus_free(mb);
        mb = nullptr;
        throw runtime_error("baud rate " + to_string(cfg.baud) + " is not supported (the serial line would run at " +
                            to_string(speed) + " baud)");
    }
}
