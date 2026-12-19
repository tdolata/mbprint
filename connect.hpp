#ifndef _CONNECT_HPP_
#define _CONNECT_HPP_

#include <modbus.h>
#include <string>
#include "config.hpp"
#include "reader.hpp"

class Connection : public RegisterReader {
private:
    modbus_t *mb = nullptr;
    bool verbose = false;

    [[noreturn]] void Fail(const std::string &what);

public:
    explicit Connection(const Config &cfg);

    Connection(const Connection &) = delete;
    Connection &operator=(const Connection &) = delete;

    ~Connection() override;

    void Read(Area area, int index, int count, uint16_t *buf) override;

    // Closes and reopens the connection.
    void Recover() override;
};

#endif
