#!/usr/bin/env python3
"""Checks KAMO's own data without a ROM: every menu text has its Italian translation, and
recomplauncher.json only sets kamo.ini keys that KAMO reads."""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "recomp" / "src"
STRING = r'"(?:[^"\\]|\\.)*"'
TEXT = rf"{STRING}(?:\s*{STRING})*"


def text(literals):
    """The text of adjacent C++ string literals, as written in the source."""
    return "".join(part[1:-1] for part in re.findall(STRING, literals))


def main():
    errors = []
    italian = {text(m[1]) for m in re.finditer(rf"\{{({STRING}),\s*{STRING}\}}",
                                               (SRC / "kamo_language.cpp").read_text("utf-8"))}
    menu = (SRC / "kamo_frontend.cpp").read_text("utf-8")
    game_menu = (SRC / "kamo_game_menu.cpp").read_text("utf-8")
    table = game_menu[:game_menu.index("void menu_changed")]
    # T("Spanish", "English") in KAMO's menu; {"English", "Spanish"} pairs in the in-game menu.
    used = {text(m[2]) for m in re.finditer(rf"\bT\(\s*({TEXT}),\s*({TEXT})\)", menu)}
    used |= {text(m[1]) for m in re.finditer(rf"\{{({TEXT}),\s*({TEXT})\}}", table)}
    if len(used) < 100:
        errors.append(f"only {len(used)} texts found: has the source changed shape?")
    errors += [f"no Italian text for: {t}" for t in sorted(used - italian)]

    keys = set(re.findall(r'key == "(\w+)"', (SRC / "kamo_settings.cpp").read_text("utf-8")))
    manifest = json.loads((ROOT / "recomp/package/recomplauncher.json").read_text("utf-8"))
    for config in manifest["config"]:
        if any(f["path"].endswith("/kamo.ini") for f in config["file"]):
            errors += [f"recomplauncher.json sets {name}, which kamo.ini does not have"
                       for name in config["ensure"] if name.removeprefix("[kamo]/") not in keys]

    for e in errors:
        print(e, file=sys.stderr)
    print(f"{len(used)} texts, {len(errors)} problems")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
