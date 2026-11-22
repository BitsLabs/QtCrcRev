<?php
/**
 * Plugin Name: Denali CRC Tools
 * Description: Browser-side CRC calculation and CRC reverse engineering using WebAssembly. Add [denali_crc] to a page.
 * Version: 1.0.0
 * Requires PHP: 7.4
 * License: GPL-3.0-or-later
 * License URI: https://www.gnu.org/licenses/gpl-3.0.html
 */

if (!defined('ABSPATH')) {
    exit;
}

function denali_crc_register_assets() {
    static $registered = false;
    if ($registered) {
        return;
    }
    $registered = true;

    $url = plugin_dir_url(__FILE__);
    $path = plugin_dir_path(__FILE__);
    $version = '1.0.0';

    wp_register_style(
        'denali-crc',
        $url . 'assets/app.css',
        array(),
        $version
    );
    wp_register_script(
        'denali-crc-presets',
        $url . 'assets/presets.js',
        array(),
        $version,
        true
    );
    wp_register_script(
        'denali-crc',
        $url . 'assets/app.js',
        array('denali-crc-presets'),
        $version,
        true
    );
    wp_localize_script('denali-crc', 'DenaliCrcSettings', array(
        'workerUrl' => $url . 'assets/crc-worker.js',
        'glueUrl' => $url . 'assets/crc-wasm.js',
        'wasmUrl' => $url . 'assets/crc-wasm.wasm',
    ));

    // Fail visibly during installation instead of showing a permanently busy UI.
    if (!file_exists($path . 'assets/crc-wasm.wasm') || !file_exists($path . 'assets/crc-wasm.js')) {
        wp_add_inline_script(
            'denali-crc',
            'window.DenaliCrcSettings = undefined;',
            'before'
        );
    }
}

function denali_crc_shortcode() {
    static $instance = 0;
    $instance++;
    $instance_id = 'denali-crc-' . $instance;

    denali_crc_register_assets();
    wp_enqueue_style('denali-crc');
    wp_enqueue_script('denali-crc');

    ob_start();
    include plugin_dir_path(__FILE__) . 'shortcode.php';
    return ob_get_clean();
}
add_shortcode('denali_crc', 'denali_crc_shortcode');
