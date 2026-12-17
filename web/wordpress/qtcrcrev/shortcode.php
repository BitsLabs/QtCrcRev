<!-- SPDX-FileCopyrightText: 2026 BitsLabs LLC -->
<!-- SPDX-License-Identifier: AGPL-3.0-or-later -->

<div id="<?php echo esc_attr($instance_id); ?>" class="qtcrcrev-crc-app">
    <noscript>This CRC tool requires JavaScript and WebAssembly.</noscript>

    <section class="qtcrcrev-panel" aria-labelledby="<?php echo esc_attr($instance_id); ?>-calculator">
        <h2 id="<?php echo esc_attr($instance_id); ?>-calculator">CRC calculator</h2>
        <form class="qtcrcrev-calculator-form">
            <div class="qtcrcrev-grid">
                <label>Preset
                    <select class="qtcrcrev-preset"></select>
                </label>
                <label>Input format
                    <select class="qtcrcrev-encoding">
                        <option value="text">UTF-8 text</option>
                        <option value="hex">Hex bytes</option>
                    </select>
                </label>
            </div>
            <label>Input data
                <textarea class="qtcrcrev-input" rows="4">123456789</textarea>
            </label>
            <div class="qtcrcrev-file-row">
                <label>Or choose a local file
                    <input class="qtcrcrev-file" type="file">
                </label>
                <button class="qtcrcrev-clear-file" type="button">Use text instead</button>
            </div>
            <p class="qtcrcrev-file-status" aria-live="polite"></p>

            <details class="qtcrcrev-model-settings" open>
                <summary>Model parameters</summary>
                <div class="qtcrcrev-grid qtcrcrev-model-grid">
                    <label>Width (bits)
                        <input class="qtcrcrev-width" type="number" min="1" max="128" required>
                    </label>
                    <label>Polynomial (hex)
                        <input class="qtcrcrev-poly" type="text" required spellcheck="false">
                    </label>
                    <label>Init (hex)
                        <input class="qtcrcrev-init" type="text" required spellcheck="false">
                    </label>
                    <label>XorOut (hex)
                        <input class="qtcrcrev-xorout" type="text" required spellcheck="false">
                    </label>
                </div>
                <label class="qtcrcrev-checkbox"><input class="qtcrcrev-refin" type="checkbox"> Reflect input</label>
                <label class="qtcrcrev-checkbox"><input class="qtcrcrev-refout" type="checkbox"> Reflect output</label>
            </details>
            <button class="qtcrcrev-calculate qtcrcrev-primary" type="submit">Calculate CRC</button>
            <output class="qtcrcrev-crc-output" aria-label="Calculated CRC"></output>
            <p class="qtcrcrev-calculate-status" role="status"></p>
        </form>
    </section>

    <section class="qtcrcrev-panel" aria-labelledby="<?php echo esc_attr($instance_id); ?>-reverse">
        <h2 id="<?php echo esc_attr($instance_id); ?>-reverse">Reverse engineer a CRC</h2>
        <p>Enter message bytes and their known numeric CRC values. Samples with equal lengths and varied lengths provide the strongest constraints. Processing stays on this device.</p>
        <form class="qtcrcrev-reverse-form">
            <div class="qtcrcrev-grid qtcrcrev-range-grid">
                <label>Width (bits)
                    <input class="qtcrcrev-search-width" type="number" min="1" max="64" value="32" required>
                </label>
                <label>Polynomial range start (hex)
                    <input class="qtcrcrev-poly-start" type="text" value="1" required spellcheck="false">
                </label>
                <label>Polynomial range end (hex)
                    <input class="qtcrcrev-poly-end" type="text" value="FFFFFFFF" required spellcheck="false">
                </label>
            </div>
            <div class="qtcrcrev-samples"></div>
            <button class="qtcrcrev-add-sample" type="button">Add sample</button>
            <div class="qtcrcrev-search-actions">
                <button class="qtcrcrev-search qtcrcrev-primary" type="submit">Find CRC models</button>
                <button class="qtcrcrev-cancel" type="button" hidden>Cancel search</button>
            </div>
            <p class="qtcrcrev-search-status" role="status"></p>
            <ul class="qtcrcrev-assessment"></ul>
            <div class="qtcrcrev-results-scroll">
                <table class="qtcrcrev-results-table" hidden>
                    <thead><tr><th>Width</th><th>Poly</th><th>Init</th><th>XorOut</th><th>RefIn</th><th>RefOut</th><th>Check</th></tr></thead>
                    <tbody class="qtcrcrev-results-body"></tbody>
                </table>
            </div>
        </form>
    </section>

    <template class="qtcrcrev-sample-template">
        <fieldset class="qtcrcrev-sample">
            <legend>Message/CRC sample</legend>
            <label>Message bytes (hex)
                <textarea class="qtcrcrev-sample-data" rows="2" spellcheck="false"></textarea>
            </label>
            <label>Known CRC (hex)
                <input class="qtcrcrev-sample-crc" type="text" required spellcheck="false">
            </label>
            <button class="qtcrcrev-remove-sample" type="button">Remove</button>
        </fieldset>
    </template>
    <p>© BitsLabs LLC · <a href="<?php echo esc_url(plugin_dir_url(__FILE__) . 'source.zip'); ?>">Source code</a> · <a href="https://www.gnu.org/licenses/agpl-3.0.html">AGPL v3 or later</a></p>
</div>
