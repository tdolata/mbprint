#ifndef _OUTPUT_HPP_
#define _OUTPUT_HPP_

#include "poll.hpp"
#include <chrono>
#include <string>
#include <vector>

enum class OutputFormat { Text, Csv, Json, Influx };

// "text", "csv", "json", "influx"; throws std::runtime_error otherwise.
OutputFormat ParseOutputFormat(const std::string &name);

// Header line printed once before the records (csv only, empty otherwise).
std::string FormatHeader(OutputFormat format, const std::vector<std::string> &fieldNames);

// One output line (without the newline) for a read made at `time`.
//   text:   the filled-in pattern
//   csv:    time,value,...           (unread values are empty)
//   json:   {"time":"...","name":value,...}   (unread values are null)
//   influx: measurement name=value,... timestamp_ns   (unread values are left out;
//           empty string if nothing was read)
// The placeholder decides whether a value is a number or a string (FieldKind),
// so a field always has the same type. A numeric field that holds no number
// (nan, inf; for influx also an integer outside 64 bits) is treated as unread.
std::string FormatRecord(OutputFormat format, const Sample &sample, std::chrono::system_clock::time_point time,
                         const std::string &measurement = "mbprint");

// Local time as ISO 8601 with milliseconds, e.g. 2026-12-19T03:10:00.123+01:00
std::string IsoTime(std::chrono::system_clock::time_point time);

#endif
