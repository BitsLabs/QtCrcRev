<!-- SPDX-License-Identifier: GPL-3.0-or-later -->
<!-- Copyright (C) 2026 Denali contributors -->
<div id="<?php echo esc_attr($instance_id); ?>" class="denali-crc-app">
    <noscript>This CRC tool requires JavaScript and WebAssembly.</noscript>

    <section class="denali-panel" aria-labelledby="<?php echo esc_attr($instance_id); ?>-calculator">
        <h2 id="<?php echo esc_attr($instance_id); ?>-calculator">CRC calculator</h2>
        <form class="denali-calculator-form">
            <div class="denali-grid">
                <label>Preset
                    <select class="denali-preset"></select>
                </label>
                <label>Input format
                    <select class="denali-encoding">
                        <option value="text">UTF-8 text</option>
                        <option value="hex">Hex bytes</option>
                    </select>
                </label>
            </div>
            <label>Input data
                <textarea class="denali-input" rows="4">123456789</textarea>
            </label>
            <div class="denali-file-row">
                <label>Or choose a local file
                    <input class="denali-file" type="file">
                </label>
                <button class="denali-clear-file" type="button">Use text instead</button>
            </div>
            <p class="denali-file-status" aria-live="polite"></p>

            <details class="denali-model-settings" open>
                <summary>Model parameters</summary>
                <div class="denali-grid denali-model-grid">
                    <label>Width (bits)
                        <input class="denali-width" type="number" min="1" max="128" required>
                    </label>
                    <label>Polynomial (hex)
                        <input class="denali-poly" type="text" required spellcheck="false">
                    </label>
                    <label>Init (hex)
                        <input class="denali-init" type="text" required spellcheck="false">
                    </label>
                    <label>XorOut (hex)
                        <input class="denali-xorout" type="text" required spellcheck="false">
                    </label>
                </div>
                <label class="denali-checkbox"><input class="denali-refin" type="checkbox"> Reflect input</label>
                <label class="denali-checkbox"><input class="denali-refout" type="checkbox"> Reflect output</label>
            </details>
            <button class="denali-calculate denali-primary" type="submit">Calculate CRC</button>
            <output class="denali-crc-output" aria-label="Calculated CRC"></output>
            <p class="denali-calculate-status" role="status"></p>
        </form>
    </section>

    <section class="denali-panel" aria-labelledby="<?php echo esc_attr($instance_id); ?>-reverse">
        <h2 id="<?php echo esc_attr($instance_id); ?>-reverse">Reverse engineer a CRC</h2>
        <p>Enter message bytes and their known numeric CRC values. Samples with equal lengths and varied lengths provide the strongest constraints. Processing stays on this device.</p>
        <form class="denali-reverse-form">
            <div class="denali-grid denali-range-grid">
                <label>Width (bits)
                    <input class="denali-search-width" type="number" min="1" max="64" value="32" required>
                </label>
                <label>Polynomial range start (hex)
                    <input class="denali-poly-start" type="text" value="1" required spellcheck="false">
                </label>
                <label>Polynomial range end (hex)
                    <input class="denali-poly-end" type="text" value="FFFFFFFF" required spellcheck="false">
                </label>
            </div>
            <div class="denali-samples"></div>
            <button class="denali-add-sample" type="button">Add sample</button>
            <div class="denali-search-actions">
                <button class="denali-search denali-primary" type="submit">Find CRC models</button>
                <button class="denali-cancel" type="button" hidden>Cancel search</button>
            </div>
            <p class="denali-search-status" role="status"></p>
            <ul class="denali-assessment"></ul>
            <div class="denali-results-scroll">
                <table class="denali-results-table" hidden>
                    <thead><tr><th>Width</th><th>Poly</th><th>Init</th><th>XorOut</th><th>RefIn</th><th>RefOut</th><th>Check</th></tr></thead>
                    <tbody class="denali-results-body"></tbody>
                </table>
            </div>
        </form>
    </section>

    <template class="denali-sample-template">
        <fieldset class="denali-sample">
            <legend>Message/CRC sample</legend>
            <label>Message bytes (hex)
                <textarea class="denali-sample-data" rows="2" spellcheck="false"></textarea>
            </label>
            <label>Known CRC (hex)
                <input class="denali-sample-crc" type="text" required spellcheck="false">
            </label>
            <button class="denali-remove-sample" type="button">Remove</button>
        </fieldset>
    </template>
</div>
