#ifndef _FORMAT_HPP_
#define _FORMAT_HPP_

#include <cstdint>
#include <string>

// Number of 16-bit registers used by a byte order: a-d -> 2, e-f -> 1.
// Throws std::runtime_error for an unknown order.
int RegisterCount(char order);

// Decodes raw register values (as returned by libmodbus, high byte first)
// into a value according to the byte order in the modbus frame:
//   a ABCD, b BADC, c CDAB, d DCBA (32 bit), e AB, f BA (16 bit).
uint32_t Decode(const uint16_t *regs, char order);

// Formats a value of `bits` (16 or 32) bits with a printf-like format.
// Accepts exactly one conversion (%d %i %u %o %x %X %c %f %F %e %E %g %G
// %a %A) with optional flags, width and precision, or the special "%b".
// Throws std::runtime_error for unsupported formats.
std::string Format(uint32_t value, int bits, const std::string &format);

// Throws std::runtime_error if `format` cannot be used for `bits`.
void ValidateFormat(const std::string &format, int bits);

#endif
