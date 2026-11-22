#!/usr/bin/env python3

# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Denali contributors

"""Generate the browser preset catalogue from the repository's JSON models."""

import json
from pathlib import Path
import sys


def display_name(stored_name):
    parts = stored_name.split("_")
    if len(parts) < 3:
        return stored_name.replace("_", "-")
    return f"{parts[0]}-{parts[1]}/{'-'.join(parts[2:])}"


def main():
    if len(sys.argv) != 3:
        raise SystemExit("usage: generate_presets.py MODEL_DIR OUTPUT_JS")
    model_dir = Path(sys.argv[1])
    output = Path(sys.argv[2])
    presets = {}

    for path in model_dir.glob("*.json"):
        model = json.loads(path.read_text(encoding="utf-8"))
        width = int(model["width"])
        if not 1 <= width <= 128:
            raise ValueError(f"{path}: unsupported width {width}")
        digits = (width + 3) // 4
        entry = {
            "width": width,
            "poly": model["poly"].removeprefix("0x").upper().zfill(digits),
            "init": model["init"].removeprefix("0x").upper().zfill(digits),
            "xorout": model["xorout"].removeprefix("0x").upper().zfill(digits),
            "refin": bool(model["refin"]),
            "refout": bool(model["refout"]),
        }
        presets[display_name(model["name"])] = entry

    presets = dict(sorted(presets.items(), key=lambda item: (item[1]["width"], item[0])))
    text = "// Generated from models/*.json by web/generate_presets.py.\n"
    text += "'use strict';\nvar DenaliCrcPresets = Object.freeze("
    text += json.dumps(presets, indent=2, ensure_ascii=True)
    text += ");\n"
    output.write_text(text, encoding="utf-8")
    print(f"Generated {len(presets)} CRC presets in {output}")


if __name__ == "__main__":
    main()
