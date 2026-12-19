#include "check.hpp"
#include "fake_reader.hpp"
#include "pattern.hpp"
#include "poll.hpp"

using namespace std;

TEST(parse_literals_and_placeholders) {
    auto items = ParsePattern("T={%.1f:a10} C, S={%d:e3}!");
    CHECK_EQ(items.size(), (size_t)5);
    CHECK(!items[0].placeholder);
    CHECK_EQ(items[0].text, string("T="));
    CHECK(items[1].placeholder);
    CHECK_EQ(items[1].format, string("%.1f"));
    CHECK_EQ(items[1].order, 'a');
    CHECK_EQ(items[1].index, 10);
    CHECK_EQ(items[1].count, 2);
    CHECK_EQ(items[2].text, string(" C, S="));
    CHECK_EQ(items[3].index, 3);
    CHECK_EQ(items[3].count, 1);
    CHECK_EQ(items[4].text, string("!"));
}

TEST(parse_without_placeholders) {
    auto items = ParsePattern("just text");
    CHECK_EQ(items.size(), (size_t)1);
    CHECK_EQ(items[0].text, string("just text"));
    CHECK(ParsePattern("").empty());
}

TEST(parse_braces_do_not_leak_into_format) {
    auto items = ParsePattern("{x} {%d:e2} {}");
    CHECK_EQ(items.size(), (size_t)3);
    CHECK_EQ(items[0].text, string("{x} "));
    CHECK_EQ(items[1].format, string("%d"));
    CHECK_THROWS(ParsePattern("{%x} {%d:e2}"));   // broken placeholder is reported
}

TEST(parse_validates) {
    CHECK_THROWS(ParsePattern("{%p:e0}"));
    CHECK_THROWS(ParsePattern("{%f:ef0}"));         // IEEE float on 16 bits
    CHECK_THROWS(ParsePattern("{%d:e5*x}"));        // invalid scaling
    CHECK_THROWS(ParsePattern("{%d:a65535}"));      // needs register 65536
    CHECK_THROWS(ParsePattern("{%d:e99999999999}"));
    ParsePattern("{%d:e65535}");
    ParsePattern("{%d:a65534}");
}

TEST(render_values) {
    FakeReader r;
    r.regs = {{0, 0x1234}, {1, 0x5678}, {2, 0xFFFF}, {4, 0x3FC0}, {5, 0x0000}};
    Poll p("a={%08x:a0} e={%d:e2} f={%.1f:a4} end");
    CHECK_EQ(p.Render(r), string("a=12345678 e=-1 f=1.5 end"));
}

TEST(render_repeated_placeholder) {
    FakeReader r;
    r.regs = {{0, 0x1234}};
    Poll p("{%04x:e0} {%04x:e0}");
    CHECK_EQ(p.Render(r), string("1234 1234"));
}

TEST(render_propagates_read_errors) {
    FakeReader r;
    Poll p("{%d:e0}");
    CHECK_THROWS(p.Render(r));
}
