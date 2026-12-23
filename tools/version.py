"""Paths and names the analysis tools share, read from game.toml.

Phantasy Star II has one cartridge (USA / Europe Rev A), so there is no version switch:
everything comes from `game.toml` through tools/game.py. The names below are
the ones program.py, resolve.py and emit.py already import.
"""
import game

ROOT = game.ROOT
V = dict(name=game.GAME["title"], revision=1, size=game.GAME["size"],
         sha1=game.GAME["sha1"], prefix=game.GAME["function_prefix"])
NAME = "us"

ROM = game.rel("rom")                          # the verified raw ROM (tools/prepare_rom.py)
LST = game.rel("listing")                      # build/disasm/ps2.lst (tools/build_disasm.py)
DISASM_OUT = LST.parent
ANALYSIS = game.rel("analysis")                # functions and indirect targets (tools/resolve.py)
GEN = game.rel("gen")                          # the C (tools/emit.py)
PREFIX = V["prefix"]                           # generated functions' names: F_xxxxxx
TABLE = game.GAME["function_table"]            # the generated address -> function table
ROM_SIZE = game.GAME["size"]
