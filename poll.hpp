#ifndef _POLL_HPP_
#define _POLL_HPP_

#include "batch.hpp"
#include "pattern.hpp"
#include "reader.hpp"
#include <cstdint>
#include <exception>
#include <functional>
#include <map>
#include <string>
#include <vector>

struct PollOptions {
    int maxGap = MaxRegistersPerRequest;   // unused addresses allowed inside one request
    int retries = 0;                       // extra attempts after an error without a device answer
    bool useErrorText = false;             // on a failed read show errorText instead of failing
    std::string errorText = "ERR";
    std::function<bool()> stopped;         // true: give up (Ctrl+C); checked between attempts and requests
};

// Thrown by Poll::Read() when PollOptions::stopped says so.
class Interrupted : public std::exception {
public:
    const char *what() const noexcept override { return "interrupted"; }
};

// What a value is, as its placeholder says: the rendered text alone cannot
// tell (a hexadecimal 1e5 looks like a number).
enum class FieldKind {
    Text,       // %s %c %x %X %o %b %a %A
    Integer,    // %d %i
    Unsigned,   // %u
    Float,      // %f %F %e %E %g %G
};

// One named value of a read (one per distinct placeholder).
struct Field {
    std::string name;
    std::string value;      // formatted as the placeholder says
    bool ok = true;         // false: could not be read (only with useErrorText)
    FieldKind kind = FieldKind::Text;
};

// Result of one read: the filled-in pattern and the values.
struct Sample {
    std::string text;
    std::vector<Field> fields;
};

class Poll {
private:
    using Data = std::map<int, uint16_t>[4];   // per area: address -> value (missing = not read)

    const std::vector<PatternItem> Items;
    std::vector<Block> Ranges;   // addresses used by the placeholders
    std::vector<Block> Plan;     // requests sent to the device
    PollOptions Options;
    std::vector<std::pair<std::string, size_t>> Columns;   // field name -> index in Items
    std::vector<std::string> LastErrors;
    bool LinkBroken = false;

    void CheckStop() const;

    void ReadWithRetry(RegisterReader &reader, const Block &b, uint16_t *buf);

    // Returns how many entries of Plan now cover the block that was read.
    size_t ReadBlock(RegisterReader &reader, size_t planIndex, Data &data);

public:
    // maxGap: how many unused addresses may be read to join two placeholders
    // into one request (0 = only adjacent addresses).
    explicit Poll(const std::string &pattern, int maxGap = MaxRegistersPerRequest);
    Poll(const std::string &pattern, const PollOptions &options);

    const std::vector<Block> &Requests() const { return Plan; }
    const std::vector<PatternItem> &Placeholders() const { return Items; }

    // Names of the fields, in the order they appear in the pattern.
    std::vector<std::string> FieldNames() const;

    // Reads everything used by the pattern.
    Sample Read(RegisterReader &reader);

    // Reads everything used by the pattern and returns the filled-in text.
    // With useErrorText, failed values are shown as errorText and the errors
    // are available from Errors(); otherwise the first error is thrown.
    std::string Render(RegisterReader &reader) { return Read(reader).text; }

    // Errors of the last Render() (only with useErrorText).
    const std::vector<std::string> &Errors() const { return LastErrors; }

    // The last Read() had an error without an answer of the device that was
    // not thrown (useErrorText): the reader should Recover().
    bool LinkFailed() const { return LinkBroken; }
};

#endif
