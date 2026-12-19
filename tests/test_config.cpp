#include "check.hpp"
#include "config.hpp"
#include <getopt.h>
#include <initializer_list>
#include <vector>

using namespace std;

static Config Parse(initializer_list<const char *> args) {
    static vector<string> storage;
    storage.assign(args.begin(), args.end());
    vector<char *> argv;
    for (auto &s : storage) argv.push_back(&s[0]);
    argv.push_back(nullptr);
    optind = 0;   // full getopt reset (glibc)
    return Config((int)storage.size(), argv.data());
}

TEST(config_tcp_defaults) {
    Config c = Parse({"mbprint", "-i127.0.0.1", "{%d:e0}"});
    CHECK(!c.rtu);
    CHECK_EQ(c.port, 502);
    CHECK_EQ(c.modbusid, -1);
    CHECK_EQ(c.Pattern, string("{%d:e0}"));
}

TEST(config_rtu_from_path) {
    Config c = Parse({"mbprint", "-d", "7", "-i", "/dev/ttyS0", "-b", "115200", "x"});
    CHECK(c.rtu);
    CHECK_EQ(c.baud, 115200);
    CHECK_EQ(c.modbusid, 7);
}

TEST(config_tcp_with_unit_id) {
    Config c = Parse({"mbprint", "-i10.0.0.1", "-p1502", "-d3", "x"});
    CHECK(!c.rtu);
    CHECK_EQ(c.port, 1502);
    CHECK_EQ(c.modbusid, 3);
}

TEST(config_continuous) {
    Config c = Parse({"mbprint", "-i10.0.0.1", "-t500", "x"});
    CHECK_EQ(c.intervalMs, 500);
    CHECK_EQ(c.iterations, 0L);
    Config d = Parse({"mbprint", "-i10.0.0.1", "-t500", "-n3", "-c", "x"});
    CHECK_EQ(d.iterations, 3L);
    CHECK(d.clear);
    Config e = Parse({"mbprint", "-i10.0.0.1", "x"});
    CHECK_EQ(e.iterations, 1L);
}

TEST(config_serial_and_retries) {
    Config c = Parse({"mbprint", "-i/dev/ttyUSB0", "-d1", "-s8e2", "-T250", "-r3", "-e", "n/a", "x"});
    CHECK(c.rtu);
    CHECK_EQ(c.dataBits, 8);
    CHECK_EQ(c.parity, 'E');
    CHECK_EQ(c.stopBits, 2);
    CHECK_EQ(c.timeoutMs, 250);
    CHECK_EQ(c.retries, 3);
    CHECK(c.useErrorText);
    CHECK_EQ(c.errorText, string("n/a"));
}
