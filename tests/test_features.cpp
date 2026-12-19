// 64-bit values, types, scaling, single bits, text and other data areas.
#include "check.hpp"
#include "fake_reader.hpp"
#include "format.hpp"
#include "pattern.hpp"
#include "poll.hpp"

using namespace std;

TEST(decode_64bit_orders) {
    // frame bytes 01 23 45 67 89 AB CD EF
    const uint16_t r[4] = {0x0123, 0x4567, 0x89AB, 0xCDEF};
    CHECK_EQ(Decode(r, 'g'), 0x0123456789ABCDEFull);   // ABCDEFGH
    CHECK_EQ(Decode(r, 'h'), 0x23016745AB89EFCDull);   // BADCFEHG
    CHECK_EQ(Decode(r, 'i'), 0xCDEF89AB45670123ull);   // GHEFCDAB
    CHECK_EQ(Decode(r, 'j'), 0xEFCDAB8967452301ull);   // HGFEDCBA
    CHECK_EQ(RegisterCount('g'), 4);
    CHECK_EQ(RegisterCount('j'), 4);
}

TEST(format_64bit) {
    CHECK_EQ(Format(0xFFFFFFFFFFFFFFFEull, 64, "%d"), string("-2"));
    CHECK_EQ(Format(0xFFFFFFFFFFFFFFFEull, 64, "%u"), string("18446744073709551614"));
    CHECK_EQ(Format(0x0123456789ABCDEFull, 64, "%016llx"), string("0123456789abcdef"));
    CHECK_EQ(Format(0x400921FB54442D18ull, 64, "%.6f"), string("3.141593"));   // double pi
}

TEST(format_types) {
    ValueSpec s;
    s.bits = 16;
    s.type = 'u';
    CHECK_EQ(FormatValue(0xFFFF, s, "%.0f"), string("65535"));
    CHECK_EQ(FormatValue(0xFFFF, s, "%d"), string("65535"));
    s.type = 's';
    CHECK_EQ(FormatValue(0xFFFF, s, "%x"), string("ffff"));
    s.bits = 32;
    s.type = 'f';
    CHECK_EQ(FormatValue(0x3FC00000, s, "%d"), string("2"));   // 1.5 rounded
}

TEST(format_scaling) {
    ValueSpec s;
    s.scaled = true;
    s.scale = 0.1;
    s.offset = 1000;
    CHECK_EQ(FormatValue(250, s, "%.1f"), string("1025.0"));
    CHECK_EQ(FormatValue(0xFFF6, s, "%.1f"), string("999.0"));   // -10 * 0.1 + 1000
    CHECK_EQ(FormatValue(255, s, "%d"), string("1026"));         // 1025.5 rounded
    CHECK_THROWS(FormatValue(1, s, "%b"));
}

TEST(format_bit) {
    ValueSpec s;
    s.bit = 3;
    CHECK_EQ(FormatValue(0x0008, s, "%d"), string("1"));
    CHECK_EQ(FormatValue(0xFFF7, s, "%d"), string("0"));
    CHECK_EQ(FormatValue(0x0008, s, "%b"), string("1"));
    s.bit = 16;
    CHECK_THROWS(FormatValue(0, s, "%d"));
}

TEST(format_text) {
    const uint16_t t[4] = {0x4142, 0x4344, 0x2020, 0x0000};   // "ABCD  "
    CHECK_EQ(FormatText(t, 4, 'e', "%s"), string("ABCD"));
    CHECK_EQ(FormatText(t, 4, 'f', "%s"), string("BADC"));
    CHECK_EQ(FormatText(t, 2, 'e', "%-6s"), string("ABCD  "));
    CHECK_EQ(FormatText(t, 2, 'e', "%.3s"), string("ABC"));
    const uint16_t odd[2] = {0x4100, 0x4242};                 // "A" then NUL
    CHECK_EQ(FormatText(odd, 2, 'e', "%s"), string("A"));
    const uint16_t bin[1] = {0x0141};
    CHECK_EQ(FormatText(bin, 1, 'f', "%s"), string("A?"));
    CHECK_THROWS(FormatText(t, 1, 'e', "%-4s|"));
    CHECK_THROWS(FormatText(t, 1, 'a', "%s"));
}

TEST(parse_extended_syntax) {
    auto p = ParsePattern("{temp=%.1f:e20*0.1+1000}")[0];
    CHECK_EQ(p.name, string("temp"));
    CHECK_EQ(p.index, 20);
    CHECK(p.spec.scaled);
    CHECK_EQ(p.spec.scale, 0.1);
    CHECK_EQ(p.spec.offset, 1000.0);

    p = ParsePattern("{%d:e5/10-2.5}")[0];
    CHECK_EQ(p.spec.scale, 0.1);
    CHECK_EQ(p.spec.offset, -2.5);

    p = ParsePattern("{%d:e5*1e3}")[0];
    CHECK_EQ(p.spec.scale, 1000.0);

    p = ParsePattern("{%f:gf8}")[0];
    CHECK_EQ(p.count, 4);
    CHECK_EQ(p.spec.bits, 64);
    CHECK_EQ(p.spec.type, 'f');

    p = ParsePattern("{%d:e7.15}")[0];
    CHECK_EQ(p.spec.bit, 15);

    p = ParsePattern("{%-10s:e100#8}")[0];
    CHECK(p.isText);
    CHECK_EQ(p.count, 8);

    p = ParsePattern("{%d:12}")[0];       // order defaults to e
    CHECK_EQ(p.order, 'e');

    p = ParsePattern("{%d:a3@i}")[0];
    CHECK(p.area == Area::Input);
    p = ParsePattern("{%d:3@c}")[0];
    CHECK(p.area == Area::Coil);
    CHECK_EQ(p.spec.bits, 1);
    p = ParsePattern("{%d:3@d}")[0];
    CHECK(p.area == Area::Discrete);
}

TEST(parse_extended_errors) {
    CHECK_THROWS(ParsePattern("{%d:e5/0}"));
    CHECK_THROWS(ParsePattern("{%d:e5.16}"));       // bit out of range for 16 bits
    ParsePattern("{%d:a5.31}");
    CHECK_THROWS(ParsePattern("{%d:e5#4}"));        // count only for text
    CHECK_THROWS(ParsePattern("{%s:e5*2}"));        // no scaling for text
    CHECK_THROWS(ParsePattern("{%s:a5#2}"));        // text needs e/f
    CHECK_THROWS(ParsePattern("{%s:e5#126}"));
    CHECK_THROWS(ParsePattern("{%d:e5@c}"));        // coils take no order
    CHECK_THROWS(ParsePattern("{%s:5@c}"));
    CHECK_THROWS(ParsePattern("{%d:g65533}"));      // needs 4 registers
    CHECK_THROWS(ParsePattern("{%d:e5@x}"));        // unknown area -> invalid placeholder
}

TEST(render_all_features) {
    FakeReader r;
    r.regs = {{0, 0x0123}, {1, 0x4567}, {2, 0x89AB}, {3, 0xCDEF}, {4, 250}, {5, 0x0008},
              {6, 0x6D62}, {7, 0x7072}, {8, 0x696E}, {9, 0x7400}};
    r.inputs = {{0, 42}};
    r.coils = {{10, 1}, {11, 0}};
    r.discretes = {{3, 1}};
    Poll p("{%llx:g0} {%.1f:e4*0.1+1000} {%d:e5.3} {%s:e6#4} {%d:0@i} {%d:10@c}{%d:11@c} {%d:3@d}");
    CHECK_EQ(p.Render(r), string("123456789abcdef 1025.0 1 mbprint 42 10 1"));
    CHECK_EQ(p.Requests().size(), (size_t)4);   // one request per area
    CHECK(r.areas == (vector<Area>{Area::Holding, Area::Input, Area::Coil, Area::Discrete}));
}

TEST(plan_keeps_areas_apart) {
    CHECK_EQ(PlanBlocks({{0, 1, Area::Holding}, {1, 1, Area::Input}, {2, 1, Area::Holding}}, 125).size(), (size_t)2);
    CHECK_EQ(PlanBlocks({{0, 1, Area::Coil}, {1999, 1, Area::Coil}}, 2000).size(), (size_t)1);
    CHECK_EQ(PlanBlocks({{0, 1, Area::Coil}, {2000, 1, Area::Coil}}, 2000).size(), (size_t)2);
}
