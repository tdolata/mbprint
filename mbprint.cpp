#include "config.hpp"
#include "connect.hpp"
#include "poll.hpp"
#include <exception>
#include <iostream>

using namespace std;

int main(int argc, char **argv) {
    try {
        Config config(argc, argv);
        Poll poll(config.Pattern, config.maxGap);   // validate the pattern before connecting
        Connection connection(config);

        cout << poll.Render(connection) << endl;
    } catch (const exception &e) {
        cerr << "mbprint: " << e.what() << endl;
        return 1;
    }

    return 0;
}
