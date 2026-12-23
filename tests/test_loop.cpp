#include "check.hpp"
#include "fake_reader.hpp"
#include "loop.hpp"
#include <sstream>

using namespace std;
using Clock = chrono::steady_clock;

// FakeReader that can fail on chosen reads.
class FlakyReader : public FakeReader {
public:
    int reads = 0;
    int recovers = 0;
    vector<int> failOn;          // 1-based read numbers that fail
    bool failAsException = false;

    void Read(Area area, int index, int count, uint16_t *buf) override {
        reads++;
        for (int f : failOn)
            if (f == reads) throw ModbusError("Connection timed out", failAsException, false);
        FakeReader::Read(area, index, count, buf);
        regs[0]++;
    }
    void Recover() override { recovers++; }
};

struct FakeSleep {
    vector<Clock::time_point> calls;
    int stopAfter = -1;   // return false on this call (0-based)

    SleepUntil fn() {
        return [this](Clock::time_point t) {
            calls.push_back(t);
            return stopAfter < 0 || (int)calls.size() <= stopAfter;
        };
    }
};

TEST(loop_single_read) {
    FlakyReader r;
    r.regs = {{0, 7}};
    Poll p("v={%d:e0}");
    ostringstream out, err;
    FakeSleep s;
    CHECK_EQ(RunLoop(p, r, LoopOptions(), out, err, s.fn()), 0);
    CHECK_EQ(out.str(), string("v=7\n"));
    CHECK(s.calls.empty());
}

TEST(loop_single_read_rethrows) {
    FlakyReader r;
    Poll p("{%d:e0}");
    ostringstream out, err;
    FakeSleep s;
    CHECK_THROWS(RunLoop(p, r, LoopOptions(), out, err, s.fn()));
}

TEST(loop_counts_and_intervals) {
    FlakyReader r;
    r.regs = {{0, 1}};
    Poll p("{%d:e0}");
    LoopOptions o;
    o.intervalMs = 250;
    o.iterations = 3;
    ostringstream out, err;
    FakeSleep s;
    CHECK_EQ(RunLoop(p, r, o, out, err, s.fn()), 0);
    CHECK_EQ(out.str(), string("1\n2\n3\n"));
    CHECK_EQ(s.calls.size(), (size_t)2);
    CHECK(s.calls[1] - s.calls[0] >= chrono::milliseconds(250));
}

TEST(loop_continues_after_error_and_recovers) {
    FlakyReader r;
    r.regs = {{0, 1}};
    r.failOn = {2};
    Poll p("{%d:e0}");
    LoopOptions o;
    o.iterations = 3;
    ostringstream out, err;
    FakeSleep s;
    CHECK_EQ(RunLoop(p, r, o, out, err, s.fn()), 1);
    CHECK_EQ(out.str(), string("1\n2\n"));
    CHECK_EQ(err.str(), string("mbprint: Connection timed out\n"));
    CHECK_EQ(r.recovers, 1);
}

TEST(loop_no_recover_on_device_exception) {
    FlakyReader r;
    r.regs = {{0, 1}};
    r.failOn = {1};
    r.failAsException = true;
    Poll p("{%d:e0}");
    LoopOptions o;
    o.iterations = 2;
    ostringstream out, err;
    FakeSleep s;
    CHECK_EQ(RunLoop(p, r, o, out, err, s.fn()), 1);
    CHECK_EQ(r.recovers, 0);
    CHECK_EQ(out.str(), string("1\n"));
}

TEST(loop_unlimited_until_stopped) {
    FlakyReader r;
    r.regs = {{0, 1}};
    Poll p("{%d:e0}");
    LoopOptions o;
    o.intervalMs = 10;
    o.iterations = 0;
    ostringstream out, err;
    FakeSleep s;
    s.stopAfter = 4;
    CHECK_EQ(RunLoop(p, r, o, out, err, s.fn()), 0);
    CHECK_EQ(out.str(), string("1\n2\n3\n4\n5\n"));
}

TEST(loop_clear_screen) {
    FlakyReader r;
    r.regs = {{0, 1}};
    Poll p("{%d:e0}");
    LoopOptions o;
    o.iterations = 2;
    o.clear = true;
    ostringstream out, err;
    FakeSleep s;
    RunLoop(p, r, o, out, err, s.fn());
    CHECK_EQ(out.str(), string("\033[H\033[2J1\n\033[H\033[2J2\n"));
}

TEST(retry_after_timeout) {
    FlakyReader r;
    r.regs = {{0, 5}};
    r.failOn = {1, 2};
    PollOptions o;
    o.retries = 2;
    Poll p("{%d:e0}", o);
    CHECK_EQ(p.Render(r), string("5"));
    CHECK_EQ(r.reads, 3);
    CHECK_EQ(r.recovers, 2);
}

TEST(retry_gives_up) {
    FlakyReader r;
    r.regs = {{0, 5}};
    r.failOn = {1, 2};
    PollOptions o;
    o.retries = 1;
    Poll p("{%d:e0}", o);
    CHECK_THROWS(p.Render(r));
    CHECK_EQ(r.reads, 2);
}

TEST(no_retry_on_device_exception) {
    FlakyReader r;
    r.regs = {{0, 5}};
    r.failOn = {1};
    r.failAsException = true;
    PollOptions o;
    o.retries = 3;
    Poll p("{%d:e0}", o);
    CHECK_THROWS(p.Render(r));
    CHECK_EQ(r.reads, 1);
}

TEST(error_text_keeps_other_values) {
    FlakyReader r;
    r.regs = {{0, 5}};
    r.inputs = {{0, 7}};
    r.failOn = {1};   // the holding register request fails
    PollOptions o;
    o.useErrorText = true;
    o.errorText = "--";
    Poll p("h={%d:e0} i={%d:0@i}", o);
    CHECK_EQ(p.Render(r), string("h=-- i=7"));
    CHECK_EQ(p.Errors().size(), (size_t)1);
    CHECK_EQ(p.Render(r), string("h=6 i=7"));   // FlakyReader increments register 0 after reading it
    CHECK(p.Errors().empty());
}

TEST(error_text_for_missing_register) {
    FakeReader r;
    r.regs = {{0, 1}};
    PollOptions o;
    o.useErrorText = true;
    Poll p("{%d:e0} {%d:e5}", o);
    CHECK_EQ(p.Render(r), string("1 ERR"));
    CHECK_EQ(p.Errors().size(), (size_t)1);
}

TEST(loop_reports_error_text_errors) {
    FakeReader r;
    r.regs = {{0, 1}};
    PollOptions po;
    po.useErrorText = true;
    Poll p("{%d:e0} {%d:e5}", po);
    ostringstream out, err;
    FakeSleep s;
    CHECK_EQ(RunLoop(p, r, LoopOptions(), out, err, s.fn()), 1);
    CHECK_EQ(out.str(), string("1 ERR\n"));
    CHECK_EQ(err.str(), string("mbprint: Illegal data address\n"));
}

TEST(loop_recovers_after_a_broken_link_with_error_text) {
    FlakyReader r;
    r.regs = {{0, 1}};
    r.failOn = {2};
    PollOptions po;
    po.useErrorText = true;
    Poll p("{%d:e0}", po);
    LoopOptions o;
    o.iterations = 3;
    ostringstream out, err;
    FakeSleep s;
    CHECK_EQ(RunLoop(p, r, o, out, err, s.fn()), 1);
    CHECK_EQ(out.str(), string("1\nERR\n2\n"));
    CHECK_EQ(r.recovers, 1);

    // An answer of the device, even a refusal, shows that the link works.
    FlakyReader refused;
    refused.regs = {{0, 1}};
    refused.failOn = {2};
    refused.failAsException = true;
    Poll p2("{%d:e0}", po);
    ostringstream out2;
    RunLoop(p2, refused, o, out2, err, s.fn());
    CHECK_EQ(refused.recovers, 0);
}

TEST(loop_stops_between_retries) {
    FlakyReader r;
    r.regs = {{0, 1}};
    r.failOn = {2, 3, 4, 5, 6, 7};
    bool stop = false;
    PollOptions po;
    po.retries = 5;
    po.stopped = [&] { return stop || r.reads >= 3; };   // "Ctrl+C" during the second attempt
    Poll p("{%d:e0}", po);
    LoopOptions o;
    o.iterations = 0;
    ostringstream out, err;
    FakeSleep s;
    CHECK_EQ(RunLoop(p, r, o, out, err, s.fn()), 0);
    CHECK_EQ(r.reads, 3);
    CHECK_EQ(out.str(), string("1\n"));
    CHECK_EQ(err.str(), string(""));

    // a single read that was given up did not succeed
    FlakyReader one;
    one.failOn = {1};
    stop = true;
    Poll p1("{%d:e0}", po);
    CHECK_EQ(RunLoop(p1, one, LoopOptions(), out, err, s.fn()), 1);
    CHECK_EQ(one.reads, 1);
}

TEST(loop_stops_between_requests) {
    FlakyReader r;
    r.regs = {{0, 1}};
    r.inputs = {{0, 2}};
    PollOptions po;
    po.stopped = [&] { return r.reads >= 1; };
    Poll p("{%d:e0} {%d:0@i}", po);
    ostringstream out, err;
    FakeSleep s;
    CHECK_EQ(RunLoop(p, r, LoopOptions(), out, err, s.fn()), 1);
    CHECK_EQ(r.reads, 1);
    CHECK_EQ(out.str(), string(""));
}
