#!/usr/bin/env bash
# RTU test: runs mbprint over a pseudo terminal against tests/rtu_test_device.py.
# Usage: rtu.sh MBPRINT PYTHON
set -u
MBPRINT=$1
PYTHON=$2
DIR=$(cd "$(dirname "$0")" && pwd)
WORK=$(mktemp -d)
FAILED=0
PID=

cleanup() { [ -n "$PID" ] && kill "$PID" 2>/dev/null; rm -rf "$WORK"; }
trap cleanup EXIT

start_device() {   # start_device SLAVE_ID
    [ -n "$PID" ] && kill "$PID" 2>/dev/null && wait "$PID" 2>/dev/null
    rm -f "$WORK/link" "$WORK/log"
    "$PYTHON" -I "$DIR/rtu_test_device.py" "$1" "$WORK/link" "$WORK/log" &
    PID=$!
    for _ in $(seq 50); do [ -f "$WORK/link" ] && break; sleep 0.1; done
    DEV=$(cat "$WORK/link")
}

# expect NAME EXPECTED_OUTPUT EXPECTED_RC [mbprint args...]
expect() {
    local name=$1 want=$2 want_rc=$3; shift 3
    local got rc
    got=$("$MBPRINT" -i"$DEV" -T300 "$@" 2>&1); rc=$?
    if [ "$got" == "$want" ] && [ "$rc" == "$want_rc" ]; then
        echo "[  OK  ] $name"
    else
        echo "[ FAIL ] $name"
        echo "    expected (rc=$want_rc): $want"
        echo "    got      (rc=$rc): $got"
        FAILED=1
    fi
}

for id in 1 247 248 255; do
    start_device $id
    expect "slave $id" "7 5 0x00080009" 0 -d$id "{%d:e7} {%d:5@i} {%#010x:a8}"
    grep -q "^$id 3 7 3$" "$WORK/log" || { echo "[ FAIL ] slave $id: request not sent to $id"; cat "$WORK/log"; FAILED=1; }
done

start_device 255
expect "other address does not answer" \
    "mbprint: modbus_read_registers index:7 count:1: Connection timed out" 1 -d254 "{%d:e7}"
expect "serial settings" "7" 0 -d255 -b19200 -s8E1 "{%d:e7}"
# libmodbus up to 3.1.10 would silently use 9600 baud; newer versions really set the rate.
GOT=$("$MBPRINT" -i"$DEV" -T300 -d255 -b14400 "{%d:e7}" 2>&1); RC=$?
if { [ "$GOT" == "7" ] && [ "$RC" == 0 ]; } ||
   { [ "$GOT" == "mbprint: baud rate 14400 is not supported (the serial line would run at 9600 baud)" ] && [ "$RC" == 1 ]; }; then
    echo "[  OK  ] unusual baud rate: $GOT"
else
    echo "[ FAIL ] unusual baud rate: rc=$RC $GOT"; FAILED=1
fi
expect "missing -d" "Missing slave address (-d) for the serial line $DEV" 1 "{%d:e7}"

exit $FAILED
