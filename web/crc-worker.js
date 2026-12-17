// SPDX-FileCopyrightText: 2026 BitsLabs LLC
// SPDX-License-Identifier: AGPL-3.0-or-later

/* global QtCrcRevModule, importScripts */
'use strict';

let modulePromise = null;

function initialize(settings) {
  if (!modulePromise) {
    // WordPress supplies absolute URLs; resolving here also supports relative
    // URLs in standalone pages and local testing.
    const glueUrl = new URL(settings.glueUrl, self.location.href).href;
    const wasmUrl = new URL(settings.wasmUrl, self.location.href).href;
    importScripts(glueUrl);
    modulePromise = QtCrcRevModule({
      locateFile(path) {
        return path.endsWith('.wasm') ? wasmUrl : path;
      },
    });
  }
  return modulePromise;
}

function hex(value, width) {
  // Wasm i64 returns are signed BigInts even for our uint64_t C API.
  value = BigInt.asUintN(width, value);
  return `0x${value.toString(16).toUpperCase().padStart(Math.ceil(width / 4), '0')}`;
}

function packSamples(module, samples, allocate) {
  let totalBytes = 0;
  for (const sample of samples) totalBytes += sample.data.byteLength;

  const packed = {
    data: allocate(totalBytes),
    offsets: allocate(samples.length * 4),
    lengths: allocate(samples.length * 4),
    crcs: allocate(samples.length * 8),
  };
  const offsets = new Uint32Array(samples.length);
  const lengths = new Uint32Array(samples.length);
  let offset = 0;

  for (let i = 0; i < samples.length; i++) {
    module.HEAPU8.set(samples[i].data, packed.data + offset);
    offsets[i] = offset;
    lengths[i] = samples[i].data.byteLength;
    offset += samples[i].data.byteLength;
  }
  module.HEAPU32.set(offsets, packed.offsets / 4);
  module.HEAPU32.set(lengths, packed.lengths / 4);
  const crcView = new DataView(module.HEAPU8.buffer, packed.crcs, samples.length * 8);
  for (let i = 0; i < samples.length; i++) {
    crcView.setBigUint64(i * 8, samples[i].crc, true);
  }
  return packed;
}

function readResults(module, status) {
  // Memory growth can detach an earlier HEAP view, so create this view only
  // after the search has finished.
  const count = module._crc_reverse_result_count();
  const resultPointer = module._crc_reverse_result_ptr();
  const view = new DataView(module.HEAPU8.buffer, resultPointer, count * 40);
  const models = [];
  for (let i = 0; i < count; i++) {
    const at = i * 40;
    const width = view.getUint32(at + 32, true);
    const flags = view.getUint32(at + 36, true);
    models.push({
      width,
      poly: hex(view.getBigUint64(at, true), width),
      init: hex(view.getBigUint64(at + 8, true), width),
      xorout: hex(view.getBigUint64(at + 16, true), width),
      check: hex(view.getBigUint64(at + 24, true), width),
      refin: Boolean(flags & 1),
      refout: Boolean(flags & 2),
    });
  }
  return { models, truncated: status === 2, assessment: module._crc_reverse_assessment() };
}

function readPlan(module) {
  const count = module._crc_plan_poly_count();
  const polyPointer = module._crc_plan_poly_ptr();
  const countsPointer = module._crc_plan_counts_ptr();
  const polyView = new DataView(module.HEAPU8.buffer, polyPointer, count * 8);
  const polys = new BigUint64Array(count);
  for (let i = 0; i < count; i++) polys[i] = polyView.getBigUint64(i * 8, true);
  const counts = Array.from(module.HEAPU32.slice(countsPointer / 4, countsPointer / 4 + 4));
  return {
    plan: {
      polys,
      counts,
      needScan: module._crc_plan_need_scan(),
      complete: Boolean(module._crc_plan_complete()),
    },
    assessment: module._crc_reverse_assessment(),
  };
}

self.onmessage = async (event) => {
  const message = event.data;
  if (message.type !== 'job') return;

  try {
    if (!modulePromise) initialize(message.settings);
    const module = await modulePromise;
    if (!module) throw new Error('WebAssembly initialization failed');
    const allocations = [];
    const allocate = (size) => {
      const pointer = module._malloc(Math.max(1, size));
      if (!pointer) throw new Error('WebAssembly memory allocation failed');
      allocations.push(pointer);
      return pointer;
    };

    try {
      if (message.operation === 'calculate') {
        const input = message.input;
        const pointer = allocate(input.byteLength);
        module.HEAPU8.set(input, pointer);
        let crc;
        if (message.width <= 64) {
          crc = module._crc_compute(
            message.width,
            message.poly,
            message.init,
            message.xorout,
            message.refin ? 1 : 0,
            message.refout ? 1 : 0,
            pointer,
            input.byteLength,
          );
        } else {
          const highPointer = allocate(8);
          const low = BigInt.asUintN(64, module._crc_compute128(
            message.width,
            BigInt.asUintN(64, message.poly >> 64n),
            BigInt.asUintN(64, message.poly),
            BigInt.asUintN(64, message.init >> 64n),
            BigInt.asUintN(64, message.init),
            BigInt.asUintN(64, message.xorout >> 64n),
            BigInt.asUintN(64, message.xorout),
            message.refin ? 1 : 0,
            message.refout ? 1 : 0,
            pointer,
            input.byteLength,
            highPointer,
          ));
          const high = new DataView(module.HEAPU8.buffer, highPointer, 8).getBigUint64(0, true);
          crc = (high << 64n) | low;
        }
        self.postMessage({ id: message.id, result: { crc: hex(crc, message.width) } });
        return;
      }

      if (['reverse', 'plan', 'reverseWithPlan'].includes(message.operation)) {
        const packed = packSamples(module, message.samples, allocate);
        const args = [
          packed.data,
          packed.offsets,
          packed.lengths,
          packed.crcs,
          message.samples.length,
          message.width,
          message.polyStart,
          message.polyEnd,
        ];
        let status;
        let result;

        if (message.operation === 'plan') {
          status = module._crc_plan(...args);
          result = status === 1 ? null : readPlan(module);
        } else {
          if (message.operation === 'reverseWithPlan') {
            const plan = message.plan;
            const polyPointer = allocate(plan.polys.length * 8);
            const countsPointer = allocate(4 * 4);
            const polyView = new DataView(module.HEAPU8.buffer, polyPointer, plan.polys.length * 8);
            for (let i = 0; i < plan.polys.length; i++) polyView.setBigUint64(i * 8, plan.polys[i], true);
            module.HEAPU32.set(plan.counts, countsPointer / 4);
            args.push(polyPointer, countsPointer, plan.polys.length, plan.needScan, plan.complete ? 1 : 0);
            status = module._crc_reverse_with_plan(...args);
          } else {
            status = module._crc_reverse(...args);
          }
          result = status === 1 ? null : readResults(module, status);
        }

        if (status === 1) throw new Error('The search inputs are invalid');
        self.postMessage({ id: message.id, result });
        return;
      }

      throw new Error('Unknown CRC operation');
    } finally {
      for (let i = allocations.length - 1; i >= 0; i--) module._free(allocations[i]);
    }
  } catch (error) {
    self.postMessage({
      id: message.id,
      error: error && error.message ? error.message : String(error),
    });
  }
};
