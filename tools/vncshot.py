#!/usr/bin/env python3
"""Grab one frame from a VNC server (no password, raw encoding) and write it as a PNG.
Used to check what a viewer really sees:  vncshot.py HOST PORT OUT.png [X,Y ...]
Each X,Y is a left click sent first (half a second apart), to drive the desktop."""
import socket
import struct
import sys
import time
import zlib


def recv(s, n):
    b = b""
    while len(b) < n:
        c = s.recv(n - len(b))
        if not c:
            raise EOFError("server closed the connection")
        b += c
    return b


def png(path, w, h, rgb):
    rows = b"".join(b"\0" + rgb[y * w * 3:(y + 1) * w * 3] for y in range(h))
    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                + chunk(b"IDAT", zlib.compress(rows, 6)) + chunk(b"IEND", b""))


def main(host, port, out, *clicks):
    s = socket.create_connection((host, int(port)), timeout=10)
    s.sendall(recv(s, 12)[:12])                      # echo the protocol version
    n = recv(s, 1)[0]
    types = recv(s, n)
    if 1 not in types:
        raise SystemExit("server wants a password")
    s.sendall(b"\x01")
    if struct.unpack(">I", recv(s, 4))[0] != 0:
        raise SystemExit("security handshake failed")
    s.sendall(b"\x01")                               # shared session
    w, h = struct.unpack(">HH", recv(s, 4))
    recv(s, 16)
    recv(s, struct.unpack(">I", recv(s, 4))[0])      # desktop name
    # 32bpp little-endian, red at bit 16: bytes arrive as B, G, R, X.
    s.sendall(b"\x00\0\0\0" + struct.pack(">BBBBHHHBBB3x", 32, 24, 0, 1, 255, 255, 255, 16, 8, 0))
    s.sendall(struct.pack(">BxHI", 2, 1, 0))         # encodings: raw only
    for c in clicks:
        x, y = (int(v) for v in c.split(","))
        for mask in (0, 1, 0):                       # move, press, release
            s.sendall(struct.pack(">BBHH", 5, mask, x, y))
            time.sleep(0.05)
        time.sleep(0.5)
    s.sendall(struct.pack(">BBHHHH", 3, 0, 0, 0, w, h))
    fb = bytearray(w * h * 3)
    got = 0
    while got < w * h:
        t = recv(s, 1)[0]
        if t != 0:                                   # bell/cut text etc. are not expected here
            raise SystemExit("unexpected message %d" % t)
        recv(s, 1)
        for _ in range(struct.unpack(">H", recv(s, 2))[0]):
            x, y, rw, rh, enc = struct.unpack(">HHHHi", recv(s, 12))
            if enc != 0:
                raise SystemExit("unexpected encoding %d" % enc)
            px = recv(s, rw * rh * 4)
            for row in range(rh):
                src = px[row * rw * 4:(row + 1) * rw * 4]
                o = ((y + row) * w + x) * 3
                fb[o:o + rw * 3:3] = src[2::4]
                fb[o + 1:o + rw * 3:3] = src[1::4]
                fb[o + 2:o + rw * 3:3] = src[0::4]
            got += rw * rh
    png(out, w, h, bytes(fb))
    print("%s: %dx%d" % (out, w, h))


if __name__ == "__main__":
    if len(sys.argv) < 4:
        raise SystemExit(__doc__)
    main(*sys.argv[1:])
