#!/usr/bin/env python3
"""Rebuild the Phantasy Star II disassembly and check it against the owner's ROM.

With every engine option at 0 and every translated `en` string set back to its
`us` original, ExcalZ's source assembles to the USA / Europe Rev A cartridge.
This runs that procedure on a copy under build/ (the submodule is not modified),
using the assembler the disassembly was written for, and writes the listing
later stages read.

    python tools/build_disasm.py "path/to/your dump.md"
    python tools/build_disasm.py          # rom/climatrol.bin already prepared

Prints the SHA-1 of the rebuilt image. Exits 0 only when it matches the ROM.
Needs Wine (AS/win32/asw.exe is a 32-bit Windows binary) and gcc (for p2bin).
"""
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import game
import prepare_rom

ROOT = game.ROOT
ROM = game.rel("rom")
LISTING = game.rel("listing")
BUILT = game.rel("built")


def run(cmd, cwd, env=None) -> subprocess.CompletedProcess:
    return subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True)


def fail(msg: str, proc: subprocess.CompletedProcess | None = None) -> None:
    if proc is not None:
        tail = ((proc.stdout or "") + (proc.stderr or ""))[-4000:]
        if tail.strip():
            sys.stdout.write(tail + "\n")
    raise SystemExit(msg)


def copy_sources(dest: Path) -> None:
    src = game.rel("retranslation")
    if not (src / game.GAME["disasm"] / game.GAME["entry"]).is_file():
        raise SystemExit(f"disassembly missing at {src.relative_to(ROOT)}: "
                         "git submodule update --init")
    if dest.exists():
        shutil.rmtree(dest)
    shutil.copytree(src, dest, ignore=shutil.ignore_patterns(
        ".git", "ps2.p", "ps2.h", "ps2.log", "ps2.lst", "ps2built.bin", "ps2p2bin"))


def pin_options(disasm: Path) -> None:
    """checkstock.py: every `name = 1` becomes `name = 0`. Other values stay."""
    path = disasm / game.GAME["options"]
    text = path.read_text(encoding="latin-1")
    pinned, n = re.subn(r"(?m)^(\w+)\s*=\s*1\b", r"\1 = 0", text)
    if n == 0:
        raise SystemExit(f"{path.name} has no `name = 1` lines to pin; "
                         "the stock build would not be the ROM this tool checks")
    path.write_text(pinned, encoding="latin-1", newline="\n")
    print(f"pinned {n} options to 0")


def stock_text(copy: Path) -> None:
    """checkstock.py: regenerate the script with every `en` equal to its `us`."""
    work = copy / "work"
    with tempfile.TemporaryDirectory(prefix="climatrol-stock-") as tmp:
        paths = {}
        for name in ("dialogue", "script"):
            doc = json.loads((work / f"{name}.json").read_text(encoding="utf-8"))
            runs = (doc["entries"] if name == "dialogue"
                    else [row for seg in doc["segments"].values() for row in seg["runs"]])
            for row in runs:
                row["en"] = row["us"]
            out = Path(tmp) / f"{name}.json"
            out.write_text(json.dumps(doc, ensure_ascii=False), encoding="utf-8")
            paths[name] = out
        proc = run([sys.executable, str(copy / "tools" / "gentext.py"), "--all",
                    "--dialogue=" + str(paths["dialogue"]),
                    "--script=" + str(paths["script"])], copy)
    if proc.returncode != 0:
        fail("gentext failed", proc)
    note = (proc.stdout or "").strip().splitlines()
    if note:
        print(note[-1])


def assemble(disasm: Path) -> None:
    wine = shutil.which("wine")
    if not wine:
        raise SystemExit("wine is not on PATH. The disassembly matches Macro Assembler "
                         "AS 1.42 Beta build 89 (AS/win32/asw.exe), and asl 1.42 build 212 "
                         "does not (it places PCMDrums at $BDB8A instead of $BDC2A).")
    gcc = shutil.which("gcc") or shutil.which("cc")
    if not gcc:
        raise SystemExit("gcc is not on PATH; it compiles AS/ps2p2bin.c")

    for name in ("ps2.log", "ps2.p", "ps2.h", "ps2.lst"):
        (disasm / name).unlink(missing_ok=True)
    asw = disasm / game.GAME["asw"]
    env = dict(os.environ)
    env["AS_MSGPATH"] = str(disasm / game.GAME["msg_path"])
    env["USEANSI"] = "n"
    env["WINEDEBUG"] = "-all"
    proc = run([wine, str(asw), "-xx", "-c", "-E", "-A", "-L", game.GAME["entry"]], disasm, env)
    log = disasm / "ps2.log"
    if log.exists():
        sys.stdout.write(log.read_text(encoding="latin-1", errors="replace")[:4000])
        raise SystemExit("assembler reported errors (ps2.log)")
    if proc.returncode != 0 or not (disasm / "ps2.p").is_file():
        fail(f"asw failed ({proc.returncode})", proc)

    p2bin = BUILT.parent / "ps2p2bin"
    p2bin.parent.mkdir(parents=True, exist_ok=True)
    if not p2bin.exists():
        comp = run([gcc, "-O2", "-w", "-o", str(p2bin), str(disasm / game.GAME["p2bin_source"])], disasm)
        if comp.returncode != 0:
            fail("compiling ps2p2bin failed", comp)
    built_here = disasm / "ps2built.bin"
    proc = run([str(p2bin), "ps2.p", str(built_here), "ps2.h"], disasm)
    if proc.returncode != 0 or not built_here.is_file():
        fail("p2bin failed", proc)
    BUILT.write_bytes(built_here.read_bytes())
    shutil.move(str(disasm / "ps2.lst"), LISTING)


def main() -> int:
    if len(sys.argv) == 2:
        prepare_rom.prepare(Path(sys.argv[1]))
    elif len(sys.argv) != 1:
        print(__doc__.strip())
        return 2
    if not ROM.is_file():
        raise SystemExit(f"{ROM.relative_to(ROOT)} missing: "
                         "pass your dump, or run tools/prepare_rom.py first")

    work = ROOT / "build" / "disasm" / "src"
    copy_sources(work)
    disasm = work / game.GAME["disasm"]
    pin_options(disasm)
    stock_text(work)
    LISTING.parent.mkdir(parents=True, exist_ok=True)
    assemble(disasm)
    shutil.rmtree(work, ignore_errors=True)

    got = hashlib.sha1(BUILT.read_bytes()).hexdigest()
    want = hashlib.sha1(ROM.read_bytes()).hexdigest()
    if got != want:
        print(f"MISMATCH: built {got}, rom {want}")
        return 1
    print(f"OK: byte-identical ({got}); listing at {LISTING.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
