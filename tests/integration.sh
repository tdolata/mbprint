#!/usr/bin/env bash
# Integration test: runs mbprint against a local Modbus TCP test server.
# Usage: integration.sh MBPRINT TEST_SERVER
set -u
MBPRINT=$1
SERVER=$2
WORK=$(mktemp -d)
LOG=$WORK/requests.log
FAILED=0
SERVER_PID=

cleanup() { [ -n "$SERVER_PID" ] && kill "$SERVER_PID" 2>/dev/null; rm -rf "$WORK"; }
trap cleanup EXIT

for attempt in 1 2 3 4 5; do
    PORT=$((20000 + RANDOM % 20000))
    rm -f "$LOG"
    "$SERVER" "$PORT" "$LOG" &
    SERVER_PID=$!
    for _ in $(seq 50); do
        [ -s "$LOG" ] && break
        kill -0 "$SERVER_PID" 2>/dev/null || break
        sleep 0.1
    done
    [ -s "$LOG" ] && break
    kill "$SERVER_PID" 2>/dev/null; SERVER_PID=
done
[ -n "$SERVER_PID" ] || { echo "cannot start test server"; exit 1; }

requests() { grep -vc ready "$LOG"; }

# expect NAME EXPECTED_OUTPUT EXPECTED_RC [mbprint args...]
expect() {
    local name=$1 want=$2 want_rc=$3; shift 3
    local got rc
    got=$("$MBPRINT" -i127.0.0.1 -p"$PORT" "$@" 2>&1); rc=$?
    if [ "$got" == "$want" ] && [ "$rc" == "$want_rc" ]; then
        echo "[  OK  ] $name"
    else
        echo "[ FAIL ] $name"
        echo "    expected (rc=$want_rc): $want"
        echo "    got      (rc=$rc): $got"
        FAILED=1
    fi
}

expect "byte orders" "a=12345678 b=34127856 c=56781234 d=78563412 e=1234 f=3412" 0 \
    "a={%08x:a0} b={%08x:b0} c={%08x:c0} d={%08x:d0} e={%04x:e0} f={%04x:f0}"
expect "signed and float" "-1 -2 4294967294 1.50" 0 "{%d:e2} {%d:a6} {%u:a6} {%.2f:a4}"
expect "binary" "0001001000110100" 0 "{%b:e0}"
expect "repeated placeholder" "1234 1234" 0 "{%04x:e0} {%04x:e0}"
expect "unit id over tcp" "-1" 0 -d1 "{%d:e2}"
expect "unit id 255 over tcp" "-1" 0 -d255 "{%d:e2}"
expect "invalid format" "mbprint: unsupported display format: '%p' in {%p:e0}" 1 "{%p:e0}"
expect "illegal address" "mbprint: modbus_read_registers index:25 count:1: Illegal data address" 1 "{%d:e25}"

# expect_requests NAME EXPECTED_REQUEST_LOG [mbprint args...]
expect_requests() {
    local name=$1 want=$2; shift 2
    : > "$LOG"
    "$MBPRINT" -i127.0.0.1 -p"$PORT" "$@" > /dev/null 2>&1
    local got; got=$(tr '\n' ';' < "$LOG")
    if [ "$got" == "$want" ]; then
        echo "[  OK  ] $name"
    else
        echo "[ FAIL ] $name: expected requests '$want', got '$got'"
        FAILED=1
    fi
}

expect_requests "one request" "0 11;" "{%d:e0} {%d:a6} {%d:e10}"
expect_requests "gap 0" "0 1;6 2;10 1;" -g0 "{%d:e0} {%d:a6} {%d:e10}"
expect_requests "split on illegal address" "0 31;0 1;30 1;" "{%d:e0} {%d:e30}"
expect "values after split" "4660 30" 0 "{%d:e0} {%d:e30}"
expect "verbose" "read index:0 count:11
4660 250" 0 -v "{%d:e0} {%d:e10}"

expect "continuous -n3" "4660
4660
4660" 0 -t20 -n3 "{%d:e0}"

START=$(date +%s%N)
"$MBPRINT" -i127.0.0.1 -p"$PORT" -t100 "{%d:e0}" > "$WORK/cont.out" 2>&1 &
PID=$!
sleep 0.35
kill -INT $PID
wait $PID; RC=$?
LINES=$(wc -l < "$WORK/cont.out")
if [ "$RC" == 0 ] && [ "$LINES" -ge 3 ] && [ "$LINES" -le 5 ]; then
    echo "[  OK  ] continuous until Ctrl+C ($LINES lines)"
else
    echo "[ FAIL ] continuous until Ctrl+C: rc=$RC lines=$LINES"; cat "$WORK/cont.out"; FAILED=1
fi

expect "64-bit, scaling, bit, text" "123456789abcdef 1025.0 1 mbprint" 0 \
    "{%llx:g12} {%.1f:e10*0.1+1000} {%d:e11.3} {%s:e16#4}"
expect "input registers, coils, discrete inputs" "100 101 1 0 1" 0 "{%d:0@i} {%d:1@i} {%d:3@c} {%d:4@c} {%d:5@d}"
expect_requests "one request per area" "0 12;0 2;3 2;5 1;" "{%d:0@i} {%d:1@i} {%d:3@c} {%d:4@c} {%d:5@d} {%d:e0} {%d:e11}"

expect "error text" "4660 ERR 100
mbprint: modbus_read_registers index:25 count:1: Illegal data address" 1 -eERR "{%d:e0} {%d:e25} {%d:0@i}"
expect "response timeout option" "4660" 0 -T200 -r2 "{%d:e0}"
expect "connection refused" "mbprint: Connection 127.0.0.1 failed: Connection refused" 1 -p1 "{%d:e0}"

# expect_match NAME REGEX [mbprint args...]
expect_match() {
    local name=$1 want=$2; shift 2
    local got; got=$("$MBPRINT" -i127.0.0.1 -p"$PORT" "$@" 2>&1)
    if [[ "$got" =~ $want ]]; then
        echo "[  OK  ] $name"
    else
        echo "[ FAIL ] $name: '$got' does not match '$want'"; FAILED=1
    fi
}

TS='[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9:]{8}\.[0-9]{3}[-+][0-9]{2}:[0-9]{2}'
expect_match "csv" "^time,u,hr0"$'\n'"$TS,-1,4660$" -o csv "{u=%d:e2} {%d:e0}"
expect_match "json" "^\\{\"time\":\"$TS\",\"u\":-1,\"name\":\"mbprint\"\\}$" -o json "{u=%d:e2} {name=%s:e16#4}"
expect_match "influx" "^power u=-1i,f=1.5 [0-9]{19}$" -o influx -m power "{u=%d:e2} {f=%g:a4}"

exit $FAILED
