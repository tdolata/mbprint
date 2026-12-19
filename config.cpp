#include "config.hpp"
#include <unistd.h>
#include <getopt.h>
#include <cerrno>
#include <climits>
#include <cctype>
#include <cstdlib>
#include <iostream>

using namespace std;

ostream &operator<<(ostream &os, const Config &cfg) {
    os << "Pattern:" << cfg.Pattern << endl;
    os << "Mode:" << (cfg.rtu ? "RTU" : "TCP") << endl;
    os << "ModbusID:" << cfg.modbusid << endl;
    os << "Baudrate:" << cfg.baud << endl;
    os << "Serial:" << cfg.dataBits << cfg.parity << cfg.stopBits << endl;
    os << "Interface:" << cfg.interface << endl;
    os << "TCP Port:" << cfg.port << endl;
    os << "Max gap:" << cfg.maxGap << endl;
    os << "Interval:" << cfg.intervalMs << " ms" << endl;
    os << "Iterations:" << cfg.iterations << endl;
    return os;
}

static void Help(ostream &os) {
    os << "mbprint [opt] \"pattern string\"" << endl;
    os << "Options:" << endl;
    os << " -i [serial|ip]        serial device (path starting with '/') or ip address" << endl;
    os << " -p [tcp port]         tcp port (default 502)" << endl;
    os << " -b [baud]             baud rate (default 9600)" << endl;
    os << " -s [8N1]              serial data bits (5-8), parity (N/E/O), stop bits (1/2)" << endl;
    os << " -T [ms]               response timeout (default 500)" << endl;
    os << " -r [count]            retries after a timeout or broken connection (default 0)" << endl;
    os << " -e [text]             show text for values that could not be read and go on" << endl;
    os << " -d [modbus id]        modbus slave address (required for serial) / unit id" << endl;
    os << " -g [registers]        max unused registers read to join placeholders into" << endl;
    os << "                       one request (default 125, 0 = only adjacent)" << endl;
    os << " -v                    print modbus requests to stderr" << endl;
    os << " -t [ms]               read continuously every ms milliseconds (until Ctrl+C)" << endl;
    os << " -n [count]            number of reads (default 1, or unlimited with -t)" << endl;
    os << " -c                    clear the terminal before each output (like watch)" << endl;
    os << " -o [format]           output: text (default), csv, json, influx" << endl;
    os << " -m [name]             influx measurement name (default mbprint)" << endl;
    os << " -h                    help" << endl;
    os << "Pattern string:" << endl;
    os << " {[name=]FORMAT:[ORDER][TYPE]INDEX[.BIT][#COUNT][SCALE][@AREA]}" << endl;
    os << "  e.g. {%08x:a16}  {%.1f:e20*0.1+1000}  {%d:e5.3}  {%s:e100#8}  {%d:7@c}" << endl;
    os << "FORMAT (like printf):" << endl;
    os << " %d %i %u %o %x %X %c %f %F %e %E %g %G %a %A, flags, width and precision, e.g. %08x, %+.2f" << endl;
    os << " %b    binary" << endl;
    os << " %s    text, 2 characters per register, #COUNT registers (default 1)" << endl;
    os << "ORDER - byte order in modbus frame (A - most significant byte), default e:" << endl;
    os << " a ABCD      b BADC      c CDAB      d DCBA        (32 bit, 2 registers)" << endl;
    os << " e AB        f BA                                  (16 bit, 1 register)" << endl;
    os << " g ABCDEFGH  h BADCFEHG  i GHEFCDAB  j HGFEDCBA    (64 bit, 4 registers)" << endl;
    os << "TYPE - how the value is interpreted (default: from the FORMAT):" << endl;
    os << " s signed, u unsigned, f IEEE float/double (32/64 bit only)" << endl;
    os << " default: %d %i -> s, float formats -> f for 32/64 bit and s for 16 bit, others -> u" << endl;
    os << "INDEX  - register / bit address, counted from 0" << endl;
    os << ".BIT   - show only this bit of the value (0 = least significant)" << endl;
    os << "SCALE  - value [*k | /k] [+o | -o], e.g. *0.1+1000, /10-40" << endl;
    os << "AREA   - h holding registers (default), i input registers, c coils, d discrete inputs" << endl;
    os << "         coils and discrete inputs take no ORDER, e.g. {%d:7@c}" << endl;
    os << "Example:" << endl;
    os << " mbprint -d1 -i/dev/ttyS0 -b115200 \"Some hex value {%08x:a16} and float {%f:a100}\"" << endl;
    os << " mbprint -i192.168.1.10 -p502 \"Temperature {%.1f:a0}\"" << endl;
    os << " mbprint -i192.168.1.10 -t1000 -c \"Power {%d:e10} W\"" << endl;
}

static int ParseInt(const char *arg, char opt, long min, long max) {
    char *end = nullptr;
    errno = 0;
    long v = strtol(arg, &end, 10);
    if (errno != 0 || end == arg || *end != '\0' || v < min || v > max) {
        cerr << "Invalid value for -" << opt << ": '" << arg << "' (expected " << min << ".." << max << ")" << endl;
        exit(EXIT_FAILURE);
    }
    return (int)v;
}

Config::Config(int argc, char **argv) {
    int opt;
    bool portSet = false;
    bool iterationsSet = false;

    while ((opt = getopt(argc, argv, "i:p:b:s:T:r:e:d:g:vt:n:co:m:h")) != -1) {
        switch (opt) {
            case 'i':
                interface = optarg;
                break;
            case 'p':
                port = ParseInt(optarg, 'p', 1, 65535);
                portSet = true;
                break;
            case 'b':
                baud = ParseInt(optarg, 'b', 1, INT_MAX);
                break;
            case 's': {
                const string s = optarg;
                const char par = s.size() == 3 ? (char)toupper((unsigned char)s[1]) : 0;
                if (s.size() != 3 || s[0] < '5' || s[0] > '8' || (par != 'N' && par != 'E' && par != 'O') ||
                    (s[2] != '1' && s[2] != '2')) {
                    cerr << "Invalid value for -s: '" << s << "' (expected e.g. 8N1, 8E1, 7O2)" << endl;
                    exit(EXIT_FAILURE);
                }
                dataBits = s[0] - '0';
                parity = par;
                stopBits = s[2] - '0';
                break;
            }
            case 'T':
                timeoutMs = ParseInt(optarg, 'T', 1, 600000);
                break;
            case 'r':
                retries = ParseInt(optarg, 'r', 0, 100);
                break;
            case 'e':
                useErrorText = true;
                errorText = optarg;
                break;
            case 'd':
                modbusid = ParseInt(optarg, 'd', 0, 255);
                break;
            case 'g':
                maxGap = ParseInt(optarg, 'g', 0, 125);
                break;
            case 'v':
                verbose = true;
                break;
            case 't':
                intervalMs = ParseInt(optarg, 't', 1, 86400000);
                break;
            case 'n':
                iterations = ParseInt(optarg, 'n', 0, INT_MAX);
                iterationsSet = true;
                break;
            case 'c':
                clear = true;
                break;
            case 'o':
                output = optarg;
                if (output != "text" && output != "csv" && output != "json" && output != "influx") {
                    cerr << "Invalid value for -o: '" << output << "' (expected text, csv, json or influx)" << endl;
                    exit(EXIT_FAILURE);
                }
                break;
            case 'm':
                measurement = optarg;
                break;
            case 'h':
                Help(cout);
                exit(0);
            default: /* '?' */
                Help(cerr);
                exit(EXIT_FAILURE);
        }
    }

    if (optind >= argc) {
        cerr << "Expected pattern string after options" << endl;
        exit(EXIT_FAILURE);
    }
    if (optind + 1 < argc) {
        cerr << "Too many arguments, expected exactly one pattern string" << endl;
        exit(EXIT_FAILURE);
    }
    if (interface.empty()) {
        cerr << "Missing interface (-i serial device or ip address)" << endl;
        exit(EXIT_FAILURE);
    }

    if (!iterationsSet && intervalMs > 0) iterations = 0;

    // A path (e.g. /dev/ttyS0) means a serial line, anything else is a TCP host.
    rtu = interface.front() == '/' && !portSet;
    if (rtu && modbusid == -1) {
        cerr << "Missing slave address (-d) for the serial line " << interface << endl;
        exit(EXIT_FAILURE);
    }

    Pattern = argv[optind];
}
