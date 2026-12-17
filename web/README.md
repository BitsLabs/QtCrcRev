<!-- SPDX-FileCopyrightText: 2026 BitsLabs LLC -->
<!-- SPDX-License-Identifier: AGPL-3.0-or-later -->

# QtCrcRev for the web

The static site and WordPress plugin calculate CRCs in the browser. They support the 111 catalogue presets, custom widths of 1–128 bits, and model searches at widths of 1–64 bits. They use WebAssembly, BigInt and up to four Web Workers. Files and input bytes stay on the device.

## Build and preview

Use Bash, Python 3.9 or later, and an activated [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html). The build was tested with Emscripten 4.0.23. From the project root, run the following commands.

```sh
source /path/to/emsdk/emsdk_env.sh
bash web/build.sh
python3 -m http.server 8000 --bind 127.0.0.1 --directory web/static
```

Open [the local preview](http://127.0.0.1:8000/). With the default CRC-32/ISO-HDLC preset, the text `123456789` produces `0xCBF43926`.

The build puts the generated assets, license and downloadable `source.zip` into both web distributions. The archive contains the web source and build scripts, including the shared CRC engine. Rebuild after changing any source. Keep the source link and archive together when distributing a build. Generated files are ignored by Git.

## Static hosting

Serve the contents of `web/static` over HTTP or HTTPS. Serve `.wasm` files as `application/wasm`. The included `.htaccess` sets this MIME type on Apache hosts with mod_mime enabled.

## WordPress

After building, package the plugin from the project root.

```sh
(cd web/wordpress && zip -r qtcrcrev.zip qtcrcrev)
```

Upload the archive through **Plugins → Add New → Upload Plugin**, activate **QtCrcRev**, and add `[qtcrcrev]` to a page. The plugin requires PHP 7.4 or later. Use the same origin for the page and worker assets.

## Reverse search

Enter each message as hex bytes without the appended CRC. Put the checksum in the separate CRC field. The static site also lets you select the byte order of the CRC. The WordPress form accepts the numeric CRC in hexadecimal.

Use several messages, with both equal and differing lengths. A search may find multiple valid models. The results show at most 10,000 matches. Cancel stops the workers if a search takes too long.

## License

Copyright © 2026 BitsLabs LLC. Distributed under the [GNU Affero General Public License version 3 or later](../COPYING).
