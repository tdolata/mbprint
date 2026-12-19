#include "poll.hpp"
#include <exception>
#include <iostream>

using namespace std;

int main(int argc, char **argv) {
    try {
        Config config(argc, argv);
        Connection connection(config);
        Poll poll(config);

        poll.Loop(connection);
    } catch (const exception &e) {
        cerr << "mbprint: " << e.what() << endl;
        return 1;
    }

    return 0;
}
