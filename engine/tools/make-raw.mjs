// Runs zb.wasm once in Node with the real lib/ folder so Zangband compiles
// lib/edit/*.txt into lib/data/*.raw (the browser build ships only the .raw files).
// usage: node make-raw.mjs <lib dir> <zb.wasm> <zbw.js>
import { readFileSync } from 'fs';
import { WASI } from 'wasi';
import { dirname } from 'path';
const [lib, wasmPath] = process.argv.slice(2);
const wasi = new WASI({ version: 'preview1', args: ['zb'], env: {}, preopens: { '/': dirname(lib) } });
const inst = await WebAssembly.instantiate(await WebAssembly.compile(readFileSync(wasmPath)),
  { wasi_snapshot_preview1: wasi.wasiImport });
wasi.initialize(inst);
console.log('zb_init ->', inst.exports.zb_init(1), '(0 = ok, raw files written)');
