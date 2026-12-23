#include "check.hpp"
#include "fake_reader.hpp"
#include "loop.hpp"
#include "output.hpp"
#include "poll.hpp"
#include <cstdlib>
#include <ctime>
#include <sstream>

using namespace std;

static chrono::system_clock::time_point At(long long ms) {
    return chrono::system_clock::time_point(chrono::milliseconds(ms));
}

static void Utc() {
    setenv("TZ", "UTC", 1);
    tzset();
}

TEST(iso_time) {
    Utc();
    CHECK_EQ(IsoTime(At(1766113800123LL)), string("2025-12-19T03:10:00.123+00:00"));
    setenv("TZ", "CET-1", 1);
    tzset();
    CHECK_EQ(IsoTime(At(1766113800123LL)), string("2025-12-19T04:10:00.123+01:00"));
    Utc();
}

TEST(field_names) {
    Poll p("{t=%.1f:a0} {%d:e5} {%d:e5} {%d:e5.3} {%d:3@i} {%d:4@c} {%d:5@d} {t=%d:e9} {%x:e5}");
    CHECK(p.FieldNames() ==
          (vector<string>{"t", "hr5", "hr5_3", "ir3", "co4", "di5", "t_2", "hr5_2"}));
}

TEST(output_formats) {
    Utc();
    FakeReader r;
    r.regs = {{0, 0xFFFF}, {1, 0x3FC0}, {2, 0}, {3, 0x6162}};
    Poll p("v={volt=%d:e0} f={%.2f:a1} s={name=%s:e3} h={%04x:e0}");
    const Sample s = p.Read(r);
    const auto t = At(1766113800123LL);

    CHECK_EQ(FormatRecord(OutputFormat::Text, s, t), string("v=-1 f=1.50 s=ab h=ffff"));
    CHECK_EQ(FormatHeader(OutputFormat::Csv, p.FieldNames()), string("time,volt,hr1,name,hr0"));
    CHECK_EQ(FormatRecord(OutputFormat::Csv, s, t), string("2025-12-19T03:10:00.123+00:00,-1,1.50,ab,ffff"));
    CHECK_EQ(FormatRecord(OutputFormat::Json, s, t),
             string("{\"time\":\"2025-12-19T03:10:00.123+00:00\",\"volt\":-1,\"hr1\":1.50,\"name\":\"ab\",\"hr0\":\"ffff\"}"));
    CHECK_EQ(FormatRecord(OutputFormat::Influx, s, t, "my meter"),
             string("my\\ meter volt=-1i,hr1=1.50,name=\"ab\",hr0=\"ffff\" 1766113800123000000"));
    CHECK_EQ(FormatHeader(OutputFormat::Json, p.FieldNames()), string(""));
}

TEST(output_escaping) {
    Utc();
    Sample s;
    Field f;
    f.name = "a,b";
    f.value = "x\"y,z";
    s.fields.push_back(f);
    const auto t = At(0);
    CHECK_EQ(FormatRecord(OutputFormat::Csv, s, t), string("1970-01-01T00:00:00.000+00:00,\"x\"\"y,z\""));
    CHECK_EQ(FormatRecord(OutputFormat::Json, s, t),
             string("{\"time\":\"1970-01-01T00:00:00.000+00:00\",\"a,b\":\"x\\\"y,z\"}"));
    CHECK_EQ(FormatRecord(OutputFormat::Influx, s, t), string("mbprint a\\,b=\"x\\\"y,z\" 0"));
    CHECK_EQ(FormatHeader(OutputFormat::Csv, {"a,b"}), string("time,\"a,b\""));
}

TEST(output_padded_numbers) {
    Utc();
    Sample s;
    Field f;
    f.name = "n";
    f.value = "   42";
    f.kind = FieldKind::Integer;
    s.fields.push_back(f);
    CHECK_EQ(FormatRecord(OutputFormat::Json, s, At(0)), string("{\"time\":\"1970-01-01T00:00:00.000+00:00\",\"n\":42}"));
    CHECK_EQ(FormatRecord(OutputFormat::Influx, s, At(0)), string("mbprint n=42i 0"));
}

TEST(output_type_comes_from_the_placeholder) {
    Utc();
    FakeReader r;
    r.regs = {{0, 0x01e5}, {1, 42}, {2, 0x3132}, {3, 0x7FC0}, {4, 0}};
    Poll p("{x=%x:e0} {pad=%05d:e1} {plus=%+d:e1} {s=%s:e2} {o=%o:e1} {f=%.0f:e1} {nan=%f:a3}");
    const Sample s = p.Read(r);
    // 1e5 and 12 are not numbers here, 00042 and +42 are; a field never changes its type
    CHECK_EQ(FormatRecord(OutputFormat::Json, s, At(0)),
             string("{\"time\":\"1970-01-01T00:00:00.000+00:00\",\"x\":\"1e5\",\"pad\":42,\"plus\":42,\"s\":\"12\","
                    "\"o\":\"52\",\"f\":42,\"nan\":null}"));
    CHECK_EQ(FormatRecord(OutputFormat::Influx, s, At(0)),
             string("mbprint x=\"1e5\",pad=42i,plus=42i,s=\"12\",o=\"52\",f=42 0"));
}

TEST(output_influx_integers_have_64_bits) {
    Utc();
    FakeReader r;
    r.regs = {{0, 0x8000}, {1, 0}, {2, 0}, {3, 0}, {4, 0x7FFF}, {5, 0xFFFF}, {6, 0xFFFF}, {7, 0xFFFF}};
    Poll p("{big=%u:g0} {max=%u:g4} {neg=%d:g0}");
    const Sample s = p.Read(r);
    CHECK_EQ(FormatRecord(OutputFormat::Influx, s, At(0)),
             string("mbprint max=9223372036854775807i,neg=-9223372036854775808i 0"));
    CHECK_EQ(FormatRecord(OutputFormat::Json, s, At(0)),
             string("{\"time\":\"1970-01-01T00:00:00.000+00:00\",\"big\":9223372036854775808,"
                    "\"max\":9223372036854775807,\"neg\":-9223372036854775808}"));
}

TEST(field_names_are_unique) {
    CHECK(Poll("{a=%d:e1} {a=%d:e2} {a_2=%d:e3} {a=%d:e4}").FieldNames() == (vector<string>{"a", "a_2", "a_2_2", "a_3"}));
    CHECK(Poll("{%d:e5} {%x:e5} {%d:e5.2}").FieldNames() == (vector<string>{"hr5", "hr5_2", "hr5_2_2"}));
}

TEST(output_unread_values) {
    Utc();
    FakeReader r;
    r.regs = {{0, 1}};
    PollOptions o;
    o.useErrorText = true;
    Poll p("{%d:e0} {%d:e5}", o);
    const Sample s = p.Read(r);
    CHECK_EQ(FormatRecord(OutputFormat::Csv, s, At(0)), string("1970-01-01T00:00:00.000+00:00,1,"));
    CHECK_EQ(FormatRecord(OutputFormat::Json, s, At(0)),
             string("{\"time\":\"1970-01-01T00:00:00.000+00:00\",\"hr0\":1,\"hr5\":null}"));
    CHECK_EQ(FormatRecord(OutputFormat::Influx, s, At(0)), string("mbprint hr0=1i 0"));

    Poll none("{%d:e7}", o);
    CHECK_EQ(FormatRecord(OutputFormat::Influx, none.Read(r), At(0)), string(""));
}

TEST(parse_output_format) {
    CHECK(ParseOutputFormat("csv") == OutputFormat::Csv);
    CHECK(ParseOutputFormat("influx") == OutputFormat::Influx);
    CHECK_THROWS(ParseOutputFormat("xml"));
}

TEST(loop_csv_prints_header_once) {
    FakeReader r;
    r.regs = {{0, 1}};
    Poll p("{%d:e0}");
    LoopOptions o;
    o.iterations = 2;
    o.format = OutputFormat::Csv;
    o.clear = true;   // ignored for csv
    ostringstream out, err;
    RunLoop(p, r, o, out, err, [](chrono::steady_clock::time_point) { return true; });
    const string s = out.str();
    CHECK_EQ(s.substr(0, 9), string("time,hr0\n"));
    CHECK_EQ(s.find("time", 1), string::npos);
    CHECK_EQ(s.find("\033"), string::npos);
    int lines = 0;
    for (char c : s) lines += c == '\n';
    CHECK_EQ(lines, 3);
}
