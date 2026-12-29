#!/usr/bin/env python3
"""Checks KAMO's own data without a ROM: every text of the menu, the in-game menu and the installer
is there in every language and can be drawn, and recomplauncher.json only sets kamo.ini keys that
KAMO reads."""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "recomp" / "src"
STRING = r'"(?:[^"\\]|\\.)*"'
TEXT = rf"{STRING}(?:\s*{STRING})*"

# The languages with a table keyed by the English text; Spanish sits next to the English in the code.
TABLES = {
    "Italian": "kamo_language.cpp",
    "French": "kamo_language_fr.cpp",
    "German": "kamo_language_de.cpp",
}
# Lists in kamo_frontend.cpp whose rows end in the Spanish and the English text: T(row.es, row.en).
MENU_LISTS = ("kColorChoices", "kImageFilters", "kLevelNames", "kGpus", "shortcuts")
SAME_EVERYWHERE = re.compile(r"HQ[234]x")


def text(literals):
    """The text of adjacent C++ string literals, as written in the source."""
    return "".join(part[1:-1] for part in re.findall(STRING, literals))


def used_texts():
    """The English texts KAMO shows."""
    menu = (SRC / "kamo_frontend.cpp").read_text("utf-8")
    game_menu = (SRC / "kamo_game_menu.cpp").read_text("utf-8")
    table = game_menu[:game_menu.index("void menu_changed")]
    # T("Spanish", "English") in KAMO's menu; {"English", "Spanish"} pairs in the in-game menu.
    used = {text(m[2]) for m in re.finditer(rf"\bT\(\s*({TEXT}),\s*({TEXT})\)", menu)}
    used |= {text(m[1]) for m in re.finditer(rf"\{{({TEXT}),\s*({TEXT})\}}", table)}
    for name in MENU_LISTS:
        start = menu.index(f"{name}[] = {{")
        rows = menu[start:menu.index("};", start)]
        used |= {re.findall(STRING, row)[-1][1:-1] for row in re.findall(rf'\{{(?:[^{{}}"]|{STRING})+\}}', rows)}
    return {t for t in used if t and not SAME_EVERYWHERE.fullmatch(t)}


def formats(t):
    return re.findall(r"%[a-z]", t.replace("%%", ""))


def edges(t):
    """The spaces a fragment starts and ends with: KAMO joins it to other text."""
    return t[:len(t) - len(t.lstrip(" "))], t[len(t.rstrip(" ")):]


def check_language(language, path, used):
    if not path.is_file():
        return [f"{language}: {path.name} is missing"]
    pairs = [(text(m[1]), text(m[2])) for m in re.finditer(rf"\{{({TEXT}),\s*({TEXT})\}}", path.read_text("utf-8"))]
    table = dict(pairs)
    errors = [f"{language}: no text for: {t}" for t in sorted(used - table.keys())]
    errors += [f"{language}: KAMO does not show this text any more: {t}" for t in sorted(table.keys() - used)]
    if len(pairs) != len(table):
        errors.append(f"{language}: a text is listed twice")
    for english, translated in table.items():
        if formats(english) != formats(translated):
            errors.append(f"{language}: other %-formats than in: {english}")
        if edges(english) != edges(translated):
            errors.append(f"{language}: other spaces at the start or end than in: {english}")
        # The menus' fonts are loaded with Dear ImGui's default range: Latin-1.
        outside = sorted({c for c in translated if not " " <= c <= "\u00ff"})
        if outside:
            errors.append(f"{language}: the menu cannot draw {' '.join(outside)} in: {translated}")
    return errors


def check_installer():
    script = (ROOT / "recomp/package/kamo-setup.iss").read_text("utf-8")
    messages = {m[1]: {} for m in re.finditer(r'^Name: "(\w+)"; MessagesFile:', script, re.M)}
    errors = [f"installer: no {code}" for code in ("en", "es", "it", "fr", "de") if code not in messages]
    for m in re.finditer(r"^(\w\w)\.(\w+)=(.*)$", script, re.M):
        messages.setdefault(m[1], {})[m[2]] = m[3]
    english = messages["en"]
    for code, own in messages.items():
        errors += [f"installer: {code} has no {key}" for key in english if key not in own]
        errors += [f"installer: {code}.{key} has other %-codes than en.{key}" for key in own
                   if key in english and re.findall(r"%\w", own[key]) != re.findall(r"%\w", english[key])]
    return errors


def check_manifest():
    keys = set(re.findall(r'key == "(\w+)"', (SRC / "kamo_settings.cpp").read_text("utf-8")))
    manifest = json.loads((ROOT / "recomp/package/recomplauncher.json").read_text("utf-8"))
    names = []
    for config in manifest["config"]:
        if any(f["path"].endswith("/kamo.ini") for f in config["file"]):
            names += config["ensure"]
    for setting in manifest.get("settings", []):
        names += setting.get("defaults", {})
        names += [name for choice in setting.get("choices", []) for name in choice["set"]]
        names += [setting["slider"]["key"]] if "slider" in setting else []
    # RecompLauncher's form is section/key. With "[kamo]/key" it never finds the line, and appends
    # one on every start that replaces the player's.
    return [f"recomplauncher.json sets {name}: not kamo/<a key of kamo.ini>" for name in sorted(set(names))
            if not name.startswith("kamo/") or name.removeprefix("kamo/") not in keys]


def main():
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(encoding="utf-8")
    errors = []
    used = used_texts()
    if len(used) < 100:
        errors.append(f"only {len(used)} texts found: has the source changed shape?")
    for language, name in TABLES.items():
        errors += check_language(language, SRC / name, used)
    errors += check_installer()
    errors += check_manifest()

    for e in errors:
        print(e, file=sys.stderr)
    print(f"{len(used)} texts in {len(TABLES) + 2} languages, {len(errors)} problems")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
