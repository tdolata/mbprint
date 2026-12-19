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
 -s [8N1]              serial data bits (5-8), parity (N/E/O), stop bits (1/2), default 8N1<br>
 -T [ms]               response timeout (default 500)<br>
 -r [count]            retries after a timeout or broken connection (default 0)<br>
 -e [text]             show text for values that could not be read and go on<br>
 -d [modbus id]        modbus slave address / unit id (RTU and TCP)<br>
 -g [registers]        max unused registers read to join placeholders into one request (default 125, 0 = only adjacent)<br>
 -v                    print modbus requests to stderr<br>
 -t [ms]               read continuously every ms milliseconds (until Ctrl+C)<br>
 -n [count]            number of reads (default 1, or unlimited with -t)<br>
 -c                    clear the terminal before each output (like watch)<br>
 -o [format]           output: text (default), csv, json, influx<br>
 -m [name]             influx measurement name (default mbprint)<br>
 -h                    help<br>

### Pattern string
```
{[name=]FORMAT:[ORDER][TYPE]INDEX[.BIT][#COUNT][SCALE][@AREA]}
```
The original short form `{FORMAT:ORDERINDEX}` (e.g. `{%08x:a16}`) still works.

| Part | Meaning |
|------|---------|
| `name=` | optional name of the value (used by structured outputs) |
| `FORMAT` | like printf: `%d %i %u %o %x %X %c %f %F %e %E %g %G %a %A` with flags, width and precision (`%08x`, `%+.2f`); `%b` binary; `%s` text (2 characters per register) |
| `ORDER` | byte order in the modbus frame, A = most significant byte (default `e`):<br>`a` ABCD, `b` BADC, `c` CDAB, `d` DCBA – 32 bit, 2 registers<br>`e` AB, `f` BA – 16 bit, 1 register<br>`g` ABCDEFGH, `h` BADCFEHG, `i` GHEFCDAB, `j` HGFEDCBA – 64 bit, 4 registers |
| `TYPE` | `s` signed, `u` unsigned, `f` IEEE float / double (32/64 bit). Default from the format: `%d %i` → signed, float formats → `f` for 32/64 bit and signed integer for 16 bit, others → unsigned |
| `INDEX` | register or bit address, counted from 0 |
| `.BIT` | only this bit of the value (0 = least significant), e.g. `{%d:e5.3}` |
| `#COUNT` | number of registers of a `%s` text, e.g. `{%s:e100#8}` (16 characters); `f` swaps the 2 characters of each register |
| `SCALE` | `value [*k \| /k] [+o \| -o]`, e.g. `{%.1f:e20*0.1+1000}`, `{%d:e3/10-40}` |
| `@AREA` | `h` holding registers (default), `i` input registers, `c` coils, `d` discrete inputs; coils and discrete inputs take no ORDER: `{%d:7@c}` |

Examples of values:
- `{%.2f:a100}` – 32-bit float, ABCD
- `{%f:gf0}` – 64-bit double, ABCDEFGH
- `{%lld:i8}` – 64-bit signed integer, word-swapped
- `{%.1f:e20*0.1+1000}` – 16-bit signed register × 0.1 + 1000
- `{%u:eu20}` – the same register as unsigned
- `{%d:e5.15}` – bit 15 of register 5
- `{%-16s:e100#8}` – 16-character text from registers 100–107
- `{%d:30@i}`, `{%d:7@c}`, `{%d:2@d}` – input register, coil, discrete input

### Command line examples

**mbprint -d1 -i/dev/ttyS0 -b115200 "Some hex value {%08x:a16} and float {%f:a100}"**<br>
**mbprint -i192.168.1.10 -p502 "Temperature {%.1f:a0}"**<br>
**mbprint -i192.168.1.10 -t1000 -c "Power {%d:e10} W"**<br>
**mbprint -i192.168.1.10 -t5000 -o csv "{temp=%.1f:e10*0.1} {power=%d:a20}" >> log.csv**<br>
**mbprint -i/dev/ttyUSB0 -b19200 -s8E1 -d3 -T300 -r2 -e--- "U={%.1f:e0/10} V"**<br>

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

## Errors and retries
`-r N` repeats a request up to N times after an error without an answer from the
device (timeout, CRC error, broken connection), reopening the connection before
each attempt. Modbus exceptions sent by the device are not retried.
By default a failed read stops the output; with `-e TEXT` the values that could
not be read are shown as TEXT, the rest of the line is printed, the error goes
to stderr and the exit code is 1.

## Output formats
`-o` selects how each read is printed. `text` prints the pattern with the values
filled in. The other formats use only the placeholders (literal text is ignored),
one line per read, with the time of the read:

```
$ mbprint -i10.0.0.5 -o csv "{temp=%.1f:e10*0.1+1000} {name=%s:e16#4} {alarm=%d:e11.3}"
time,temp,name,alarm
2026-12-19T03:02:01.160+01:00,1025.0,mbprint,1

$ mbprint ... -o json "..."
{"time":"2026-12-19T03:02:01.364+01:00","temp":1025.0,"name":"mbprint","alarm":1}

$ mbprint ... -o influx -m boiler "..."
boiler temp=1025.0,name="mbprint",alarm=1i 1797649321568532330
```

Values are named with `name=` in the placeholder; unnamed ones get a name from the
area and address: `hr16` (holding register 16), `ir5`, `co3`, `di2`, `hr5_3`
(bit 3 of register 5). A placeholder repeated in the pattern is one field.
The csv header is printed once. With `-e`, values that could not be read are empty
in csv, `null` in json and left out in influx. In influx, integer formats
(`%d %i %u`) are written as integers, other numbers as floats and the rest as strings.

