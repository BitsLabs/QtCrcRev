#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 BitsLabs LLC
# SPDX-License-Identifier: AGPL-3.0-or-later

"""Package only the source needed to rebuild the web tools, without Git metadata."""

from pathlib import Path
from shutil import copyfile
from zipfile import ZIP_DEFLATED, ZipFile

root = Path(__file__).resolve().parents[1]
archive = root / "web/static/source.zip"
sources = [
    "COPYING", "generate_presets.py", "models/REUSE.toml",
    "src/crc_reveng.cpp", "src/crc_reveng.h",
    "web/README.md", "web/build.sh", "web/package_source.py", "web/crc-worker.js",
    "web/wasm/crc_wasm.cpp", "web/tests/native_test.cpp", "web/static/index.html",
    "web/wordpress/qtcrcrev/index.php", "web/wordpress/qtcrcrev/qtcrcrev.php",
    "web/wordpress/qtcrcrev/shortcode.php", "web/wordpress/qtcrcrev/readme.txt",
]
for folder in ("web/static", "web/wordpress/qtcrcrev"):
    sources.extend(f"{folder}/{name}" for name in (".htaccess", "assets/app.js", "assets/app.css"))

with ZipFile(archive, "w", ZIP_DEFLATED) as output:
    for name in sources:
        output.write(root / name, name)
    for path in sorted((root / "models").glob("CRC_*.json")):
        output.write(path, path.relative_to(root))
copyfile(archive, root / "web/wordpress/qtcrcrev/source.zip")
