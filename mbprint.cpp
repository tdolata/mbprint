#include "config.hpp"
#include "connect.hpp"
#include "loop.hpp"
#include "poll.hpp"
#include <cerrno>
#include <csignal>
#include <ctime>
#include <exception>
#include <iostream>
#include <unistd.h>

using namespace std;

static volatile sig_atomic_t stopRequested = 0;

// The first signal ends the program after the request that is waiting for its
// answer; the second one at once.
static void OnSignal(int) {
    if (stopRequested) _exit(130);
    stopRequested = 1;
}

// Sleeps until `until`; returns false as soon as Ctrl+C / SIGTERM arrives.
static bool SleepUntilOrSignal(chrono::steady_clock::time_point until) {
    // steady_clock is CLOCK_MONOTONIC on Linux
    const auto ns = chrono::duration_cast<chrono::nanoseconds>(until.time_since_epoch()).count();
    timespec ts;
    ts.tv_sec = ns / 1000000000;
    ts.tv_nsec = ns % 1000000000;
    while (!stopRequested) {
        int rc = clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, nullptr);
        if (rc == 0) return !stopRequested;
        if (rc != EINTR) return false;
    }
    return false;
}

int main(int argc, char **argv) {
    try {
        Config config(argc, argv);
        PollOptions po;
        po.maxGap = config.maxGap;
        po.retries = config.retries;
        po.useErrorText = config.useErrorText;
        po.errorText = config.errorText;
        po.stopped = [] { return stopRequested != 0; };
        Poll poll(config.Pattern, po);   // validate the pattern before connecting
        Connection connection(config);

        struct sigaction sa = {};
        sa.sa_handler = OnSignal;   // no SA_RESTART: interrupt the sleep
        sigaction(SIGINT, &sa, nullptr);
        sigaction(SIGTERM, &sa, nullptr);

        LoopOptions opt;
        opt.intervalMs = config.intervalMs;
        opt.iterations = config.iterations;
        opt.clear = config.clear;
        opt.format = ParseOutputFormat(config.output);
        opt.measurement = config.measurement;
        return RunLoop(poll, connection, opt, cout, cerr, SleepUntilOrSignal);
    } catch (const exception &e) {
        cerr << "mbprint: " << e.what() << endl;
        return 1;
    }
}
