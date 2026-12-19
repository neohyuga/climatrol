"""The one place the stock-rebuild tools read game-specific paths and hashes.

`game.toml` at the repository root is the file. Later pipeline stages still
carry their own Phantasy Star IV paths; this module does not change them.
"""
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GAME = tomllib.loads((ROOT / "game.toml").read_text(encoding="utf-8"))


def rel(key: str) -> Path:
    """A path from game.toml, relative to the repository root."""
    return ROOT / GAME[key]
