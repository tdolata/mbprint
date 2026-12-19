#ifndef _POLL_HPP_
#define _POLL_HPP_

#include "config.hpp"
#include "connect.hpp"
#include <regex>
#include <string>

class Poll {
private:
    static const std::regex R;

    const std::string Pattern;
public:
    explicit Poll(const Config &cfg) : Pattern(cfg.Pattern) {}

    void Loop(Connection &conn);
};

#endif
