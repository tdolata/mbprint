#ifndef _FAKE_READER_HPP_
#define _FAKE_READER_HPP_

#include "reader.hpp"
#include <map>
#include <utility>
#include <vector>

// In-memory register map; unmapped registers answer "illegal data address".
class FakeReader : public RegisterReader {
public:
    std::map<int, uint16_t> regs;
    std::vector<std::pair<int, int>> requests;   // (index, count) of every Read()

    void Read(int index, int count, uint16_t *buf) override {
        requests.emplace_back(index, count);
        for (int i = 0; i < count; i++) {
            auto it = regs.find(index + i);
            if (it == regs.end()) throw ModbusError("Illegal data address", true, true);
            buf[i] = it->second;
        }
    }
};

#endif
