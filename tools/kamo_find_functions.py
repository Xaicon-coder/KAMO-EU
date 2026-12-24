#!/usr/bin/env python3
"""Finds game functions that the recompiler missed, by the pointers to them in the ROM.

The recompiler follows calls and jumps. A function the game only reaches through a pointer (a menu's
or an object's next step) is missed unless recomp/game.toml lists it; an online match that gets
there stops. This lists every pointer to code that generated/ does not have; --add writes them to
game.toml. Then recompile (tools/kamo_build.ps1 -Rom <file>) and run it again until it finds none:
new functions can lead to others.

usage: python tools/kamo_find_functions.py <kirby.gba> [--add]
"""
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TABLE = ROOT / "generated/b8kp/generated/dispatch_table.cpp"
CONFIG = ROOT / "recomp/game.toml"
BASE = 0x08000000
CODE = (0x080000C0, 0x08158000)      # the game's code
POINTERS = (0x08270000, 0x083A0000)  # its tables of functions
OBJECTS = (0x08350000, 0x08358000)   # among them, records of numbers with one function each
NOTE = "found by its pointer (tools/kamo_find_functions.py)"


def main():
    args = [a for a in sys.argv[1:] if a != "--add"]
    if len(args) != 1:
        sys.exit(__doc__)
    rom = Path(args[0]).read_bytes()
    if rom[0xAC:0xB0] != b"B8KP":
        sys.exit("not the European ROM (B8KP)")
    words = struct.unpack(f"<{len(rom) // 4}I", rom)
    halfword = lambda address: struct.unpack_from("<H", rom, address - BASE)[0]
    done = {int(a, 16) for a in re.findall(r"^\s*\{0x([0-9A-F]{8})u, 1u,", TABLE.read_text(), re.M)}

    def saves_return(address):  # push {..., lr}
        return halfword(address) >> 8 == 0xB5

    def points_to_code(word):
        return word & 1 and CODE[0] <= word < CODE[1] and (word - 1 in done or saves_return(word - 1))

    def is_pointer(at):
        """Whether the word there is used as an address, and not a number that looks like one."""
        if CODE[0] <= at < CODE[1]:  # a constant of the code: an ldr before it reads it
            return any(halfword(pc) >> 11 == 9 and ((pc + 4) & ~3) + (halfword(pc) & 255) * 4 == at
                       for pc in range(max(CODE[0], at - 1024), at, 2))
        if OBJECTS[0] <= at < OBJECTS[1]:
            return True
        if POINTERS[0] <= at < POINTERS[1]:  # next to other pointers
            i = (at - BASE) // 4
            return any(points_to_code(words[i + d]) for d in (-3, -2, -1, 1, 2, 3))
        return False

    def starts_function(address):  # not empty, nor a branch or the second half of a call
        first = halfword(address)
        return first != 0 and first >> 12 not in (0xE, 0xF)

    missed = sorted({w - 1 for i, w in enumerate(words)
                     if w & 1 and CODE[0] <= w < CODE[1] and w - 1 not in done
                     and starts_function(w - 1) and is_pointer(BASE + i * 4)})
    config = CONFIG.read_bytes().decode()
    listed = {int(a, 16) for a in re.findall(r"^addr\s*=\s*0x([0-9A-Fa-f]+)", config, re.M)}
    new = [a for a in missed if a not in listed]
    print(f"{len(missed)} functions missed, {len(new)} not in game.toml yet")
    if "--add" not in sys.argv:
        for address in new:
            print(f"  0x{address:08X}")
        sys.exit(1 if missed else 0)
    end = "\r\n" if "\r\n" in config else "\n"
    entries = "".join(f'[[extra_func]]{end}addr = 0x{a:08X}{end}mode = "thumb"{end}note = "{NOTE}"{end}{end}' for a in new)
    first = config.index("[[extra_func]]")
    CONFIG.write_bytes((config[:first] + entries + config[first:]).encode())


if __name__ == "__main__":
    main()
