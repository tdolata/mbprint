#include "check.hpp"
#include <cstdio>
#include <cstring>
#include "format.hpp"

using namespace std;

TEST(register_count) {
    CHECK_EQ(RegisterCount('a'), 2);
    CHECK_EQ(RegisterCount('d'), 2);
    CHECK_EQ(RegisterCount('e'), 1);
    CHECK_EQ(RegisterCount('f'), 1);
    CHECK_THROWS(RegisterCount('k'));
}

TEST(decode_byte_orders) {
    // frame bytes 12 34 56 78
    const uint16_t r[2] = {0x1234, 0x5678};
    CHECK_EQ(Decode(r, 'a'), 0x12345678u);   // ABCD
    CHECK_EQ(Decode(r, 'b'), 0x34127856u);   // BADC
    CHECK_EQ(Decode(r, 'c'), 0x56781234u);   // CDAB
    CHECK_EQ(Decode(r, 'd'), 0x78563412u);   // DCBA
    CHECK_EQ(Decode(r, 'e'), 0x1234u);       // AB
    CHECK_EQ(Decode(r, 'f'), 0x3412u);       // BA
}

TEST(decode_16bit_reads_one_register) {
    const uint16_t r[1] = {0xABCD};
    CHECK_EQ(Decode(r, 'e'), 0xABCDu);
}

TEST(format_signed) {
    CHECK_EQ(Format(0xFFFF, 16, "%d"), string("-1"));
    CHECK_EQ(Format(0x7FFF, 16, "%d"), string("32767"));
    CHECK_EQ(Format(0xFFFFFFFE, 32, "%i"), string("-2"));
    CHECK_EQ(Format(0x80000000, 32, "%d"), string("-2147483648"));
    CHECK_EQ(Format(5, 16, "%+05d"), string("+0005"));
}

TEST(format_unsigned) {
    CHECK_EQ(Format(0xFFFF, 16, "%u"), string("65535"));
    CHECK_EQ(Format(0xFFFFFFFE, 32, "%u"), string("4294967294"));
    CHECK_EQ(Format(0x1234, 16, "%08x"), string("00001234"));
    CHECK_EQ(Format(0xABCD, 16, "%X"), string("ABCD"));
    CHECK_EQ(Format(0xABCD, 16, "%#x"), string("0xabcd"));
    CHECK_EQ(Format(8, 16, "%o"), string("10"));
}

TEST(format_length_modifiers_are_ignored) {
    CHECK_EQ(Format(0xFFFF, 16, "%hd"), string("-1"));
    CHECK_EQ(Format(0xFFFFFFFF, 32, "%lu"), string("4294967295"));
}

TEST(format_float) {
    CHECK_EQ(Format(0x3FC00000, 32, "%f"), string("1.500000"));   // 1.5
    CHECK_EQ(Format(0x3FC00000, 32, "%.2f"), string("1.50"));
    CHECK_EQ(Format(0xC0490FDB, 32, "%.3f"), string("-3.142"));   // -pi
    CHECK_EQ(Format(0x3FC00000, 32, "%e"), string("1.500000e+00"));
    CHECK_EQ(Format(0x3FC00000, 32, "%g"), string("1.5"));
}

TEST(format_float_on_16_bits_is_the_integer) {
    CHECK_EQ(Format(0xFFFF, 16, "%.1f"), string("-1.0"));
    ValueSpec s;
    s.type = 'f';
    CHECK_THROWS(FormatValue(0x3FC0, s, "%f"));
}

TEST(format_binary) {
    CHECK_EQ(Format(0x1234, 16, "%b"), string("0001001000110100"));
    CHECK_EQ(Format(0x80000001, 32, "%b"), string("10000000000000000000000000000001"));
}

TEST(format_char) {
    CHECK_EQ(Format(0x41, 16, "%c"), string("A"));
}

TEST(format_rejects_unsafe_or_invalid) {
    CHECK_THROWS(Format(0, 16, "%s"));
    CHECK_THROWS(Format(0, 16, "%n"));
    CHECK_THROWS(Format(0, 16, "%p"));
    CHECK_THROWS(Format(0, 16, "%d%d"));
    CHECK_THROWS(Format(0, 16, "%d V"));
    CHECK_THROWS(Format(0, 16, "%"));
    CHECK_THROWS(Format(0, 16, "x"));
    CHECK_THROWS(Format(0, 16, "%*d"));
}

TEST(format_integers_that_do_not_fit) {
    ValueSpec f;
    f.bits = 32;
    f.type = 'f';
    const float huge = 1e30f;
    uint32_t raw;
    memcpy(&raw, &huge, sizeof(raw));
    char expected[64];
    snprintf(expected, sizeof(expected), "%.0f", (double)huge);
    CHECK_EQ(FormatValue(raw, f, "%d"), string(expected));
    CHECK_EQ(FormatValue(raw, f, "%u"), string(expected));
    CHECK_EQ(FormatValue(raw, f, "%.3d").substr(0, 4), string("1000"));
    CHECK_THROWS(FormatValue(raw, f, "%x"));

    ValueSpec u;
    u.bits = 64;
    u.scaled = true;
    CHECK_EQ(FormatValue(0xFFFFFFFFFFFFFFFFULL, u, "%u"), string("18446744073709551615"));   // * 1: still exact
    u.scale = 2;
    CHECK_EQ(FormatValue(0x4000000000000000ULL, u, "%u"), string("9223372036854775808"));
    CHECK_EQ(FormatValue(0x4000000000000000ULL, u, "%d"), string("9223372036854775808"));
    CHECK_EQ(FormatValue(0x4000000000000000ULL, u, "%x"), string("8000000000000000"));
    CHECK_EQ(FormatValue(0x8000000000000000ULL, u, "%u"), string("18446744073709551616"));
    u.scale = -1;
    CHECK_EQ(FormatValue(5, u, "%d"), string("-5"));
}
