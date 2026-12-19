# mbprint
[![build](https://github.com/tdolata/mbprint/actions/workflows/build.yml/badge.svg)](https://github.com/tdolata/mbprint/actions/workflows/build.yml)

An application that displays Modbus registers in a similar way to printf.

## Build, test and install

Requires CMake (3.10+), a C++14 compiler, pkg-config and libmodbus
(`sudo apt-get install cmake pkg-config libmodbus-dev`).

```sh
cmake -S . -B build                  # Release by default
cmake --build build
ctest --test-dir build --output-on-failure
sudo cmake --install build           # /usr/local/bin/mbprint
```

Use `-DCMAKE_INSTALL_PREFIX=...` to install elsewhere and `-DMBPRINT_BUILD_TESTS=OFF`
to skip building the tests.

## Usage

mbprint [opt] "pattern string"<br>
Options:<br>
 -i [serial|ip]        serial device (path starting with '/') or ip address<br>
 -p [tcp port]         tcp port (default 502)<br>
 -b [baud]             baud rate (default 9600)<br>
 -d [modbus id]        modbus slave address / unit id (RTU and TCP)<br>
 -g [registers]        max unused registers read to join placeholders into one request (default 125, 0 = only adjacent)<br>
 -v                    print modbus requests to stderr<br>
 -t [ms]               read continuously every ms milliseconds (until Ctrl+C)<br>
 -n [count]            number of reads (default 1, or unlimited with -t)<br>
 -c                    clear the terminal before each output (like watch)<br>
 -h                    help<br>

Pattern string:<br>
 {[:fmt:]:[a-f][:index:]} <=> {[display format]:[byte order][index]}<br>

Display format:<br>
 like printf function: %d %i %u %o %x %X %c %f %F %e %E %g %G %a %A<br>
 flags, width and precision are allowed, e.g. %08x, %+.2f<br>
 there is a special switch %b used to display a binary format<br>
 float formats require a 32-bit byte order (a-d)<br>
Byte order in modbus frame (A - most significant byte):<br>
 a     - ABCD<br>
 b     - BADC<br>
 c     - CDAB<br>
 d     - DCBA<br>
 e     - AB<br>
 f     - BA<br>
Index:<br>
 modbus register index count from 0<br>

Example:<br>
**mbprint -d1 -i/dev/ttyS0 -b115200 "Some hex value {%08x:a16} and float {%f:a100}"**<br><br>
**mbprint -i192.168.1.10 -p502 "Temperature {%.1f:a0}"**<br>
**mbprint -i192.168.1.10 -t1000 -c "Power {%d:e10} W"**<br>

## Reading registers in one request
All registers used by the pattern are read with as few requests as possible
(at most 125 registers per request). Placeholders are joined into one request
when at most `-g` unused registers lie between them. If the device rejects such
a request with "illegal data address" (it has no registers in the gap), the
request is split into parts with only the registers actually used, and this
split is kept for the next reads. Use `-v` to see the requests.

## Continuous mode
With `-t` the registers are read every given number of milliseconds (measured
from the start of one read to the start of the next) until Ctrl+C, or `-n`
times. An error in one read is printed to stderr and the loop goes on; after a
timeout or a broken connection the connection is reopened before the next read.
The exit code is 1 if any read failed.

