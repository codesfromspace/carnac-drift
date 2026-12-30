#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The built package on an emulated FM-1 (github.com/joakimeriksson/fm1-emu), with the stock flash chip and the newer
UC25HQ80: it boots, takes all three wave images over USB, keeps them and a saved performance through a power cycle, and
plays. An emulator is not the instrument: flash timing and the sound itself are not tested here.
  device_check.py PACKAGE.fwsc FM1-LIVE [OUTDIR]"""
import os, re, shutil, struct, subprocess, sys
from pathlib import Path
REPO = Path(__file__).resolve().parents[1]
pkg, live = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
out = Path(sys.argv[3] if len(sys.argv) > 3 else "build/device").resolve()
IMG = ["pcm_area0.bin", "pcm_area1.bin", "foundations_bank.bin"]
bad = 0

def check(ok, what):
    global bad
    bad += not ok
    print(("  ok    " if ok else "  FAIL  ") + what, flush=True)

def run(d, chip, ms, keys="", send=(), lcd=True, film=()):
    (d / "work").mkdir(parents=True, exist_ok=True)
    (d / "send.txt").write_text(";".join(f"{t}:{bytes(m).hex()}" for t, m in send))
    env = dict(os.environ, FM1_BENCH_KEYS=keys)
    if film:
        env["FM1_LCD_TIMED"] = "1"
    if send:
        env["FM1_USB_SEND"] = "@" + str(d / "send.txt")
    r = subprocess.run([str(live), "--fwsc", str(pkg), "--flash-chip", chip, *(["--usb"] if send else []), "--flash",
                        str(d / "flash.bin"), *(["--lcd-only"] if lcd else []), "--shot", str(ms), *film],
                       cwd=d, env=env, capture_output=True, text=True, timeout=900)
    t = r.stdout + r.stderr
    if r.returncode or "halt:" in t:
        print(t[-1500:])
        check(False, "the emulator stopped")
    return t

ed = lambda cmd, *a: [0xF0, 0x7D, 0x46, 0x4C, cmd, *a, 0xF7]
def pack(b):
    o = []
    for i in range(0, len(b), 7):
        g = b[i:i + 7]
        o += [sum((x >> 7) << j for j, x in enumerate(g)), *(x & 127 for x in g)]
    return o

def upload(area):
    """an image's frames, blind (the emulator's USB script can't wait for an answer, as the installers do), each write
    twice: the emulated USB loses a frame now and then, and the firmware refuses a repeat without harm (rc 3, order)"""
    img = (REPO / "src/dsp" / IMG[area]).read_bytes()
    t, s = 4500, [(4500, ed(100, area))]
    t += 700
    for off in range(32, len(img), 256):
        w = ed(101, off & 127, off >> 7 & 127, off >> 14, *pack(img[off:off + 256]))
        s += [(t, w), (t + 75, w)]
        t += 150
    s += [(t, ed(102, *pack(img[:32]))), (t + 100, ed(102, *pack(img[:32]))), (t + 300, ed(104, area))]
    return s, t + 700, struct.unpack_from("<I", img, 28)[0]

def held(log):
    r = {}
    for m in re.finditer(r"usb in:\s+f0 7d 46 4c 68 ((?:[0-9a-f]{2} )+)f7", log):
        b = [int(x, 16) for x in m[1].split()]
        r[b[0]] = sum(v << 7 * i for i, v in enumerate(b[2:7])) & 0xFFFFFFFF if b[1] else None
    return r

for chip in ("p25q80", "uc25hq80"):
    d = out / chip
    shutil.rmtree(d, ignore_errors=True)
    print(chip, flush=True)
    want = {}
    for a in range(3):
        s, ms, want[a] = upload(a)
        got = held(run(d, chip, ms, send=s)).get(a)
        check(got == want[a], f"wave image {a} written over USB")
    ask = [(4500 + 40 * a, ed(104, a)) for a in range(3)]
    # save the performance over slot 0: SAVE, SAVE (OVERWRITE?), YES, SAVE
    t = run(d, chip, 9500, "4000:SAVE,4150:SAVE^,5500:SAVE,5650:SAVE^,6500:e1:+1,7300:SAVE,7450:SAVE^")
    n = int(re.search(r"flash: (\d+) erases", t)[1])
    check(n > 0, f"SAVE writes to flash ({n} operations)")
    shutil.copy(d / "work/lcd.ppm", d / "saved.ppm")
    before = (d / "flash.bin").read_bytes()
    t = run(d, chip, 6000, send=ask)
    check(held(t) == want, "the three wave images are held after a power cycle")
    check(before == (d / "flash.bin").read_bytes(), "the flash is unchanged by the power cycle")
    t = run(d, chip, 6800, "4000:pot:1023,5000:C3,5000:G3")
    p = int(re.search(r"last 0\.5 s: (\d+)", t)[1])
    check(p > 200, f"it plays (peak {p})")
    # HOME + PLAY holds: seconds after the keys it still sounds, where without it the note has died away
    notes = "4000:pot:1023,5000:C3,5000:G3,6000:C3^,6000:G3^"
    lev = [int(re.search(r"last 0\.5 s: (\d+)", run(d, chip, 13000, k + notes))[1])
           for k in ("", "4000:HOME,4200:PLAY,4400:PLAY^,4600:HOME^,")]
    check(lev[1] > 200 and lev[1] > 3 * lev[0], f"HOLD: 7 s after the keys peak {lev[1]}, without it {lev[0]}")
    # HOME held 2 s on each page while it plays: the strip stays whole in every frame (it flickered in 0.1)
    keys, t = "3000:PLAY,3100:PLAY^", 4000
    pages = ("HOME", "FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "ARP", "SEQ")
    for b in pages:
        keys += f",{t}:{b},{t + 100}:{b}^,{t + 500}:HOME,{t + 700}:OCT+,{t + 800}:OCT+^,{t + 2500}:HOME^"
        t += 3000
    film = d / "film"
    film.mkdir(exist_ok=True)
    run(d, chip, t, keys, film=("--record", str(film)))
    strip = lambda ms: (film / f"{ms // 16:06d}.ppm").read_bytes()[-240 * 74 * 3:]
    torn = [b for i, b in enumerate(pages) if len({strip(ms) for ms in range(5300 + 3000 * i, 6300 + 3000 * i, 16)}) > 1]
    check(not torn, "HOME held: the strip stands still on every page" + (f" but {', '.join(torn)}" if torn else ""))
    shutil.rmtree(film)
    run(d, chip, 1200)
    shutil.copy(d / "work/lcd.ppm", d / "splash.ppm")
print("device_check:", "FAILED" if bad else "all passed")
sys.exit(bad != 0)
