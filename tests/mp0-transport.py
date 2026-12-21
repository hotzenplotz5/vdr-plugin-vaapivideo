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
tag = secrets.randbelow(127) + 1
grab = "GRAB .jpg 90 320 180"


def marker(tick):
    import binascii
    crc = binascii.crc_hqx(bytes((tag, tick >> 8, tick & 255)), 0) & 63
    return f"{tag:08b}{tick:010b}{crc:06b}"


def fixture(path):
    # 25 fps, 0.2 s ticks. Two complementary rows protect against unrelated frames.
    cmd = ["ffmpeg", "-v", "error", "-f", "rawvideo", "-pix_fmt", "gray",
           "-s", "320x180", "-r", "25", "-i", "-", "-f", "lavfi", "-i",
           "sine=frequency=440:sample_rate=48000:duration=120", "-af", "volume=0.1",
           "-vf", "scale=960:540:flags=neighbor,setsar=1", "-c:a", "aac", "-c:v", "libx264", "-pix_fmt", "yuv420p", "-threads", "2",
           "-preset", "ultrafast", "-g", "25", "-sc_threshold", "0", str(path)]
    with sp.Popen(cmd, stdin=sp.PIPE) as proc:
        for tick in range(600):
            bits = marker(tick)
            row = b"".join(bytes([235 if bit == "1" else 20])*8 for bit in bits)
            inv = bytes(255-v for v in row)
            top = b"\x60"*64+row+b"\x60"*64
            bottom = b"\x60"*64+inv+b"\x60"*64
            frame = (top*15 + bottom*15)*6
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
    # Measure both ends of the central stripe independently of display zoom.
    from collections import Counter
    patterns = Counter()
    hits = {}
    for y in range(2, 165, 3):
        a = pixels[y*320:(y+1)*320]
        b = pixels[(y+15)*320:(y+16)*320]
        xs = [x for x in range(320) if abs(a[x]-b[x]) >= 75]
        if len(xs) < 90:
            continue
        for left, width in {(64, 192), (xs[0], xs[-1]-xs[0]+1)}:
            diff = [a[x]-b[x] for x in (left+int((i+.5)*width/24) for i in range(24))]
            bits = "".join("1" if v > 0 else "0" for v in diff)
            if bits[0] == "1":
                bits = bits.translate(str.maketrans("01", "10"))
            patterns[(left, width, bits)] += 1
            tick = int(bits[8:18], 2)
            if min(map(abs, diff)) >= 60 and tick < 600 and bits == marker(tick):
                hits.setdefault(tick, set()).add(y)
    hits = {k: v for k, v in hits.items() if len(v) >= 3}
    if len(hits) == 1:
        return next(iter(hits))/5
    raise ValueError(f"Kennung={tag:08b}, Muster(x,Breite,Bits)={patterns.most_common(2)}, Treffer={len(hits)}")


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


def image(request=None):
    code, lines = sv(request or grab)
    if code != 216:
        raise RuntimeError(f"GRAB {code}")
    return base64.b64decode(b"".join(x for x in lines if re.fullmatch(rb"[A-Za-z0-9+/]+=*", x)),
                            validate=True)


def diagnose():
    # Only aggregate measurements leave the process.
    for request in (grab, "GRAB .pnm 90 320 180", "GRAB .jpg 95 640 360"):
        try:
            frame = image(request)
            rgb = sp.check_output(["ffmpeg", "-v", "error", "-i", "pipe:0",
                "-vf", "scale=320:180", "-frames:v", "1", "-f", "rawvideo",
                "-pix_fmt", "rgb24", "-"], input=frame, timeout=4)
            color = sum(abs(r-g)+abs(b-g)>24 for r,g,b in zip(rgb[::3],rgb[1::3],rgb[2::3]))
            v = rgb[1::3]
            core = [y*320+x for y in range(145) for x in range(68,252,4)]
            def match(d):
                return round(100*sum(abs(v[i]-v[i+d*320])>100 for i in core)/len(core))
            print(request, "Farbanteil=%d%%" % (100*color/57600),
                  "Bandkontrast(10,15,20,30)=", [match(d) for d in (10,15,20,30)])
            print("Zeitmarke", decode(frame))
        except Exception as err:
            print(request, str(err)[:200])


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
    since = int(time.time())
    print("MP0 PLAY", path, flush=True)
    if sv("PLUG vaapivideo PLAY "+str(path))[0] != 900:
        raise RuntimeError("PLAY abgelehnt")
    failed = []
    try:
        global grab
        for grab in ("GRAB .jpg 90 320 180", "GRAB .pnm 90 320 180", "GRAB .jpg 95 640 360"):
            try:
                first = sample(8)  # Allow a late OSD timeout across three capture formats.
                print("MP0 START", first[1], grab, flush=True)
                break
            except (ValueError, RuntimeError, sp.CalledProcessError) as err:
                print(grab, err)
        else:
            raise RuntimeError("Kein Messweg erkannt")
        previous = None
        for name in ("Normal", "Pause", "Play", "Right", "Left", "Right",
                     "Right", "FastFwd", "Play", "FastRew", "Play"):
            idle()
            t, p = sample()
            if name != "Normal":
                key(name)
            if name == "Play" and previous in ("FastFwd", "FastRew"):
                # The last GRAB started before HITK. Keep that interval visible.
                time.sleep(1.0)
                v, r = sample()
                print(f"Umschalten {previous} -> Play: {p:.1f} -> {r:.1f} s in {v-t:.2f} s", flush=True)
                t, p = v, r
            if name == "Pause":
                time.sleep(.65)
                t, p = sample()
            time.sleep(1.25 if name in ("Right", "Left") else 2.4)
            u, q = sample()
            ok = evaluate(name, u-t, q-p)
            print(f"{name:9} {p:5.1f} -> {q:5.1f} s in {u-t:.2f} s  "
                  f"{'PASS' if ok else 'ABWEICHUNG'}", flush=True)
            if name == "Play" and previous in ("FastFwd", "FastRew"):
                time.sleep(2.4)
                w, s = sample()
                confirmed = evaluate(name, w-u, s-q)
                print(f"Play 2    {q:5.1f} -> {s:5.1f} s in {w-u:.2f} s  "
                      f"{'PASS' if confirmed else 'ABWEICHUNG'}", flush=True)
                ok = ok and confirmed
            if not ok:
                failed.append(name+" nach "+str(previous))
                if name in ("Pause", "Play", "Normal"):
                    break
            previous = name
    except Exception:
        diagnose()
        try:
            log = sp.check_output(["journalctl", "-u", "vdr", "--since", "@"+str(since),
                                   "--no-pager", "-o", "cat"], text=True, errors="replace", timeout=5)
            events = [line for line in log.splitlines() if re.search(r"vaapivideo.*(opened|fail|error|decoder|EOF|stopped|frame|format|skip)|switching to channel|replay.*thread", line, re.I) and "://" not in line]
            print("\n".join(events[-20:]) or "Kein Dateieintrag im VDR-Journal")
        except (OSError, sp.SubprocessError):
            print("Journal nicht verfügbar")
        raise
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
        masked = sp.check_output(["ffmpeg", "-v", "error", "-i", "pipe:0",
            "-vf", "scale=256:144,pad=320:180:32:18,drawbox=y=88:w=320:h=92:color=black:t=fill",
            "-frames:v", "1", "-f", "mjpeg", "-"], input=jpg)
        assert decode(masked) == sec
        zoom = sp.check_output(["ffmpeg", "-v", "error", "-i", "pipe:0",
            "-vf", "crop=720:480:140:30,scale=320:180",
            "-frames:v", "1", "-f", "mjpeg", "-"], input=jpg)
        assert decode(zoom) == sec
        sides = sp.check_output(["ffmpeg", "-v", "error", "-i", "pipe:0",
            "-vf", "scale=320:180,drawbox=x=26:y=0:w=12:h=80:color=white:t=fill,drawbox=x=290:y=0:w=12:h=80:color=white:t=fill",
            "-frames:v", "1", "-f", "image2pipe", "-vcodec", "ppm", "-"], input=jpg)
        assert decode(sides) == sec

    blank = sp.check_output(["ffmpeg", "-v", "error", "-f", "lavfi", "-i",
                             "color=black:s=320x180", "-frames:v", "1", "-f", "mjpeg", "-"])
    try:
        decode(blank)
    except ValueError:
        pass
    else:
        raise AssertionError("unmarked frame accepted")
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
