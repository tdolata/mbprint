#ifndef _FORMAT_HPP_
#define _FORMAT_HPP_

#include <cstdint>
#include <string>

// Modbus data areas.
enum class Area { Holding = 0, Input = 1, Coil = 2, Discrete = 3 };

// True for coils and discrete inputs (one bit per address).
inline bool IsBitArea(Area a) { return a == Area::Coil || a == Area::Discrete; }

// Number of 16-bit registers used by a byte order:
// a-d -> 2 (32 bit), e-f -> 1 (16 bit), g-j -> 4 (64 bit).
// Throws std::runtime_error for an unknown order.
int RegisterCount(char order);

// Decodes raw register values (as returned by libmodbus, high byte first)
// according to the byte order in the modbus frame (A = most significant):
//   a ABCD      b BADC      c CDAB      d DCBA
//   e AB        f BA
//   g ABCDEFGH  h BADCFEHG  i GHEFCDAB  j HGFEDCBA
uint64_t Decode(const uint16_t *regs, char order);

// How a decoded value is interpreted and transformed before formatting.
struct ValueSpec {
    int bits = 16;          // 1 (coil / single bit), 16, 32 or 64
    char type = 0;          // 's' signed, 'u' unsigned, 'f' IEEE float, 0 = from the conversion
    int bit = -1;           // >= 0: use only this bit of the value
    bool scaled = false;    // apply value * scale + offset
    double scale = 1;
    double offset = 0;
};

// Formats a value with a printf-like format: exactly one conversion
// (%d %i %u %o %x %X %c %f %F %e %E %g %G %a %A) with optional flags, width
// and precision, or the special "%b" (binary).
// Throws std::runtime_error for unsupported combinations.
std::string FormatValue(uint64_t raw, const ValueSpec &spec, const std::string &format);

// Formats `count` registers as text (2 characters per register) with a
// "%s" format (flags '-', width, precision). Order 'e' = high byte first,
// 'f' = low byte first. Text ends at the first NUL; trailing spaces are
// removed and non-printable characters are shown as '?'.
std::string FormatText(const uint16_t *regs, int count, char order, const std::string &format);

// Shorthand for FormatValue with a plain 16/32/64-bit value.
std::string Format(uint64_t value, int bits, const std::string &format);

#endif
