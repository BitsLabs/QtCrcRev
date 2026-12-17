<?php
// SPDX-FileCopyrightText: 2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

/**
 * Plugin Name: QtCrcRev
 * Description: Browser-side CRC calculation and CRC reverse engineering using WebAssembly. Add [qtcrcrev] to a page.
 * Author: BitsLabs LLC
 * Version: 1.0.0
 * Requires PHP: 7.4
 * License: AGPL-3.0-or-later
 * License URI: https://www.gnu.org/licenses/agpl-3.0.html
 */

if (!defined('ABSPATH')) {
    exit;
}

function qtcrcrev_register_assets() {
    static $registered = false;
    if ($registered) {
        return;
    }
    $registered = true;

    $url = plugin_dir_url(__FILE__);
    $path = plugin_dir_path(__FILE__);
    $version = '1.0.0';

    wp_register_style(
        'qtcrcrev-crc',
        $url . 'assets/app.css',
        array(),
        $version
    );
    wp_register_script(
        'qtcrcrev-crc-presets',
        $url . 'assets/presets.js',
        array(),
        $version,
        true
    );
    wp_register_script(
        'qtcrcrev-crc',
        $url . 'assets/app.js',
        array('qtcrcrev-crc-presets'),
        $version,
        true
    );
    wp_localize_script('qtcrcrev-crc', 'QtCrcRevSettings', array(
        'workerUrl' => $url . 'assets/crc-worker.js',
        'glueUrl' => $url . 'assets/crc-wasm.js',
        'wasmUrl' => $url . 'assets/crc-wasm.wasm',
    ));

    // Fail visibly during installation instead of showing a permanently busy UI.
    if (!file_exists($path . 'assets/presets.js') || !file_exists($path . 'assets/crc-worker.js') || !file_exists($path . 'assets/crc-wasm.wasm') || !file_exists($path . 'assets/crc-wasm.js')) {
        wp_add_inline_script(
            'qtcrcrev-crc',
            'window.QtCrcRevSettings = undefined;',
            'before'
        );
    }
}

function qtcrcrev_shortcode() {
    static $instance = 0;
    $instance++;
    $instance_id = 'qtcrcrev-crc-' . $instance;

    qtcrcrev_register_assets();
    wp_enqueue_style('qtcrcrev-crc');
    wp_enqueue_script('qtcrcrev-crc');

    ob_start();
    include plugin_dir_path(__FILE__) . 'shortcode.php';
    return ob_get_clean();
}
add_shortcode('qtcrcrev', 'qtcrcrev_shortcode');
