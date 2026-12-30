# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# test_keyboard.py <atarist-ikbdlog> <work folder>: what the ST's keyboard
# processor sends. The ST has a ROM of this test's own (no TOS is needed): it
# sends commands at set times and reads the keyboard's port all the time.
import re
import shutil
import struct
import subprocess
import sys
from pathlib import Path

APP, WORK = Path(sys.argv[1]), Path(sys.argv[2])
BASE, SIZE = 0xFC0000, 192 * 1024


def rom(steps):
    """steps: (ms to wait, the bytes to send then)"""
    code = bytes.fromhex("11fc0003fc00" "11fc0016fc00")  # the ACIA: reset, 7812 baud without interrupts
    for ms, send in steps + [(10_000_000, b"")]:
        # move.l #n,d0; again: move.b $fffffc02.w,d1; subq.l #1,d0; bne again (40 cycles of 8 MHz, as measured)
        code += b"\x20\x3c" + struct.pack(">I", ms * 8000 // 40) + bytes.fromhex("1238fc02" "5380" "66f8")
        for byte in send:
            code += b"\x11\xfc" + struct.pack(">H", byte) + b"\xfc\x02"  # move.b #byte,$fffffc02.w
    head = struct.pack(">HHIII", 0x602E, 0x0102, BASE + 0x30, BASE, BASE + 0x30)
    head = head.ljust(0x1C, b"\0") + struct.pack(">H", 3 << 1 | 1)
    return (head.ljust(0x30, b"\0") + code).ljust(SIZE, b"\0")


def run(name, steps, script):
    """The bytes that the ST got, without a clock"""
    card = WORK / name
    shutil.rmtree(card, ignore_errors=True)
    (card / "atarist").mkdir(parents=True)
    (card / "atarist/tos.img").write_bytes(rom(steps))
    (card / "blank.st").write_bytes(bytes(737280))
    (card / "atarist/settings.txt").write_text(f"game={card}/blank.st\n")
    (card / "script.txt").write_text(script)
    done = subprocess.run([APP, card, card / "script.txt"], capture_output=True, text=True, errors="replace", timeout=120)
    if done.returncode != 0:
        print(done.stdout[-2000:], done.stderr[-2000:])
        raise SystemExit(f"FAIL {name}: the app ended with {done.returncode}")
    return [int(b, 16) for b in re.findall(r"IKBD -> \$([0-9A-F]{2})", done.stdout)]


START = "300 key enter\n"
SPACE = [0x39, 0xB9]
LEFT, STILL = [0xFF, 0x04], [0xFF, 0x00]
CASES = [
    # A stick that is held for a second is two packets, and nobody else speaks
    ("changes", [], START + "2000 down left\n3000 up left\n3500 key spacem\n4500 end\n", LEFT + STILL + SPACE),
    # The program pauses the output and never says "resume", only "mouse off"
    ("pause", [(1500, b"\x13"), (1500, b"\x12")], START + "2500 key spacem\n4500 key spacem\n5500 end\n", SPACE + SPACE),
    # ... and as long as it says nothing, nothing comes
    ("paused", [(1500, b"\x13")], START + "2500 key spacem\n4500 key spacem\n5500 end\n", []),
    # "Report joystick events" and a reset while the stick is held: it is said again
    ("events", [(3000, b"\x14")], START + "2000 down left\n5000 up left\n6000 end\n", LEFT + LEFT + STILL),
    ("reset", [(3000, b"\x80\x01")], START + "2000 down left\n5000 up left\n6000 end\n", LEFT + [0xF1] + LEFT + STILL),
    # ... and while it is not held there is nothing to say
    ("silent", [(1500, b"\x14"), (500, b"\x80\x01")], START + "5000 end\n", [0xF1]),
    # The program asks by itself: only the answer comes, with the stick's state
    ("asks", [(1000, b"\x15"), (2000, b"\x16"), (2000, b"\x16")], START + "2000 down left\n4300 up left\n7000 end\n",
     [0xFD, 0x00, 0x04, 0xFD, 0x00, 0x00]),
    # The menu lets go of the stick. A gamepad that still holds it afterwards counts
    ("menu", [], START + "2000 pad l\n3000 power\n4000 key esc\n6000 pad -\n7000 padout\n8000 end\n",
     LEFT + STILL + LEFT + STILL),
]
bad = 0
for name, steps, script, want in CASES:
    got = run(name, steps, script)
    if got != want:
        bad += 1
        text = " ".join(f"{b:02X}" for b in got[:40]) + (" ..." if len(got) > 40 else "")
        print(f"FAIL {name}: {len(got)} bytes: {text or 'none'}; not {' '.join(f'{b:02X}' for b in want) or 'none'}")
print(f"keyboard: {len(CASES) - bad} of {len(CASES)} checks passed")
sys.exit(bad != 0)
