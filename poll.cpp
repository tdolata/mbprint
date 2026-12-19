#include "poll.hpp"
#include <iostream>
#include <map>

using namespace std;

// {format:orderINDEX}, e.g. {%08x:a16}
const regex Poll::R("\\{(%[^:{}]+):([a-f])(\\d+)\\}");

void Poll::Loop(Connection &conn) {
    string out;
    map<string, string> cache;   // the same placeholder is read only once
    auto last = Pattern.cbegin();

    for (sregex_iterator it(Pattern.cbegin(), Pattern.cend(), R), end; it != end; ++it) {
        const smatch &m = *it;
        out.append(last, m[0].first);

        auto c = cache.find(m.str(0));
        if (c == cache.end()) {
            int index = stoi(m.str(3));
            c = cache.emplace(m.str(0), conn.Read(index, m.str(1), m.str(2).front())).first;
        }
        out += c->second;
        last = m[0].second;
    }
    out.append(last, Pattern.cend());

    cout << out << endl;
}
