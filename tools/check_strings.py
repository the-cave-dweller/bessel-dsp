#!/usr/bin/env python3
"""Checks that every text the program asks for exists.

A key missing from the tables is shown to the user as the key itself. Run
from the root of the repository; exits with 1 when something is missing.
"""
import json
import pathlib
import re
import sys

root = pathlib.Path(__file__).resolve().parent.parent
english = json.loads((root / "data/lang/en.json").read_text(encoding="utf-8"))
own = json.loads((root / "data/lang/own.json").read_text(encoding="utf-8"))

# t("key"), tf("key", ...), and keys passed through a ternary: t(x ? "a" : "b").
call = re.compile(r'\bt[f]?\(\s*([^;]*?)\)', re.S)
literal = re.compile(r'"((?:[a-z][a-z0-9]*_)+[a-z0-9]+|[a-z]+)"')
# Keys kept in tables instead of being written at the call.
table = re.compile(r'"(x_[a-z0-9_]+)"')
themes = re.compile(r'"(theme_[a-z0-9]+)"')

used = {}
for path in sorted((root / "src").rglob("*")):
    if path.suffix not in (".cpp", ".h"):
        continue
    text = path.read_text(encoding="utf-8")
    for match in call.finditer(text):
        for key in literal.findall(match.group(1).split(",")[0] if "?" not in match.group(1) else match.group(1)):
            used.setdefault(key, path.name)
    for key in table.findall(text) + (themes.findall(text) if path.name == "Themes.h" else []):
        used.setdefault(key, path.name)

# The Qt interface asks for its texts as T.key or T["key"].
qml = re.compile(r'\bT(?:\.([a-z][a-z0-9_]*)|\["([a-z][a-z0-9_]*)"\])')
for path in sorted((root / "src/qt").rglob("*.qml")):
    for match in qml.finditer(path.read_text(encoding="utf-8")):
        key = match.group(1) or match.group(2)
        if key in english or key in own["en"] or "_" in key:
            used.setdefault(key, path.name)

missing = []
for key, where in sorted(used.items()):
    if key.startswith("x_"):
        for language in ("en", "es"):
            if key not in own[language]:
                missing.append(f"{key} ({language}, own.json) used in {where}")
    elif key not in english:
        # Short words also match things that are not keys: only report the ones that look like one.
        if "_" in key:
            missing.append(f"{key} (en.json) used in {where}")

unused = sorted(k for k in own["en"] if k not in used)
for line in missing:
    print("missing:", line)
if unused:
    print("not used:", ", ".join(unused))
if set(own["en"]) != set(own["es"]):
    print("own.json: en and es differ:", sorted(set(own["en"]) ^ set(own["es"])))
    sys.exit(1)
print(f"{len(used)} keys used, {len(missing)} missing")
sys.exit(1 if missing else 0)
