#include "loop.hpp"
#include <exception>

using namespace std;
using Clock = chrono::steady_clock;

int RunLoop(Poll &poll, RegisterReader &reader, const LoopOptions &opt, ostream &out, ostream &err,
            const SleepUntil &sleepUntil) {
    auto report = [&poll, &err]() {
        for (const string &e : poll.Errors()) err << "mbprint: " << e << endl;
        return poll.Errors().empty() ? 0 : 1;
    };
    auto print = [&](bool clear) {
        const auto time = chrono::system_clock::now();
        const Sample s = poll.Read(reader);
        const string line = FormatRecord(opt.format, s, time, opt.measurement);
        if (clear && opt.format == OutputFormat::Text) out << "\033[H\033[2J";
        if (!line.empty() || opt.format == OutputFormat::Text) out << line << endl;
        return report();
    };

    const string header = FormatHeader(opt.format, poll.FieldNames());
    if (!header.empty()) out << header << endl;

    if (opt.iterations == 1) {
        try {
            return print(false);
        } catch (const Interrupted &) {
            return 1;
        }
    }

    const auto interval = chrono::milliseconds(opt.intervalMs);
    auto next = Clock::now();
    int result = 0;

    for (long i = 0; opt.iterations == 0 || i < opt.iterations; i++) {
        if (i > 0) {
            next += interval;
            const auto now = Clock::now();
            if (next < now) next = now;   // a read took longer than the interval: do not try to catch up
            if (!sleepUntil(next)) break;
        }
        try {
            if (print(opt.clear)) result = 1;
            // With an error text the error is not thrown, but the link may be broken all the same.
            if (poll.LinkFailed()) reader.Recover();
        } catch (const Interrupted &) {
            break;
        } catch (const ModbusError &e) {
            err << "mbprint: " << e.what() << endl;
            result = 1;
            if (!e.exception) reader.Recover();   // no valid answer: the link may be broken
        } catch (const exception &e) {
            err << "mbprint: " << e.what() << endl;
            result = 1;
        }
    }
    return result;
}
