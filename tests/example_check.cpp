// Checks a documented command line without connecting to a device:
// the options are parsed like mbprint does it and the pattern is validated.
// Usage: example_check [mbprint options] pattern
#include "config.hpp"
#include "poll.hpp"
#include <exception>
#include <iostream>

int main(int argc, char **argv) {
    try {
        Config config(argc, argv);   // exits with a message on invalid options
        Poll poll(config.Pattern, config.maxGap);
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << std::endl;
        return 1;
    }
}
