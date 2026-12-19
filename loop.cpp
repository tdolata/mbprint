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

    if (opt.iterations == 1) {
        out << poll.Render(reader) << endl;
        return report();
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
            const string text = poll.Render(reader);
            if (opt.clear) out << "\033[H\033[2J";
            out << text << endl;
            if (report()) result = 1;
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
