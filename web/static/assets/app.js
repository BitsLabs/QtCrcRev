// SPDX-FileCopyrightText: 2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

/* global QtCrcRevSettings, QtCrcRevPresets */
'use strict';

(() => {
  const presets = window.QtCrcRevPresets || {};

  function hexBytes(text) {
    let cleaned = text.trim().replace(/^0x/i, '').replace(/[\s,:_-]/g, '');
    if (!/^[0-9a-f]*$/i.test(cleaned)) throw new Error('Hex input contains a non-hexadecimal character');
    if (cleaned.length % 2) throw new Error('Hex input must contain complete bytes (two digits per byte)');
    const out = new Uint8Array(cleaned.length / 2);
    for (let i = 0; i < out.length; i++) out[i] = Number.parseInt(cleaned.slice(i * 2, i * 2 + 2), 16);
    return out;
  }

  function hexInteger(text, label) {
    const cleaned = text.trim().replace(/^0x/i, '').replace(/_/g, '');
    if (!/^[0-9a-f]+$/i.test(cleaned)) throw new Error(`${label} must be a hexadecimal integer`);
    return BigInt(`0x${cleaned}`);
  }

  // Parse a CRC hex string. When littleEndian is true, the string holds the
  // CRC's bytes least-significant-first (as appended to the message), so the
  // byte order is reversed before interpreting it as a number.
  function hexCrc(text, littleEndian, label) {
    let cleaned = text.trim().replace(/^0x/i, '').replace(/_/g, '');
    if (!/^[0-9a-f]+$/i.test(cleaned)) throw new Error(`${label} must be a hexadecimal integer`);
    if (littleEndian) {
      if (cleaned.length % 2) cleaned = '0' + cleaned;
      cleaned = (cleaned.match(/../g) || []).reverse().join('');
    }
    return BigInt(`0x${cleaned}`);
  }

  function widthMask(width) {
    return (1n << BigInt(width)) - 1n;
  }

  function checkedWidth(text, maximum = 64) {
    const width = Number(text);
    if (!Number.isInteger(width) || width < 1 || width > maximum) throw new Error(`CRC width must be from 1 to ${maximum} bits`);
    return width;
  }

  class WorkerClient {
    constructor(settings) {
      this.settings = {
        workerUrl: new URL(settings.workerUrl, document.baseURI).href,
        glueUrl: new URL(settings.glueUrl, document.baseURI).href,
        wasmUrl: new URL(settings.wasmUrl, document.baseURI).href,
      };
      this.worker = null;
      this.pending = null;
      this.nextId = 1;
    }

    start() {
      if (this.worker) return;
      this.worker = new Worker(this.settings.workerUrl);
      this.worker.onmessage = (event) => {
        if (!this.pending || event.data.id !== this.pending.id) return;
        const pending = this.pending;
        this.pending = null;
        if (event.data.error) pending.reject(new Error(event.data.error));
        else pending.resolve(event.data.result);
      };
      this.worker.onerror = (event) => {
        if (this.pending) this.pending.reject(new Error(event.message || 'The CRC worker failed'));
        this.pending = null;
        this.worker.terminate();
        this.worker = null;
      };
    }

    run(operation, payload) {
      if (this.pending) return Promise.reject(new Error('Another CRC operation is already running'));
      this.start();
      const id = this.nextId++;
      return new Promise((resolve, reject) => {
        this.pending = { id, resolve, reject };
        this.worker.postMessage({ type: 'job', id, operation, settings: this.settings, ...payload });
      });
    }

    cancel() {
      if (!this.worker) return;
      this.worker.terminate();
      this.worker = null;
      if (this.pending) this.pending.reject(new Error('Operation cancelled'));
      this.pending = null;
    }
  }

  class ReverseClient {
    constructor(settings) {
      this.settings = settings;
      this.workers = [];
    }

    async run(payload, onPhase) {
      const requested = Math.min(4, Math.max(1, navigator.hardwareConcurrency || 2));
      this.workers = Array.from({ length: requested }, () => new WorkerClient(this.settings));
      try {
        onPhase('Analyzing samples and computing polynomial candidates…');
        const planned = await this.workers[0].run('plan', payload);
        if (!planned.plan.complete) throw new Error('Candidate planning did not complete');

        const total = payload.polyEnd - payload.polyStart + 1n;
        const jobs = [];
        for (let i = 0; i < requested; i++) {
          const polyStart = payload.polyStart + (total * BigInt(i)) / BigInt(requested);
          const next = payload.polyStart + (total * BigInt(i + 1)) / BigInt(requested);
          if (polyStart >= next) continue;
          jobs.push(this.workers[i].run('reverseWithPlan', {
            ...payload,
            polyStart,
            polyEnd: next - 1n,
            plan: planned.plan,
          }));
        }
        onPhase(`Searching with ${jobs.length} CPU worker${jobs.length === 1 ? '' : 's'}…`);
        const parts = await Promise.all(jobs);
        const models = parts.flatMap((part) => part.models);
        models.sort((a, b) => a.poly.localeCompare(b.poly) || a.init.localeCompare(b.init));
        return {
          models: models.slice(0, 10000),
          assessment: planned.assessment,
          truncated: models.length > 10000 || parts.some((part) => part.truncated),
          workers: jobs.length,
        };
      } finally {
        this.cancel();
      }
    }

    cancel() {
      const workers = this.workers;
      this.workers = [];
      for (const worker of workers) worker.cancel();
    }
  }

  function initialize(root) {
    const calculatorClient = new WorkerClient(QtCrcRevSettings);
    const reverseClient = new ReverseClient(QtCrcRevSettings);
    const query = (selector) => root.querySelector(selector);
    const calculateButton = query('.qtcrcrev-calculate');
    const searchButton = query('.qtcrcrev-search');
    const cancelButton = query('.qtcrcrev-cancel');
    const addButton = query('.qtcrcrev-add-sample');
    let selectedFile = null;

    function setBusy(busy, cancellable = false) {
      calculateButton.disabled = busy;
      searchButton.disabled = busy;
      addButton.disabled = busy;
      cancelButton.hidden = !busy || !cancellable;
      root.setAttribute('aria-busy', String(busy));
    }

    const fieldSelectors = {
      width: '.qtcrcrev-width',
      poly: '.qtcrcrev-poly',
      init: '.qtcrcrev-init',
      xorout: '.qtcrcrev-xorout',
      refin: '.qtcrcrev-refin',
      refout: '.qtcrcrev-refout',
    };
    const baseline = { width: '', poly: '', init: '', xorout: '', refin: false, refout: false };
    let currentPreset = '';
    let currentOption = null;
    let baseLabel = '';

    function syncModifiedState() {
      const modified = {
        width: query(fieldSelectors.width).value !== baseline.width,
        poly: query(fieldSelectors.poly).value !== baseline.poly,
        init: query(fieldSelectors.init).value !== baseline.init,
        xorout: query(fieldSelectors.xorout).value !== baseline.xorout,
        refin: query(fieldSelectors.refin).checked !== baseline.refin,
        refout: query(fieldSelectors.refout).checked !== baseline.refout,
      };
      for (const [key, selector] of Object.entries(fieldSelectors)) {
        const el = query(selector);
        // Checkboxes are tiny, so highlight their label instead of the box.
        const target = (key === 'refin' || key === 'refout') ? el.closest('label') : el;
        target.classList.toggle('is-modified', modified[key]);
      }
      const anyModified = Object.values(modified).some(Boolean);
      if (currentOption) {
        currentOption.textContent = anyModified ? `${baseLabel} (modified)` : baseLabel;
      }
      if (resetButton) {
        resetButton.hidden = !(anyModified && currentPreset);
      }
    }

    function loadPreset(name) {
      // Restore the previously selected option's label before switching.
      if (currentOption) {
        currentOption.textContent = baseLabel;
      }

      const model = name ? presets[name] : null;
      currentPreset = name;
      currentOption = presetSelect.selectedOptions[0] || null;
      baseLabel = currentPreset || 'Custom parameters';

      if (model) {
        baseline.width = String(model.width);
        baseline.poly = model.poly;
        baseline.init = model.init;
        baseline.xorout = model.xorout;
        baseline.refin = model.refin;
        baseline.refout = model.refout;
        query(fieldSelectors.width).value = model.width;
        query(fieldSelectors.poly).value = model.poly;
        query(fieldSelectors.init).value = model.init;
        query(fieldSelectors.xorout).value = model.xorout;
        query(fieldSelectors.refin).checked = model.refin;
        query(fieldSelectors.refout).checked = model.refout;
      } else {
        // "Custom parameters": use the current field values as the baseline so
        // nothing is highlighted until the user edits from here.
        baseline.width = query(fieldSelectors.width).value;
        baseline.poly = query(fieldSelectors.poly).value;
        baseline.init = query(fieldSelectors.init).value;
        baseline.xorout = query(fieldSelectors.xorout).value;
        baseline.refin = query(fieldSelectors.refin).checked;
        baseline.refout = query(fieldSelectors.refout).checked;
      }
      syncModifiedState();
    }

    const presetSelect = query('.qtcrcrev-preset');
    const resetButton = query('.qtcrcrev-reset-model');
    const customOption = document.createElement('option');
    customOption.value = '';
    customOption.textContent = 'Custom parameters';
    presetSelect.appendChild(customOption);
    for (const name of Object.keys(presets)) {
      const option = document.createElement('option');
      option.value = name;
      option.textContent = name;
      presetSelect.appendChild(option);
    }
    presetSelect.value = 'CRC-32/ISO-HDLC';
    loadPreset(presetSelect.value);
    presetSelect.addEventListener('change', () => loadPreset(presetSelect.value));
    if (resetButton) {
      resetButton.addEventListener('click', () => loadPreset(currentPreset));
    }
    for (const [key, selector] of Object.entries(fieldSelectors)) {
      const eventName = (key === 'refin' || key === 'refout') ? 'change' : 'input';
      query(selector).addEventListener(eventName, syncModifiedState);
    }

    query('.qtcrcrev-file').addEventListener('change', (event) => {
      selectedFile = event.target.files[0] || null;
      query('.qtcrcrev-file-status').textContent = selectedFile
        ? `${selectedFile.name}: ${selectedFile.size.toLocaleString()} bytes (used instead of text input)`
        : '';
    });
    query('.qtcrcrev-clear-file').addEventListener('click', () => {
      selectedFile = null;
      query('.qtcrcrev-file').value = '';
      query('.qtcrcrev-file-status').textContent = '';
    });

    query('.qtcrcrev-calculator-form').addEventListener('submit', async (event) => {
      event.preventDefault();
      const output = query('.qtcrcrev-crc-output');
      const status = query('.qtcrcrev-calculate-status');
      output.textContent = '';
      status.textContent = 'Calculating…';
      setBusy(true);
      try {
        const width = checkedWidth(query('.qtcrcrev-width').value, 128);
        const mask = widthMask(width);
        const values = {};
        for (const [key, selector] of [['poly', '.qtcrcrev-poly'], ['init', '.qtcrcrev-init'], ['xorout', '.qtcrcrev-xorout']]) {
          values[key] = hexInteger(query(selector).value, key);
          if (values[key] > mask) throw new Error(`${key} does not fit the selected CRC width`);
        }
        const encoding = query('.qtcrcrev-encoding').value;
        const input = selectedFile ? new Uint8Array(await selectedFile.arrayBuffer()) : (encoding === 'hex' ? hexBytes(query('.qtcrcrev-input').value) : new TextEncoder().encode(query('.qtcrcrev-input').value));
        const result = await calculatorClient.run('calculate', {
          width,
          ...values,
          refin: query('.qtcrcrev-refin').checked,
          refout: query('.qtcrcrev-refout').checked,
          input,
        });
        output.textContent = result.crc;
        status.textContent = `Calculated locally from ${input.byteLength.toLocaleString()} byte(s)`;
      } catch (error) {
        status.textContent = error.message;
      } finally {
        setBusy(false);
      }
    });

    const sampleList = query('.qtcrcrev-samples');
    const sampleTemplate = query('.qtcrcrev-sample-template');
    function addSample(data = '', crc = '') {
      const fragment = sampleTemplate.content.cloneNode(true);
      fragment.querySelector('.qtcrcrev-sample-data').value = data;
      fragment.querySelector('.qtcrcrev-sample-crc').value = crc;
      fragment.querySelector('.qtcrcrev-remove-sample').addEventListener('click', (event) => {
        event.target.closest('.qtcrcrev-sample').remove();
      });
      sampleList.appendChild(fragment);
    }
    addButton.addEventListener('click', () => addSample());

    // Four known CRC-32C samples make the reverse search useful immediately.
    addSample('313233343536373839', 'E3069283');
    addSample('313233343536373830', '9BB4494F');
    addSample('31323334353637383930', 'F3DBD4FE');
    addSample('313233343536373839303930', 'AB724EB4');

    query('.qtcrcrev-reverse-form').addEventListener('submit', async (event) => {
      event.preventDefault();
      const status = query('.qtcrcrev-search-status');
      const assessmentOutput = query('.qtcrcrev-assessment');
      const table = query('.qtcrcrev-results-table');
      const body = query('.qtcrcrev-results-body');
      body.replaceChildren();
      assessmentOutput.replaceChildren();
      table.hidden = true;
      setBusy(true, true);
      status.textContent = 'Searching… this can take a while; the rest of the page remains responsive';
      const started = performance.now();
      try {
        const width = checkedWidth(query('.qtcrcrev-search-width').value);
        const mask = widthMask(width);
        const polyStart = hexInteger(query('.qtcrcrev-poly-start').value, 'Polynomial range start');
        const polyEnd = hexInteger(query('.qtcrcrev-poly-end').value, 'Polynomial range end');
        if (polyStart > mask || polyEnd > mask || polyStart > polyEnd) throw new Error('The polynomial range is invalid for this width');
        const rows = Array.from(root.querySelectorAll('.qtcrcrev-sample'));
        if (!rows.length) throw new Error('Add at least one message/CRC sample');
        const byteOrderSelect = query('.qtcrcrev-crc-byte-order');
        const byteOrder = byteOrderSelect ? byteOrderSelect.value : 'big';
        const orders = byteOrder === 'both' && width <= 8 ? ['big'] : byteOrder === 'both' ? ['big', 'little'] : [byteOrder];

        const parseSamples = (littleEndian) => rows.map((row, index) => {
          const crc = hexCrc(row.querySelector('.qtcrcrev-sample-crc').value, littleEndian, `CRC for sample ${index + 1}`);
          if (crc > mask) throw new Error(`CRC for sample ${index + 1} exceeds the selected width`);
          return { data: hexBytes(row.querySelector('.qtcrcrev-sample-data').value), crc };
        });

        // Parse each byte-order interpretation; skip one whose CRC values no
        // longer fit the width after reversal (possible for non-byte widths).
        const valid = [];
        let parseError;
        for (const order of orders) {
          try {
            valid.push({ order, samples: parseSamples(order === 'little') });
          } catch (error) {
            parseError = error;
          }
        }
        if (!valid.length) throw parseError;

        let models = [];
        let assessment = 0;
        let truncated = false;
        let workers = 0;
        for (const { order, samples } of valid) {
          const label = order === 'little' ? 'Little-endian' : 'Big-endian';
          const prefix = valid.length > 1 ? `${label}: ` : '';
          const result = await reverseClient.run({ width, polyStart, polyEnd, samples }, (message) => {
            status.textContent = prefix + message;
          });
          models.push(...result.models.map((model) => ({ ...model, byteOrder: label })));
          assessment |= result.assessment;
          truncated = truncated || result.truncated;
          workers = Math.max(workers, result.workers);
        }

        models.sort((a, b) => a.poly.localeCompare(b.poly) || a.init.localeCompare(b.init) || a.byteOrder.localeCompare(b.byteOrder));
        if (models.length > 10000) {
          truncated = true;
          models.length = 10000;
        }

        const notes = [];
        if (assessment & 1) notes.push('Only init/xorout values of zero or all-ones are considered for this sample set.');
        if (assessment & 2) notes.push('All samples have the same length, so init cannot be separated from xorout.');
        if (assessment & 4) notes.push('Polynomial constraints are weak; add more samples with varied lengths to rule out coincidental matches.');
        if (truncated) notes.push('The search stopped after 10,000 matches; the result list is incomplete.');
        for (const note of notes) {
          const item = document.createElement('li');
          item.textContent = note;
          assessmentOutput.appendChild(item);
        }
        for (const model of models) {
          const row = body.insertRow();
          for (const value of [model.width, model.poly, model.init, model.xorout, model.refin, model.refout, model.check, model.byteOrder]) {
            row.insertCell().textContent = String(value);
          }
        }
        table.hidden = models.length === 0;
        status.textContent = `Found ${models.length.toLocaleString()} model(s) in ${((performance.now() - started) / 1000).toFixed(2)} seconds using ${workers} worker(s)`;
      } catch (error) {
        status.textContent = error.message;
      } finally {
        setBusy(false);
      }
    });

    cancelButton.addEventListener('click', () => reverseClient.cancel());
  }

  if (typeof QtCrcRevSettings === 'undefined') {
    for (const root of document.querySelectorAll('.qtcrcrev-crc-app')) {
      root.querySelector('.qtcrcrev-calculate-status').textContent = 'CRC assets are not configured';
    }
    return;
  }
  for (const root of document.querySelectorAll('.qtcrcrev-crc-app')) initialize(root);
})();
