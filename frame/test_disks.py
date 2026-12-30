#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Makes zips and disk images and checks what frame/zip.c and frame/disks.c make
# of them, against Python's own zlib.   python3 -I test_disks.py build/test_disks
import io, os, pathlib, random, subprocess, sys, tempfile, zipfile, zlib

tool = os.path.abspath(sys.argv[1])
rnd = random.Random(1)
count = 0


def run(*args):
    r = subprocess.run([tool, *map(str, args)], capture_output=True, text=True, timeout=300)
    if r.returncode != 0:
        sys.exit(f"FAILED {args}: {r.stderr[-2000:]}")
    return r.stdout.splitlines()


def check(what, got, want):
    global count
    count += 1
    if got != want:
        sys.exit(f"FAILED {what}:\n  got  {got}\n  want {want}")


def data(kind, size):
    if kind == "noise":
        return rnd.randbytes(size)
    if kind == "empty":
        return bytes(size)
    words = [rnd.randbytes(rnd.randint(1, 40)) for _ in range(200)]
    out = b""
    while len(out) < size:
        out += rnd.choice(words) * rnd.randint(1, 4)
    return out[:size]


def msa(raw, spt, sides, tracks):
    out = bytearray(b"\x0e\x0f" + spt.to_bytes(2, "big") + (sides - 1).to_bytes(2, "big") + b"\0\0"
                    + (tracks - 1).to_bytes(2, "big"))
    n = spt * 512
    for t in range(tracks * sides):
        track, packed, i = raw[t * n:t * n + n], bytearray(), 0
        while i < n:
            run_ = 1
            while i + run_ < n and track[i + run_] == track[i]:
                run_ += 1
            if run_ >= 4 or track[i] == 0xE5:
                packed += bytes([0xE5, track[i]]) + run_.to_bytes(2, "big")
            else:
                packed += track[i:i + run_]
            i += run_
        if len(packed) >= n:
            packed = track
        out += len(packed).to_bytes(2, "big") + packed
    return bytes(out)


with tempfile.TemporaryDirectory() as d:
    d = pathlib.Path(d)
    # Every way that deflate packs, and stored
    for level in (0, 1, 6, 9):
        for kind in ("noise", "empty", "words"):
            for size in (1, 511, 65536, 737280):
                body = data(kind, size)
                method = zipfile.ZIP_DEFLATED if level else zipfile.ZIP_STORED
                with zipfile.ZipFile(d / "a.zip", "w", method, compresslevel=level or None) as z:
                    z.writestr("folder/x.st", body)
                    z.comment = b"PK comment" * rnd.randint(0, 3)
                got = run("list", d / "a.zip")
                check(f"zip {level} {kind} {size}", got, ["1", f"x.st {size} {zlib.crc32(body):08x} ok"])

    # Two disks, each in a zip of its own, in one zip; the order is by number
    disks = [data("words", 368640) for _ in range(3)]
    with zipfile.ZipFile(d / "Game (1990).zip", "w", zipfile.ZIP_DEFLATED) as outer:
        for n in (3, 1, 2):
            inner = io.BytesIO()
            with zipfile.ZipFile(inner, "w", zipfile.ZIP_DEFLATED) as z:
                z.writestr("readme.txt", "hello")
                z.writestr(f"Game (Disk {n} of 3).st", disks[n - 1])
            outer.writestr(f"d{n}.zip", inner.getvalue())
    work = d / "work"
    work.mkdir()
    got = run("copy", d / "Game (1990).zip", work)
    check("zip in zip, title", got[0], "Game (1990)|3|0")
    for n in range(3):
        name, copy, ok = got[n + 1].split("|")
        check("zip in zip, name", (name, ok), (f"Game (Disk {n + 1} of 3).st", "ok"))
        check("zip in zip, bytes", pathlib.Path(copy).read_bytes() == disks[n], True)

    # Files beside each other: the set, and nothing that only looks like it
    side = d / "files"
    side.mkdir()
    for name in ("Elite.st", "Epic Disk 1.st", "Epic Disk 2.st", "Epic Disk 10.st", "Epic II Disk 2.st", "Rick_disk_a.msa",
                 "Two Disks (Disk 1 of 2).st", "Two Disks (Disk 2 of 2).st",
                 "Rick_disk_b.msa", ".Epic Disk 3.st", "Diskette.st", "Sidewinder 2.st"):
        raw = data("words", 368640)
        (side / name).write_bytes(msa(raw, 9, 1, 80) if name.endswith("msa") else raw)
    check("set of 3", run("set", side / "Epic Disk 2.st"),
          ["Epic|3|1", "Epic Disk 1.st||ok", "Epic Disk 2.st||ok", "Epic Disk 10.st||ok"])
    check("set by letter", run("set", side / "Rick_disk_a.msa")[0], "Rick|2|0")
    check("the word disks", run("set", side / "Two Disks (Disk 2 of 2).st")[0], "Two Disks|2|1")
    check("alone", run("set", side / "Elite.st")[0], "Elite|1|0")
    check("no number", run("set", side / "Diskette.st")[0], "Diskette|1|0")
    check("side of a word", run("set", side / "Sidewinder 2.st")[0], "Sidewinder 2|1|0")

    # MSA
    for spt, sides, tracks in ((9, 2, 80), (10, 1, 82), (11, 2, 81)):
        raw = data("words", spt * 512 * sides * tracks // 2) + bytes(spt * 512 * sides * tracks - spt * 512 * sides * tracks // 2)
        (d / f"m{spt}.msa").write_bytes(msa(raw, spt, sides, tracks))
        got = run("copy", d / f"m{spt}.msa", work)
        check("msa", pathlib.Path(got[1].split("|")[1]).read_bytes() == raw, True)

    # A copy that is there is kept: it has what the ST saved
    copy = pathlib.Path(run("copy", side / "Elite.st", work)[1].split("|")[1])
    copy.write_bytes(b"saved" + copy.read_bytes()[5:])
    run("copy", side / "Elite.st", work)
    check("copy kept", copy.read_bytes()[:5], b"saved")

    # What is no disk
    (d / "no.zip").write_bytes(b"PK" + bytes(100))
    check("no zip", run("set", d / "no.zip"), ["no: This is not a zip file, or it is damaged"])
    with zipfile.ZipFile(d / "txt.zip", "w") as z:
        z.writestr("a.txt", "x")
    check("no disk in it", run("set", d / "txt.zip"), ["no: There is no .st, .msa or .stx disk in this zip"])
    (d / "bad.msa").write_bytes(b"\x0e\x0f\0\x09\0\x01\0\0\0\x4f\x01")
    check("bad msa", run("copy", d / "bad.msa", work)[1].split("|")[2], "This .msa disk is damaged")

    # Damaged input must not crash (the tool has the address and undefined
    # behaviour checks of the compiler in it)
    with zipfile.ZipFile(d / "h.zip", "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("a.st", data("words", 3000))
        z.writestr("b.st", data("noise", 500))
        inner = io.BytesIO()
        with zipfile.ZipFile(inner, "w", zipfile.ZIP_DEFLATED) as y:
            y.writestr("c.st", data("words", 2000))
        z.writestr("c.zip", inner.getvalue())
    (d / "h.msa").write_bytes(msa(data("words", 2 * 512 * 9), 9, 1, 2))
    for f in ("h.zip", "h.msa"):
        for seed in (1, 2):
            print(" ", f, run("harm", d / f, seed)[-1])
            count += 1
print(f"{count} checks passed")
