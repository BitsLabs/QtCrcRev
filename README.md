<!-- SPDX-FileCopyrightText: 2014-2026 BitsLabs LLC -->
<!-- SPDX-License-Identifier: AGPL-3.0-or-later -->

# QtCrcRev

QtCrcRev calculates cyclic redundancy checks (CRCs) and recovers CRC parameters from messages with known checksums. The Qt 6 desktop application and the [browser and WordPress tools](web/README.md) share a C++ search engine and a catalogue of 111 presets.

## Desktop quick start

Build with CMake 3.16 or later, a C++20 compiler, Qt 6 Widgets, Boost headers (1.67 or later), and Python 3.9 or later. Python generates the preset table at build time.

On Debian or Ubuntu, install the prerequisites with the following command.

```sh
sudo apt install build-essential cmake ninja-build qt6-base-dev libboost-dev python3
```

From the repository root, build and run the application.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/bin/QtCrcRev
```

## Try the calculator

Select **CRC-32/ISO-HDLC** and enter `123456789` as plain ASCII. **Calculate** should display `CBF43926`. The desktop calculator supports widths from 2 to 128 bits and can generate C source with a test program for widths up to 64 bits.

For files, select **Binary Data** to checksum every byte. Select **Plain Hex String** for hexadecimal byte pairs separated by whitespace or commas.

## Find a CRC model

In the finder, paste one hexadecimal message per line with its CRC appended. For example, use width 16 and big-endian CRCs with these CRC-16/XMODEM samples.

```text
31323334353637383931C3
313233343536373830A0EA
31323334D789
68656C6C6FC362
```

One example can match many models. Add several independent messages, including equal-length pairs and messages of different lengths, to narrow the results. The finder supports widths from 2 to 64 bits. Restrict the polynomial range when a full search is too slow.

## Development

Run the tests from the repository root.

```sh
ctest --test-dir build --output-on-failure
```

CTest runs the calculator, search engine, and offscreen Qt integration tests. The native WebAssembly interface test also runs on supported 64-bit GCC and Clang builds. Set `-DBUILD_TESTING=OFF` to omit the tests.

Edit presets in [models](models). Both builds use [generate_presets.py](generate_presets.py). Include a reproducible input and expected result with bug reports. Use synthetic examples when the original data is private.

## License and credits

Copyright © 2014–2026 BitsLabs LLC. QtCrcRev is distributed under the [GNU Affero General Public License version 3 or later](COPYING), without warranty.

The bundled [crcany](foss/crcany) code is a subset of Mark Adler’s crcany 2.1 and retains its [upstream license](foss/crcany/LICENSE). CRC parameters and check values follow the [CRC RevEng catalogue](https://reveng.sourceforge.io/crc-catalogue/all.htm). The search engine builds on the difference-message method described in [Greg Ewing’s CRC Reverse Engineering essay](https://www.csse.canterbury.ac.nz/greg.ewing/essays/CRC-Reverse-Engineering.html).
