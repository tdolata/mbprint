#ifndef _FAKE_READER_HPP_
#define _FAKE_READER_HPP_

#include "reader.hpp"
#include <map>
#include <utility>
#include <vector>

// In-memory modbus data; unmapped addresses answer "illegal data address".
class FakeReader : public RegisterReader {
public:
    std::map<int, uint16_t> regs;        // holding registers
    std::map<int, uint16_t> inputs;      // input registers
    std::map<int, uint16_t> coils;
    std::map<int, uint16_t> discretes;
    std::vector<std::pair<int, int>> requests;   // (index, count) of every Read()
    std::vector<Area> areas;                     // area of every Read()

    std::map<int, uint16_t> &Of(Area a) {
        switch (a) {
            case Area::Input: return inputs;
            case Area::Coil: return coils;
            case Area::Discrete: return discretes;
            default: return regs;
        }
    }

    void Read(Area area, int index, int count, uint16_t *buf) override {
        requests.emplace_back(index, count);
        areas.push_back(area);
        auto &m = Of(area);
        for (int i = 0; i < count; i++) {
            auto it = m.find(index + i);
            if (it == m.end()) throw ModbusError("Illegal data address", true, true);
            buf[i] = it->second;
        }
    }
};

#endif
