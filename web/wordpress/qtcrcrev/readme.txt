=== QtCrcRev ===
License: AGPL-3.0-or-later
License URI: https://www.gnu.org/licenses/agpl-3.0.html
Copyright: BitsLabs LLC
Requires at least: 5.0
Requires PHP: 7.4
Stable tag: 1.0.0

CRC calculation and reverse engineering in the browser using WebAssembly.

== Description ==

Adds the [qtcrcrev] shortcode. The page provides all 111 catalogue presets, custom Rocksoft-model CRC calculation for widths from 1 through 128 bits, and sample-based CRC reverse engineering for widths from 1 through 64 bits.

All processing is performed locally in the visitor's browser. Messages, files, and CRC samples are not uploaded. Reverse searches use up to four CPU workers and can be cancelled without freezing the page.

== Installation ==

1. Upload and activate the plugin ZIP.
2. Add [qtcrcrev] to a page or post.
3. Publish or update the page.

The server only needs to serve static JavaScript and WebAssembly files. Ensure the application/wasm MIME type is enabled for .wasm files. An Apache/LiteSpeed rule is included for compatible shared hosts.

== Usage ==

The calculator accepts UTF-8 text, hexadecimal bytes, or a local file. Choose a preset or enter custom width, polynomial, init, xorout, and reflection parameters.

For reverse engineering, enter message bytes without their appended CRC, then enter the known numeric CRC separately. Add multiple samples for stronger results. Equal-length pairs and varied message lengths help determine the model.
