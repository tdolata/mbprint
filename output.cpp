#include "output.hpp"
#include <cstdio>
#include <ctime>
#include <regex>
#include <stdexcept>

using namespace std;

OutputFormat ParseOutputFormat(const string &name) {
    if (name == "text") return OutputFormat::Text;
    if (name == "csv") return OutputFormat::Csv;
    if (name == "json") return OutputFormat::Json;
    if (name == "influx") return OutputFormat::Influx;
    throw runtime_error("unknown output format '" + name + "' (expected text, csv, json or influx)");
}

string IsoTime(chrono::system_clock::time_point time) {
    const time_t t = chrono::system_clock::to_time_t(time);
    const long ms = (long)(chrono::duration_cast<chrono::milliseconds>(time.time_since_epoch()).count() % 1000);
    tm lt;
    localtime_r(&t, &lt);
    char date[32], zone[8];
    strftime(date, sizeof(date), "%Y-%m-%dT%H:%M:%S", &lt);
    strftime(zone, sizeof(zone), "%z", &lt);   // +0100
    const string z = zone;
    char buf[64];
    snprintf(buf, sizeof(buf), "%s.%03ld%s:%s", date, ms < 0 ? ms + 1000 : ms, z.substr(0, 3).c_str(),
             z.substr(3).c_str());
    return buf;
}

static string Trim(const string &s) {
    const size_t b = s.find_first_not_of(' ');
    if (b == string::npos) return "";
    return s.substr(b, s.find_last_not_of(' ') - b + 1);
}

static bool IsJsonNumber(const string &s) {
    static const regex re("^-?(0|[1-9][0-9]*)(\\.[0-9]+)?([eE][-+]?[0-9]+)?$");
    return regex_match(s, re);
}

static bool IsInteger(const string &s) {
    static const regex re("^-?(0|[1-9][0-9]*)$");
    return regex_match(s, re);
}

static string CsvField(const string &s) {
    if (s.find_first_of(",\"\n\r") == string::npos) return s;
    string q = "\"";
    for (char c : s) {
        if (c == '"') q += '"';
        q += c;
    }
    return q + "\"";
}

static string JsonString(const string &s) {
    string q = "\"";
    for (char c : s) {
        switch (c) {
            case '"': q += "\\\""; break;
            case '\\': q += "\\\\"; break;
            case '\n': q += "\\n"; break;
            case '\t': q += "\\t"; break;
            default:
                if ((unsigned char)c < 0x20) {
                    char u[8];
                    snprintf(u, sizeof(u), "\\u%04x", c);
                    q += u;
                } else {
                    q += c;
                }
        }
    }
    return q + "\"";
}

// Influx line protocol escaping of measurement names (comma, space) and field keys (also '=').
static string InfluxName(const string &s, bool key) {
    string r;
    for (char c : s) {
        if (c == ',' || c == ' ' || (key && c == '=') || c == '\\') r += '\\';
        r += c;
    }
    return r;
}

static string InfluxValue(const Field &f) {
    const string v = Trim(f.value);
    if (f.integer && IsInteger(v)) return v + "i";
    if (IsJsonNumber(v)) return v;
    string q = "\"";
    for (char c : f.value) {
        if (c == '"' || c == '\\') q += '\\';
        q += c;
    }
    return q + "\"";
}

string FormatHeader(OutputFormat format, const vector<string> &fieldNames) {
    if (format != OutputFormat::Csv) return "";
    string h = "time";
    for (auto &n : fieldNames) h += "," + CsvField(n);
    return h;
}

string FormatRecord(OutputFormat format, const Sample &sample, chrono::system_clock::time_point time,
                    const string &measurement) {
    string r;
    switch (format) {
        case OutputFormat::Text:
            return sample.text;

        case OutputFormat::Csv:
            r = IsoTime(time);
            for (auto &f : sample.fields) r += "," + (f.ok ? CsvField(f.value) : "");
            return r;

        case OutputFormat::Json:
            r = "{\"time\":" + JsonString(IsoTime(time));
            for (auto &f : sample.fields) {
                const string v = Trim(f.value);
                r += "," + JsonString(f.name) + ":" + (!f.ok ? "null" : IsJsonNumber(v) ? v : JsonString(f.value));
            }
            return r + "}";

        case OutputFormat::Influx: {
            string fields;
            for (auto &f : sample.fields) {
                if (!f.ok) continue;
                fields += (fields.empty() ? "" : ",") + InfluxName(f.name, true) + "=" + InfluxValue(f);
            }
            if (fields.empty()) return "";
            const auto ns = chrono::duration_cast<chrono::nanoseconds>(time.time_since_epoch()).count();
            return InfluxName(measurement, false) + " " + fields + " " + to_string(ns);
        }
    }
    return r;
}
