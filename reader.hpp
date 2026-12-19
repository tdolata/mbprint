#ifndef _READER_HPP_
#define _READER_HPP_

#include <cstdint>
#include <stdexcept>
#include <string>

// Error while reading registers.
class ModbusError : public std::runtime_error {
public:
    // exception:       the device answered with a modbus exception
    // illegalAddress:  that exception was "illegal data address"
    ModbusError(const std::string &what, bool exception = false, bool illegalAddress = false)
        : std::runtime_error(what), exception(exception), illegalAddress(illegalAddress) {}

    bool exception;
    bool illegalAddress;
};

// Source of holding registers (a real modbus connection or a test double).
class RegisterReader {
public:
    virtual ~RegisterReader() = default;

    // Reads `count` registers starting at `index` into `buf` (raw values,
    // high byte first). Throws ModbusError on failure.
    virtual void Read(int index, int count, uint16_t *buf) = 0;

    // Called after a read failed without a valid answer (timeout, broken
    // connection...), before the next attempt.
    virtual void Recover() {}
};

#endif
