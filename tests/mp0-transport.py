#!/usr/bin/env python3
"""MP.0: measure displayed media time via local SVDRP. No saved screenshots."""
import base64
import os
import re
import secrets
import socket
import subprocess as sp
import sys
import tempfile
import time
from pathlib import Path

clock = time.monotonic
tag = secrets.randbelow(254) + 1
grab = "GRAB .jpg 90 320 180"


def fixture(path):
    # 25 fps, 0.2 s ticks. Two complementary rows protect against unrelated frames.
    cmd = ["ffmpeg", "-v", "error", "-f", "rawvideo", "-pix_fmt", "gray",
           "-s", "320x180", "-r", "25", "-i", "-", "-f", "lavfi", "-i",
           "sine=frequency=440:sample_rate=48000:duration=120", "-af", "volume=0.1",
           "-c:a", "aac", "-c:v", "libx264", "-pix_fmt", "yuv420p", "-threads", "2",
           "-preset", "ultrafast", "-g", "25", "-sc_threshold", "0", str(path)]
    with sp.Popen(cmd, stdin=sp.PIPE) as proc:
        for tick in range(600):
            bits = f"{tag:08b}{tick:010b}"
            row = b"".join(bytes([235 if bit == "1" else 20])*16 for bit in bits)
            inv = bytes(255-v for v in row)
            frame = (b"\x60"*320*36 + (b"\x60"*16+row+b"\x60"*16)*54 +
                     (b"\x60"*16+inv+b"\x60"*16)*54 + b"\x60"*320*36)
            proc.stdin.write(frame*5)
        proc.stdin.close()
        if proc.wait():
            raise RuntimeError("FFmpeg fixture")
    path.chmod(0o644)


def decode(jpeg):
    pixels = sp.check_output(["ffmpeg", "-loglevel", "error", "-i", "pipe:0",
                              "-vf", "scale=320:180", "-frames:v", "1",
                              "-pix_fmt", "gray", "-f", "rawvideo", "-"],
                             input=jpeg, timeout=4)
    if len(pixels) != 57600:
        raise ValueError("Bildgröße")
    values = [pixels[60*320+x] - pixels[115*320+x] for x in range(24, 304, 16)]
    word = int("".join("1" if v > 0 else "0" for v in values), 2)
    if min(map(abs, values)) < 110 or word >> 10 != tag or word % 1024 >= 600:
        raise ValueError("keine passende MP.0-Bildmarke")
    return word % 1024 / 5


def sv(cmd):
    with socket.create_connection(("127.0.0.1", 6419), timeout=4) as sock:
        with sock.makefile("rb") as stream:
            if not stream.readline().startswith(b"220 "):
                raise RuntimeError("SVDRP greeting")
            sock.sendall((cmd+"\r\n").encode())
            lines = []
            for _ in range(8192):
                line = stream.readline(65536)
                if len(line) < 4:
                    break
                lines.append(line[4:].strip())
                if line[3:4] == b" ":
                    return int(line[:3]), lines
            raise RuntimeError("SVDRP unvollständig")


def idle():
    code, lines = sv("LSTT")
    if code == 550 and re.match(rb"No (active )?timers", lines[0]):
        return
    if code != 250:
        raise RuntimeError("Timerstatus unklar")
    for line in lines:
        flags = re.match(rb"\d+\s+(\d+):", line)
        if not flags or int(flags[1]) & 8:
            raise RuntimeError("Aufnahme aktiv oder Timerstatus unklar")


def image():
    code, lines = sv(grab)
    if code != 216:
        raise RuntimeError(f"GRAB {code}")
    return base64.b64decode(b"".join(x for x in lines if re.fullmatch(rb"[A-Za-z0-9+/]+=*", x)),
                            validate=True)


def sample(wait=1.2):
    end = clock()+wait
    while True:
        try:
            t = clock()
            return t, decode(image())
        except (ValueError, RuntimeError, sp.CalledProcessError):
            if clock() >= end:
                raise
            time.sleep(.15)


def key(name):
    if sv("HITK "+name)[0] != 250:
        raise RuntimeError("HITK "+name)


def evaluate(name, elapsed, delta):
    if name == "Pause":
        return abs(delta) <= .21
    if name == "Right":
        return 7 <= delta <= 14
    if name == "Left":
        return -12 <= delta <= -6
    if name == "FastFwd":
        return delta >= 1.4*elapsed and delta >= elapsed+.8
    if name == "FastRew":
        return delta <= -1.0
    return .55*elapsed <= delta <= 1.5*elapsed


def run(path):
    idle()
    image()  # Abort before PLAY if GRAB is unavailable.
    if sv("PLUG vaapivideo PLAY "+str(path))[0] != 900:
        raise RuntimeError("PLAY abgelehnt")
    failed = []
    try:
        sample(9)
        for name in ("Normal", "Pause", "Play", "Right", "Left", "Right",
                     "Right", "FastFwd", "Play", "FastRew", "Play"):
            idle()
            t, p = sample()
            if name != "Normal":
                key(name)
            if name == "Pause":
                time.sleep(.65)
                t, p = sample()
            time.sleep(1.25 if name in ("Right", "Left") else 2.4)
            u, q = sample()
            ok = evaluate(name, u-t, q-p)
            print(f"{name:9} {p:5.1f} -> {q:5.1f} s in {u-t:.2f} s  "
                  f"{'PASS' if ok else 'ABWEICHUNG'}", flush=True)
            if not ok:
                failed.append(name)
                if name in ("Pause", "Play", "Normal"):
                    break
    finally:
        try:
            sample()
        except Exception:
            print("Keine eindeutige Bildmarke. Kein Stop gesendet. TV prüfen.")
        else:
            key("Stop")
            print("Stop gesendet. Ggf. Dateibrowser verlassen.")
    print("MP0_TRANSPORT="+("ABWEICHUNG "+",".join(failed) if failed else "PASS"))
    return int(bool(failed))


def selftest(path):
    for sec in (0, 3, 10, 55, 119):
        jpg = sp.check_output(["ffmpeg", "-v", "error", "-ss", str(sec), "-i",
                               str(path), "-frames:v", "1", "-f", "mjpeg", "-"])
        assert decode(jpg) == sec
    for name, delta in zip(("Normal", "Pause", "Right", "Left", "FastFwd", "FastRew"),
                           (2, 0, 11, -9, 4, -4)):
        assert evaluate(name, 2, delta)
        assert not evaluate(name, 2, 1 if name == "Pause" else 0)
    assert not evaluate("FastFwd", 2, 2)
    print("MP0_SELFTEST=PASS")
    return 0


if __name__ == "__main__":
    if sys.argv[1:] not in (["--selftest"], ["--tv"]):
        sys.exit("Use --selftest or --tv (idle live TV only)")
    try:
        with tempfile.TemporaryDirectory(prefix="MP0-", dir="/var/tmp") as tmp:
            path = Path(tmp)/"transport.mkv"
            fixture(path)
            os.chmod(tmp, 0o755)
            sys.exit(run(path) if sys.argv[1] == "--tv" else selftest(path))
    except (OSError, ValueError, RuntimeError, sp.SubprocessError) as err:
        sys.exit("MP0_TRANSPORT=UNGEPRUEFT "+str(err))
