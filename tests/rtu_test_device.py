#!/usr/bin/env python3
"""Modbus RTU test device on a pseudo terminal (no serial hardware needed).

Usage: rtu_test_device.py SLAVE_ID LINKFILE LOGFILE
Creates a pty, writes the path of its serial side to LINKFILE and answers
read holding/input registers (functions 3, 4) for SLAVE_ID: register N has
the value N. Every received frame is logged as "id function index count".
Frames for other addresses are ignored, like a real device does.
"""
import os
import select
import sys
import termios
import tty


def crc16(data):
    crc = 0xFFFF
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return bytes([crc & 0xFF, crc >> 8])


slave_id, link, logfile = int(sys.argv[1]), sys.argv[2], sys.argv[3]
master, slave = os.openpty()
tty.setraw(master)
path = os.ttyname(slave)
log = open(logfile, "a", buffering=1)
with open(link + ".tmp", "w") as f:
    f.write(path)
os.rename(link + ".tmp", link)

buf = b""
while True:
    r, _, _ = select.select([master], [], [], 0.02)
    if r:
        try:
            buf += os.read(master, 256)
        except OSError:
            continue
        continue
    if not buf:
        continue
    frame, buf = buf, b""   # a pause ends the frame
    if len(frame) != 8 or crc16(frame[:6]) != frame[6:]:
        log.write("bad frame %s\n" % frame.hex())
        continue
    uid, fc = frame[0], frame[1]
    index, count = frame[2] << 8 | frame[3], frame[4] << 8 | frame[5]
    log.write("%d %d %d %d\n" % (uid, fc, index, count))
    if uid != slave_id or fc not in (3, 4):
        continue
    body = bytes([uid, fc, 2 * count]) + b"".join(((index + i) & 0xFFFF).to_bytes(2, "big") for i in range(count))
    os.write(master, body + crc16(body))
