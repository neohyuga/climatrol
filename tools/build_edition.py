#!/usr/bin/env python3
"""Build the English retranslation (the edition) from source: its ROM and the listing the lifter reads.

ExcalZ's retranslation is a source patch over the disassembly, so the same assembler that rebuilds the
stock ROM (tools/build_disasm.py) builds it, with the repo's own options and script instead of the pinned
stock ones. This game is that with the port's own options (player_options, field_save, bestiary,
field_map) on. The port carries
one difference, from the player's Rev A ROM to this result, written here as build/delta-rt/rt_delta.c.
With the port's options off the source must still give the bytes of PS2_Retranslation_v1.0.6.bps
(1 MiB, CRC-32 "base_crc32"): that is checked, so a wrong submodule or an ungated change stops the build.

    python tools/build_edition.py          # needs rom/climatrol.bin (tools/prepare_rom.py), wine, gcc

Writes rom/climatrol-rt.bin and build/disasm-rt/ps2.lst (paths from game-rt.toml). Then lift it:

    CLIM_EDITION=rt python tools/validate_decoder.py
    CLIM_EDITION=rt python tools/resolve.py
    CLIM_EDITION=rt python tools/emit.py          # -> build/gen-rt; the next cmake run links it

Never commit the ROM or the generated C.
"""
import os
import re
import shutil
import subprocess
import sys
import zlib
from pathlib import Path

os.environ["CLIM_EDITION"] = "rt"
import game  # noqa: E402  (reads game.toml, then game-rt.toml)

ROOT = game.ROOT
STOCK = ROOT / "rom" / "climatrol.bin"
OUT_ROM = game.rel("rom")
OUT_LST = game.rel("listing")
OUT_DELTA = ROOT / "build" / "delta-rt" / "rt_delta.c"


def run(cmd, cwd, env=None, what=""):
    p = subprocess.run(cmd, cwd=cwd, env=env, capture_output=True, text=True, stdin=subprocess.DEVNULL)
    if p.returncode != 0:
        sys.stdout.write(((p.stdout or "") + (p.stderr or ""))[-3000:] + "\n")
        raise SystemExit(f"{what or cmd[0]} failed ({p.returncode})")
    return p


def main() -> int:
    if not STOCK.is_file():
        raise SystemExit("rom/climatrol.bin missing: run tools/prepare_rom.py with your Rev A dump first")
    wine, gcc = shutil.which("wine"), shutil.which("gcc") or shutil.which("cc")
    if not wine or not gcc:
        raise SystemExit("needs wine (AS/win32/asw.exe is a Windows binary) and gcc (compiles AS/ps2p2bin.c)")
    base, _ = assemble(wine, gcc, port_options=0)
    check(base, game.GAME["base_crc32"], "base (port options off; is the submodule the v1.0.6 source?)")
    rom, listing = assemble(wine, gcc, port_options=1)
    check(rom, game.GAME["crc32"], "edition (if the source changed on purpose, update crc32 in game-rt.toml)")
    OUT_ROM.parent.mkdir(parents=True, exist_ok=True)
    OUT_LST.parent.mkdir(parents=True, exist_ok=True)
    OUT_ROM.write_bytes(rom)
    OUT_LST.write_bytes(listing)
    write_delta(rom)
    write_descriptions(rom, listing)
    import gen_map
    gen_map.generate(listing, OUT_DELTA.with_name("rt_map.c"))
    import make_backdrops
    make_backdrops.generate(OUT_DELTA.with_name("rt_backdrop.c"))
    shutil.rmtree(ROOT / "build" / "disasm-rt" / "src", ignore_errors=True)
    print(f"OK: {OUT_ROM.relative_to(ROOT)} {len(rom)} bytes, CRC-32 {zlib.crc32(rom):08X}; "
          f"listing {OUT_LST.relative_to(ROOT)}; {OUT_DELTA.relative_to(ROOT)}")
    return 0


def check(rom, want_hex, what):
    want, got = int(want_hex, 16), zlib.crc32(rom) & 0xFFFFFFFF
    if len(rom) != game.GAME["size"] or got != want:
        raise SystemExit(f"MISMATCH, {what}: {len(rom)} bytes, CRC-32 {got:08X}; expected "
                         f"{game.GAME['size']} bytes, {want:08X}")


def assemble(wine, gcc, port_options):
    """The retranslation with the port's options (player_options, field_save, bestiary, field_map, field_stats, field_music, field_load, scooter_music) on or off: (ROM, listing)."""
    work = ROOT / "build" / "disasm-rt" / "src"
    shutil.rmtree(work, ignore_errors=True)
    shutil.copytree(game.rel("retranslation"), work, ignore=shutil.ignore_patterns(
        ".git", "ps2.p", "ps2.h", "ps2.log", "ps2.lst", "ps2built*.bin", "ps2p2bin"))
    dis = work / game.GAME["disasm"]
    shutil.copyfile(STOCK, dis / "ps2original.bin")       # the diff base some build steps read
    opts = dis / "ps2.options.asm"
    text = opts.read_text(encoding="latin-1")
    for name in ("player_options", "field_save", "bestiary", "field_map", "field_stats", "field_music", "field_load", "scooter_music"):
        text, n = re.subn(rf"(?m)^({name}\s*=\s*)\d", rf"\g<1>{port_options}", text)
        if n != 1:
            raise SystemExit(f"ps2.options.asm has no {name} line")
    opts.write_text(text, encoding="latin-1", newline="\n")

    # script text, the proportional face, the left-hand sprite maps: what tools/sourcebuild.py does before it assembles
    run([sys.executable, "tools/gentext.py"], work, what="gentext")
    run([sys.executable, "-c", "import sys; sys.path[:0]=['tools','tools/md']; "
         "import diafont, mirrormaps; diafont.main(); mirrormaps.main()"], work, what="diafont/mirrormaps")

    for f in ("ps2.log", "ps2.p", "ps2.h", "ps2.lst"):
        (dis / f).unlink(missing_ok=True)
    env = dict(os.environ, AS_MSGPATH=game.GAME["msg_path"], USEANSI="n", WINEDEBUG="-all")
    p = subprocess.run([wine, game.GAME["asw"], "-xx", "-c", "-E", "-A", "-L", game.GAME["entry"]], cwd=dis, env=env,
                       capture_output=True, text=True, errors="replace", stdin=subprocess.DEVNULL)
    if (dis / "ps2.log").exists() or p.returncode != 0:
        log = dis / "ps2.log"
        sys.stdout.write(log.read_text(encoding="latin-1")[:3000] if log.exists() else (p.stdout + p.stderr)[-3000:])
        raise SystemExit("assembler reported errors")
    p2bin = ROOT / "build" / "disasm-rt" / "ps2p2bin"
    if not p2bin.exists():
        run([gcc, "-O2", "-w", "-o", str(p2bin), str(dis / game.GAME["p2bin_source"])], dis, what="compiling p2bin")
    run([str(p2bin), "ps2.p", "ps2built.bin", "ps2.h"], dis, what="p2bin")

    sys.path[:0] = [str(work / "tools"), str(work / "tools" / "md")]
    import expand                                        # the retranslation's own header-checksum fix
    return expand.fix_checksum((dis / "ps2built.bin").read_bytes()), (dis / "ps2.lst").read_bytes()


def write_descriptions(rom, listing):
    import gen_desc
    sys.path[:0] = [str(game.rel("retranslation") / "tools")]
    import ps2text
    gen_desc.generate(rom, listing, game.rel("retranslation") / "work" / "script.json", ps2text.encode_us,
                      OUT_DELTA.with_name("rt_desc.c"))


def write_delta(rom):
    """Rev A -> rom as a BPS in a C file (climatrol/run.c applies it to the player's cartridge)."""
    sys.path[:0] = [str(game.rel("retranslation") / "tools" / "md")]
    import bps
    stock = STOCK.read_bytes()
    delta = bps.create(stock, rom, b"climatrol")
    if bps.apply(delta, stock) != rom:
        raise SystemExit("the delta does not reproduce the edition")
    rows = ",\n".join("    " + ",".join(str(b) for b in delta[i:i + 24]) for i in range(0, len(delta), 24))
    OUT_DELTA.parent.mkdir(parents=True, exist_ok=True)
    OUT_DELTA.write_text("/* Generated by tools/build_edition.py. Never commit. */\n#include \"patch.h\"\n\n"
                         f"const uint8_t clim_edition_delta[] = {{\n{rows}\n}};\n"
                         "const size_t clim_edition_delta_size = sizeof clim_edition_delta;\n")
    print(f"delta: {len(delta)} bytes")


if __name__ == "__main__":
    sys.exit(main())
