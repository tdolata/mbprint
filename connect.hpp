#ifndef _CONNECT_HPP_
#define _CONNECT_HPP_

#include <cstdint>
#include <modbus.h>
#include <string>
#include "config.hpp"

class Connection {
private:
    modbus_t *mb = nullptr;

    [[noreturn]] void Fail(const std::string &what);

public:
    explicit Connection(const Config &cfg);

    Connection(const Connection &) = delete;
    Connection &operator=(const Connection &) = delete;

    virtual ~Connection();

    // Reads `count` holding registers; returns them as raw register values.
    void Read(int index, int count, uint16_t *buf);

    std::string Read(int index, const std::string &format, char order);

    // Formats a value of `bits` (16 or 32) bits with a printf-like format.
    static std::string Format(uint32_t value, int bits, const std::string &format);
};

#endif
