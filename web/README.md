# Denali CRC for the web

This directory compiles Denali's core CRC calculation and reverse-engineering algorithms to WebAssembly and wraps them in a WordPress shortcode plugin. The Qt desktop GUI is not compiled; the webpage is the GUI.

## What is included

- CRC calculation for all 111 models in `models/*.json`, plus custom Rocksoft models with widths from 1 through 128 bits.
- CRC model recovery from message/CRC samples using the existing polynomial-factoring and linear-solver engine.
- Exact parameters and results through 128 bits using WebAssembly BigInt integration and portable 128-bit C++ arithmetic.
- Cached table-driven calculation, with slicing-by-8 for larger inputs.
- `-O3` and link-time optimization, with a portable carry-less multiplication implementation for reverse engineering.
- A two-phase parallel reverse search: candidates are computed once, then up to four CPU workers evaluate disjoint ranges based on `navigator.hardwareConcurrency`.
- Cancellable Web Workers so searches do not block the page. No shared memory or cross-origin isolation is required.
- Text, hex, and local-file input. No input data is sent to WordPress or any other server.

WebAssembly does **not** have a built-in CRC instruction or function. The native x86 PCLMUL acceleration used when available by the desktop engine is not part of portable WebAssembly, so the Wasm reverse search uses the software multiplication and Karatsuba paths.

## Build locally

Install and activate [Emscripten](https://emscripten.org/docs/getting_started/downloads.html), then run:

```sh
source /path/to/emsdk/emsdk_env.sh
./web/build.sh
```

The build writes `crc-wasm.js` and `crc-wasm.wasm` directly into the plugin's `assets` directory. No Qt, Boost, Node.js, or npm packages are needed for this build.

## Install on shared WordPress hosting

1. Build the Wasm assets locally, then create the plugin ZIP:

   ```sh
   cd web/wordpress
   zip -r denali-crc.zip denali-crc
   ```

2. In WordPress Admin, open **Plugins → Add New → Upload Plugin**, upload the ZIP, and activate **Denali CRC Tools**.
3. Put this shortcode in a page or post:

   ```text
   [denali_crc]
   ```

The host only serves static JS/Wasm files and renders the shortcode. It does not need Node.js, a compiler, executable permissions, cron jobs, extra PHP extensions, threaded WebAssembly, or COOP/COEP headers. All CRC work uses the visitor's CPU and browser memory.

The included `.htaccess` sets `application/wasm` on Apache/LiteSpeed hosts that support `AddType`. On Nginx or a locked-down shared host, ensure `.wasm` files use the `application/wasm` MIME type. All assets are same-origin, so no CORS configuration is needed.

## Reverse-search input

Each sample contains the message bytes (CRC excluded) and the known CRC as a numeric hexadecimal value. This avoids ambiguity from appended big- or little-endian CRC bytes. Use several samples, preferably including equal-length pairs and multiple message lengths. Some sample sets mathematically cannot determine every parameter; the UI reports those limitations. Searches stop after 10,000 matches to bound browser memory use.

A full polynomial range can still be expensive when the engine has to fall back to exhaustive scanning. Parallel workers reduce evaluation time but cannot make an enormous scan instantaneous. Cancel terminates all search workers; the next operation starts with fresh Wasm instances.
