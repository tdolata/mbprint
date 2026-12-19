#ifndef _READER_HPP_
#define _READER_HPP_

#include "format.hpp"
#include <cstdint>
#include <stdexcept>
#include <string>

// Error while reading from the device.
class ModbusError : public std::runtime_error {
public:
    // exception:       the device answered with a modbus exception
    // illegalAddress:  that exception was "illegal data address"
    ModbusError(const std::string &what, bool exception = false, bool illegalAddress = false)
        : std::runtime_error(what), exception(exception), illegalAddress(illegalAddress) {}

    bool exception;
    bool illegalAddress;
};

// Source of modbus data (a real connection or a test double).
class RegisterReader {
public:
    virtual ~RegisterReader() = default;

    // Reads `count` registers (raw values, high byte first) or bits (0/1)
    // of `area` starting at `index` into `buf`. Throws ModbusError on failure.
    virtual void Read(Area area, int index, int count, uint16_t *buf) = 0;

    // Called after a read failed without a valid answer (timeout, broken
    // connection...), before the next attempt.
    virtual void Recover() {}
};

#endif
