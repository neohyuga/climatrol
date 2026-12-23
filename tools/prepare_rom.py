#!/usr/bin/env python3
"""Turn the user's Phantasy Star II dump into a verified raw ROM.

Accepts a raw dump (.bin/.md/.gen) or an interleaved SMD copier dump (.smd).
Writes rom/climatrol.bin. Refuses anything other than the cartridge named in
game.toml (USA / Europe, Rev A), since every later address depends on it.

    python tools/prepare_rom.py "path/to/your dump.md"
"""
import hashlib
import sys
import zlib
from pathlib import Path

import game

ROOT = game.ROOT
EXPECTED_SIZE = int(game.GAME["size"])
EXPECTED_SHA1 = game.GAME["sha1"]
SMD_HEADER = 512
SMD_BLOCK = 16384


def is_smd(data: bytes) -> bool:
    # SMD = 512-byte header + 16 KB blocks; header bytes 8/9 are $AA $BB
    return (len(data) % SMD_BLOCK == SMD_HEADER
            and len(data) > SMD_HEADER
            and data[8] == 0xAA and data[9] == 0xBB)


def deinterleave_smd(data: bytes) -> bytes:
    """Each 16 KB block holds the odd bytes in its first half, even bytes in its second."""
    body = data[SMD_HEADER:]
    out = bytearray(len(body))
    half = SMD_BLOCK // 2
    for base in range(0, len(body), SMD_BLOCK):
        block = body[base:base + SMD_BLOCK]
        out[base + 1:base + SMD_BLOCK:2] = block[:half]
        out[base:base + SMD_BLOCK:2] = block[half:]
    return bytes(out)


def load_dump(path: Path) -> tuple[bytes, str]:
    data = path.read_bytes()
    kind = "raw"
    if is_smd(data):
        data = deinterleave_smd(data)
        kind = "SMD (de-interleaved)"
    return data, kind


def prepare(path: Path) -> str:
    """Verify `path` and write the raw ROM. Returns its SHA-1 hex digest."""
    data, kind = load_dump(path)
    sha1 = hashlib.sha1(data).hexdigest()
    crc32 = f"{zlib.crc32(data) & 0xFFFFFFFF:08X}"
    if len(data) != EXPECTED_SIZE or sha1 != EXPECTED_SHA1:
        raise SystemExit(
            f"Not {game.GAME['title']} ({game.GAME['product']}).\n"
            f"  format: {kind}, size {len(data)}, sha1 {sha1}, crc32 {crc32}\n"
            f"  wanted: size {EXPECTED_SIZE}, sha1 {EXPECTED_SHA1}, "
            f"crc32 {game.GAME['crc32']}")
    out = game.rel("rom")
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(data)
    print(f"OK: {kind} dump of {game.GAME['title']} verified, "
          f"wrote {out.relative_to(ROOT)} (sha1 {sha1})")
    return sha1


def main() -> int:
    if len(sys.argv) != 2:
        print(__doc__.strip())
        return 2
    prepare(Path(sys.argv[1]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
