// End-to-end smoke test verifying that the compiled C++17 farm_core.wasm binary
// instantiates cleanly with our minimal WASI shim and plays a full turn.

import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const wasmPath = path.resolve(__dirname, '../web/public/wasm/farm_core.wasm');

const bytes = fs.readFileSync(wasmPath);
let memRef = null;
const dv = () => new DataView(memRef.buffer);

const wasi = {
  args_sizes_get: (a, b) => { dv().setUint32(a, 0, true); dv().setUint32(b, 0, true); return 0; },
  args_get: () => 0,
  environ_sizes_get: (a, b) => { dv().setUint32(a, 0, true); dv().setUint32(b, 0, true); return 0; },
  environ_get: () => 0,
  clock_time_get: (_id, _p, ptr) => { dv().setBigUint64(ptr, 0n, true); return 0; },
  fd_close: () => 0,
  fd_fdstat_get: () => 0,
  fd_prestat_get: () => 8,
  fd_prestat_dir_name: () => 8,
  fd_seek: () => 0,
  fd_read: () => 0,
  fd_write: (_fd, iovs, len, nwritten) => {
    let w = 0;
    for (let i = 0; i < len; i++) w += dv().getUint32(iovs + i * 8 + 4, true);
    dv().setUint32(nwritten, w, true);
    return 0;
  },
  proc_exit: (c) => { throw new Error(`proc_exit(${c})`); },
  random_get: (ptr, len) => {
    const arr = new Uint8Array(memRef.buffer, ptr, len);
    for (let i = 0; i < len; i++) arr[i] = (i * 37) & 255;
    return 0;
  },
  sched_yield: () => 0
};

const { instance } = await WebAssembly.instantiate(bytes, { wasi_snapshot_preview1: wasi });
const ex = instance.exports;
memRef = ex.memory;
if (typeof ex._initialize === 'function') ex._initialize();

const dec = new TextDecoder();
const readStr = (ptr, len) => dec.decode(new Uint8Array(ex.memory.buffer, ptr, len));

const levels = ex.farm_level_count();
ex.farm_load_level(0);
const snap0 = JSON.parse(readStr(ex.farm_get_snapshot_json(), ex.farm_get_snapshot_json_len()));
const track = JSON.parse(readStr(ex.farm_get_track_json(), ex.farm_get_track_json_len()));

const firstCarId = snap0.cars[0].id;
const dispatched = ex.farm_tap_car(firstCarId);
for (let i = 0; i < 240; i++) ex.farm_update(1 / 60);
const snap1 = JSON.parse(readStr(ex.farm_get_snapshot_json(), ex.farm_get_snapshot_json_len()));
const events = JSON.parse(readStr(ex.farm_poll_events_json(), ex.farm_poll_events_json_len()));

console.log(`WASM smoke OK: size=${bytes.length}B, levels=${levels}, trackPts=${track.points.length}, dispatched=${dispatched}, fruits ${snap0.remainingFruits}->${snap1.remainingFruits}, events=${events.length}`);
if (levels !== 3 || dispatched !== 1 || snap1.remainingFruits !== 28 || events.length < 10) {
  throw new Error('Unexpected WASM simulation outcome!');
}
