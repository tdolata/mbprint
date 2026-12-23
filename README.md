# mbprint
[![build](https://github.com/tdolata/mbprint/actions/workflows/build.yml/badge.svg)](https://github.com/tdolata/mbprint/actions/workflows/build.yml)

mbprint displays Modbus registers in a similar way to printf.

It reads registers and bits from a Modbus TCP or Modbus RTU (serial) device and
prints them using a pattern string. The pattern is printed as it is, with every
placeholder in curly braces replaced by a value read from the device, formatted
like `printf(3)` does it:

```sh
mbprint -i192.168.1.10 "Temperature {%.1f:a0} C, status {%04x:e2}"
```

All values used by the pattern are read with as few requests as possible. The
pattern can be printed once, or repeatedly in continuous mode, as text or as csv,
json or InfluxDB records.

The same documentation is installed as a manual page: `man mbprint`
(source: [doc/mbprint.1.in](doc/mbprint.1.in)).

## Build, test and install

Requires CMake (3.10+), a C++14 compiler, pkg-config and libmodbus
(`sudo apt-get install cmake pkg-config libmodbus-dev`).

```sh
cmake -S . -B build                  # Release by default
cmake --build build
ctest --test-dir build --output-on-failure
sudo cmake --install build           # /usr/local/bin/mbprint, /usr/local/share/man/man1/mbprint.1
```

Use `-DCMAKE_INSTALL_PREFIX=...` to install elsewhere and `-DMBPRINT_BUILD_TESTS=OFF`
to skip building the tests. Before installing, the manual page can be read with
`man build/mbprint.1`.

### Releases

Ready-made packages (`.deb` for Debian 13+ / Ubuntu 24.04+ and a `.tar.gz`) are on the
[releases page](https://github.com/tdolata/mbprint/releases). To make a release:

1. Set the version in `project(mbprint VERSION ...)` in `CMakeLists.txt` (and the date in
   `doc/mbprint.1.in`).
2. Optionally write the release text to `doc/release-notes/vX.Y.Z.md`; without it GitHub
   generates one from the merged pull requests.
3. Merge to `main`, then tag and push: `git tag vX.Y.Z && git push origin vX.Y.Z`.

The [release workflow](.github/workflows/release.yml) builds, runs all tests, makes the
packages with `packaging/make-packages.sh`, checks that they install and publishes the
release. The tag must match the version in `CMakeLists.txt`. The packages can also be made
locally: `packaging/make-packages.sh build dist` (needs `dpkg-dev`).

## Synopsis

```
mbprint -i host [-p port] [-d id] [options] pattern
mbprint -i device -d id [-b baud] [-s 8N1] [options] pattern
mbprint -h
```

If the argument of `-i` is a path (it starts with `/`, e.g. `/dev/ttyUSB0`) and no
`-p` is given, the serial line (RTU) is used; otherwise it is the host name or the
IP address of a Modbus TCP device.

## Options

### Connection

| Option | Description |
|--------|-------------|
| `-i interface` | Serial device (a path starting with `/`) or the IP address / host name of a Modbus TCP device. Required. |
| `-p port` | TCP port (default 502). |
| `-d id` | Slave address of the device (0-255). Required for the serial line. Addresses 248-255 are reserved by the Modbus standard but used by some serial devices; they need libmodbus 3.1.8 or newer. For Modbus TCP it is the unit identifier, which gateways use to select a device; without `-d` the library default (255) is sent. |
| `-b baud` | Baud rate of the serial line (default 9600). A rate that the serial line cannot be set to is an error. |
| `-s 8N1` | Serial line settings: data bits (5-8), parity (`N` none, `E` even, `O` odd) and stop bits (1 or 2), e.g. `8E1`, `7O2`. Default `8N1`. |
| `-T ms` | Response timeout in milliseconds (1-600000, default 500). |

### Reading

| Option | Description |
|--------|-------------|
| `-g registers` | Maximum number of unused addresses read to join two placeholders into one request (0-125, default 125; 0 = join only adjacent addresses). See [Reading in one request](#reading-in-one-request). |
| `-r count` | Retries of a request after a timeout or a broken connection (0-100, default 0). See [Errors and retries](#errors-and-retries). |
| `-e text` | Show *text* in place of values that could not be read, print the rest and go on, instead of stopping with an error. |
| `-v` | Print every Modbus request to standard error, e.g. `read index:0 count:12`. |

### Continuous mode

| Option | Description |
|--------|-------------|
| `-t ms` | Read and print every *ms* milliseconds (1-86400000) until Ctrl+C. |
| `-n count` | Number of reads (default 1, or unlimited with `-t`; 0 = unlimited). |
| `-c` | Clear the terminal before each output, like `watch(1)` (text output only). |

### Output

| Option | Description |
|--------|-------------|
| `-o format` | Output format: `text` (default), `csv`, `json` or `influx`. See [Output formats](#output-formats). |
| `-m name` | Measurement name of the `influx` output (default mbprint). |
| `-h` | Print a short help and exit. |

## Pattern

Text outside curly braces is printed as it is. A placeholder has the form

```
{[name=]FORMAT:[ORDER][TYPE]INDEX[.BIT][#COUNT][SCALE][@AREA]}
```

The original short form `{FORMAT:ORDERINDEX}` (e.g. `{%08x:a16}`) still works.
Something that looks like a placeholder but is not valid, e.g. `{%x}`, is reported
as an error; the whole pattern is checked before connecting. A placeholder used
several times is read once.

| Part | Meaning |
|------|---------|
| `name=` | Optional name of the value, used by the csv, json and influx outputs: a letter or `_` followed by letters, digits or `_`. |
| `FORMAT` | A `printf(3)` conversion with optional flags (`- + space # 0`), width and precision: `%d %i %u %o %x %X %c %f %F %e %E %g %G %a %A` (e.g. `%08x`, `%+.2f`, `%-6d`). Length modifiers (`l`, `ll`, `h`...) are accepted and ignored. Two special formats:<br>`%b` the value in binary, all its bits (16, 32 or 64; 1 for `.BIT`, coils and discrete inputs).<br>`%s` text, 2 characters per register, see `#COUNT`. Flags `-`, width and precision are allowed (`%-16s`, `%.10s`). |
| `ORDER` | Byte order of the value in the Modbus frame, A = most significant byte. It also sets how many registers are read. Default `e`.<br>`a` ABCD, `b` BADC, `c` CDAB, `d` DCBA: 32 bit, 2 registers.<br>`e` AB, `f` BA: 16 bit, 1 register.<br>`g` ABCDEFGH, `h` BADCFEHG, `i` GHEFCDAB, `j` HGFEDCBA: 64 bit, 4 registers. |
| `TYPE` | How the value is interpreted: `s` signed integer, `u` unsigned integer, `f` IEEE 754 float (32 bit) or double (64 bit). Without TYPE it follows the format: `%d %i` signed; float formats (`%f %e %g %a`...) `f` for 32 and 64 bit and signed integer for 16 bit; all other formats unsigned. An integer format used with a float value, or with scaling, shows the rounded result. |
| `INDEX` | Address of the register or bit, counted from 0 (0-65535). |
| `.BIT` | Use only this bit of the value (0 = least significant); shows 0 or 1. |
| `#COUNT` | Number of registers of a `%s` text (1-125, default 1). ORDER `e` takes the high byte of each register first, `f` the low byte. The text ends at the first NUL character, trailing spaces are removed and characters that cannot be printed are shown as `?`. |
| `SCALE` | `[*k\|/k] [+o\|-o]`: the value is multiplied (or divided) by *k* and then *o* is added (or subtracted), e.g. `*0.1+1000`, `/10-40`, `*1e-3`. |
| `@AREA` | `h` holding registers (default, function 3), `i` input registers (function 4), `c` coils (function 1), `d` discrete inputs (function 2). Coils and discrete inputs are single bits: they take only an address, without ORDER, TYPE, .BIT or #COUNT, e.g. `{%d:7@c}`. |

## Reading in one request

Before the first read the addresses used by the pattern are joined into as few
requests as possible: one per area, up to 125 registers or 2000 bits each. Two
placeholders go into one request when at most `-g` unused addresses lie between
them. If the device rejects such a request with the exception *illegal data
address* (it has no registers in the gap), the request is split into parts
containing only the addresses actually used, and the split is kept for the next
reads. Use `-v` to see the requests and `-g 0` for devices that answer slowly or
wrongly to registers they do not have.

## Continuous mode

With `-t` the device is read every given number of milliseconds, counted from the
start of one read to the start of the next (a slow read does not shift the
following ones), until Ctrl+C or SIGTERM, or `-n` times. `-n` without `-t` repeats
the reads one after another. Ctrl+C also ends a read that is being repeated with
`-r`, after the request that is waiting for its answer (at most the time of `-T`); a
second Ctrl+C ends the program at once. An error in one read is printed to standard error and
the loop goes on; after a timeout or a broken connection the connection is reopened
before the next read.

## Errors and retries

`-r N` repeats a request up to N times after an error without an answer from the
device (timeout, CRC error, broken connection), reopening the connection before
each attempt. Modbus exceptions sent by the device (e.g. *illegal data address*)
are not retried.

By default a failed read stops the output of that read. With `-e text` the values
that could not be read are shown as *text*, the rest of the line is printed, and
the error is printed to standard error.

## Output formats

`-o text` prints the pattern with the values filled in. The other formats use only
the placeholders (the text around them is ignored) and print one line per read with
the time of the read:

| Format | Output |
|--------|--------|
| `csv` | A header line `time,name,...` once, then `time,value,...` for each read. Fields with commas or quotes are quoted. |
| `json` | One object per line: `{"time":"...","name":value,...}`. The format of the placeholder decides the type, so a value always has the same one: `%d %i %u` and `%f %e %g` are written as numbers (without padding, `+` and leading zeros), all the others (`%x %o %b %c %s`...) as strings. A number that json cannot hold (`nan`, `inf`) is `null`. |
| `influx` | InfluxDB line protocol: `measurement name=value,... timestamp` with the timestamp in nanoseconds. The format of the placeholder decides the type as for json: `%d %i %u` are written as integers (`42i`), `%f %e %g` as floats and the rest as strings. A value that its type cannot hold (`nan`, `inf`, an integer above 9223372036854775807) is left out. |

The time is local time in ISO 8601 with milliseconds, e.g.
`2026-12-19T03:02:01.160+01:00`. Values are named with `name=` in the placeholder;
unnamed values get a name from the area and the address: `hr16` (holding register
16), `ir5`, `co3`, `di2`, `hr5_3` (bit 3 of register 5). Repeated names get a
suffix that makes them different (`_2`, `_3`...). With `-e`, values that could not be read are empty in csv,
`null` in json and left out in influx.

For example:

```
$ mbprint -i10.0.0.5 -o csv "{temp=%.1f:e10*0.1+1000} {name=%s:e16#4} {alarm=%d:e11.3}"
time,temp,name,alarm
2026-12-19T03:02:01.160+01:00,1025.0,mbprint,1

$ mbprint -i10.0.0.5 -o json "{temp=%.1f:e10*0.1+1000} {name=%s:e16#4} {alarm=%d:e11.3}"
{"time":"2026-12-19T03:02:01.364+01:00","temp":1025.0,"name":"mbprint","alarm":1}

$ mbprint -i10.0.0.5 -o influx -m boiler "{temp=%.1f:e10*0.1+1000} {name=%s:e16#4} {alarm=%d:e11.3}"
boiler temp=1025.0,name="mbprint",alarm=1i 1797649321568532330
```

## Exit status

| Status | Meaning |
|--------|---------|
| 0 | All reads succeeded. |
| 1 | Invalid options or pattern, the connection failed, or at least one read failed (also in continuous mode and with `-e`). |

## Environment

`TZ`: time zone of the times in the csv and json outputs.

## Examples

### Connecting

Holding register 0 of a Modbus TCP device on the default port 502:

```sh
mbprint -i192.168.1.10 "Register 0 = {%d:0}"
```

A device behind a gateway on port 1502, unit identifier 17, register 100 in hex:

```sh
mbprint -i192.168.1.10 -p1502 -d17 "{%04X:e100}"
```

Slave 3 on a serial line, 19200 baud, even parity; register 0 holds tenths of a volt:

```sh
mbprint -i/dev/ttyUSB0 -b19200 -s8E1 -d3 "Voltage {%.1f:e0/10} V"
```

A serial device with the address 255:

```sh
mbprint -i/dev/ttyUSB0 -d255 "{%d:e0} {%d:e1}"
```

A 32-bit hex value and a float, slave 1 on /dev/ttyS0:

```sh
mbprint -d1 -i/dev/ttyS0 -b115200 "Some hex value {%08x:a16} and float {%f:a100}"
```

### Byte orders and types

Find the byte order of a float by printing it in all four 32-bit orders:

```sh
mbprint -i10.0.0.5 "a={%g:a0} b={%g:b0} c={%g:c0} d={%g:d0}"
```

One register shown as signed, unsigned, hex and binary:

```sh
mbprint -i10.0.0.5 "{%d:e3} {%u:e3} {%04x:e3} {%b:e3}"
```

A 64-bit energy counter (4 registers, ABCDEFGH) and a little-endian double:

```sh
mbprint -i10.0.0.5 "Energy {%llu:g40} Wh, {%.6f:jf44}"
```

A 32-bit float rounded to an integer, and a 32-bit unsigned value as a decimal:

```sh
mbprint -i10.0.0.5 "{%d:af20} {%.0f:cu22}"
```

### Scaling

Temperature in tenths of a degree, signed:

```sh
mbprint -i10.0.0.5 "T={%.1f:e20*0.1} C"
```

A value with an offset, and an unsigned counter in hundredths:

```sh
mbprint -i10.0.0.5 "{%.1f:e20*0.1+1000} {%.1f:e21/10-40} {%.2f:eu22*0.01} kWh"
```

### Bits

Single bits of a status word, and the whole word in binary:

```sh
mbprint -i10.0.0.5 "run={%d:e30.0} fault={%d:e30.1} alarm={%d:e30.15} {%b:e30}"
```

### Text

A 16-character model name and an 8-character serial number with swapped bytes:

```sh
mbprint -i10.0.0.5 "Model: {%s:e100#8}  Serial: {%s:f108#4}"
```

### Data areas

An input register, a float in input registers, a coil and a discrete input:

```sh
mbprint -i10.0.0.5 "in={%d:3@i} f={%.2f:c10@i} coil={%d:0@c} di={%d:5@d}"
```

### Requests

Three registers read with one request (`read index:0 count:121` on standard error):

```sh
mbprint -v -i10.0.0.5 "{%d:0} {%d:50} {%d:120}"
```

The same, but without reading the registers in between (3 requests):

```sh
mbprint -v -g0 -i10.0.0.5 "{%d:0} {%d:50} {%d:120}"
```

### Continuous mode

Refresh every second on a clean screen, like watch:

```sh
mbprint -i10.0.0.5 -t1000 -c "Power {%d:e10} W"
```

Twenty reads, 500 ms apart:

```sh
mbprint -i10.0.0.5 -t500 -n20 "{%d:e10}"
```

A serial device that sometimes does not answer: 300 ms timeout, 2 retries, `---`
for missing values, without stopping:

```sh
mbprint -i/dev/ttyUSB0 -d3 -T300 -r2 -e--- -t1000 "U={%.1f:e0/10} V I={%.2f:e1/100} A"
```

### Output formats and scripts

Log to a csv file every 5 seconds (each start of mbprint writes a header line):

```sh
mbprint -i10.0.0.5 -t5000 -o csv "{temp=%.1f:e10*0.1} {power=%d:a20}" >> log.csv
```

Take one value from the json output with `jq(1)`:

```sh
mbprint -i10.0.0.5 -o json "{temp=%.1f:e10*0.1} {power=%d:a20}" | jq .temp
```

Send a record to InfluxDB 1.x (e.g. from cron):

```sh
mbprint -i10.0.0.5 -o influx -m boiler "{temp=%.1f:e10*0.1}" | curl -s --data-binary @- "http://localhost:8086/write?db=home"
```

Use a value in a shell script and check the exit status:

```sh
T=$(mbprint -i10.0.0.5 "{%.1f:e10*0.1}") || echo "read failed"
```

## See also

`printf(3)`, `watch(1)`, `jq(1)`, [libmodbus](https://libmodbus.org)
