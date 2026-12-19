#ifndef _CONFIG_HPP_
#define _CONFIG_HPP_

#include <string>
#include <iostream>

class Config {

public:
    Config(int argc, char **argv);

    std::string Pattern;

    std::string interface;
    int port = 502;          // Modbus TCP default port
    int baud = 9600;         // Modbus RTU default baud rate
    int modbusid = -1;       // -1 = not set (library default)
    bool rtu = false;        // true = serial (RTU), false = TCP
    int maxGap = 125;        // unused registers allowed inside one request
    bool verbose = false;    // print modbus requests to stderr
    char parity = 'N';       // -s 8N1: serial line settings
    int dataBits = 8;
    int stopBits = 1;
    int timeoutMs = 0;       // -T: response timeout, 0 = library default
    int retries = 0;         // -r: retries after an error without a device answer
    bool useErrorText = false;
    std::string errorText;   // -e: text shown for values that could not be read
    std::string output = "text";          // -o: text, csv, json, influx
    std::string measurement = "mbprint";  // -m: influx measurement
    int intervalMs = 0;      // -t: time between reads
    long iterations = 1;     // -n: number of reads, 0 = until stopped
    bool clear = false;      // -c: clear the terminal before each output

    friend std::ostream &operator<<(std::ostream &os, const Config &cfg);
};

#endif
