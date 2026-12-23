#ifndef _LOOP_HPP_
#define _LOOP_HPP_

#include "output.hpp"
#include "poll.hpp"
#include "reader.hpp"
#include <chrono>
#include <functional>
#include <iostream>

struct LoopOptions {
    int intervalMs = 0;      // time between the starts of two reads
    long iterations = 1;     // number of reads, 0 = until stopped
    bool clear = false;      // clear the terminal before each output (text only)
    OutputFormat format = OutputFormat::Text;
    std::string measurement = "mbprint";   // influx measurement name
};

// Waits until the given time; returns false if the program should stop.
using SleepUntil = std::function<bool(std::chrono::steady_clock::time_point)>;

// Reads and prints the pattern according to `opt`. In a multi-read run an
// error is reported on `err`, the reader is asked to recover, and the loop
// goes on. A single read rethrows the error. Returns 0 if every read
// succeeded, 1 otherwise. A read that Poll gives up (PollOptions::stopped)
// ends the loop.
int RunLoop(Poll &poll, RegisterReader &reader, const LoopOptions &opt, std::ostream &out, std::ostream &err,
            const SleepUntil &sleepUntil);

#endif
