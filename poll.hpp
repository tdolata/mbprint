#ifndef _POLL_HPP_
#define _POLL_HPP_

#include "batch.hpp"
#include "pattern.hpp"
#include "reader.hpp"
#include <cstdint>
#include <map>
#include <string>
#include <vector>

struct PollOptions {
    int maxGap = MaxRegistersPerRequest;   // unused addresses allowed inside one request
    int retries = 0;                       // extra attempts after an error without a device answer
    bool useErrorText = false;             // on a failed read show errorText instead of failing
    std::string errorText = "ERR";
};

class Poll {
private:
    using Data = std::map<int, uint16_t>[4];   // per area: address -> value (missing = not read)

    const std::vector<PatternItem> Items;
    std::vector<Block> Ranges;   // addresses used by the placeholders
    std::vector<Block> Plan;     // requests sent to the device
    PollOptions Options;
    std::vector<std::string> LastErrors;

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

    // Reads everything used by the pattern and returns the filled-in text.
    // With useErrorText, failed values are shown as errorText and the errors
    // are available from Errors(); otherwise the first error is thrown.
    std::string Render(RegisterReader &reader);

    // Errors of the last Render() (only with useErrorText).
    const std::vector<std::string> &Errors() const { return LastErrors; }
};

#endif
