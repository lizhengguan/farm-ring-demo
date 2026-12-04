// TypeScript bridge to the compiled C++17 libfarm_core WebAssembly module (farm_core.wasm).
// Zero gameplay rules live in TypeScript: all logic executes inside C++17 WASM.

export const enum CarState {
  Parked = 0,
  ExitingLot = 1,
  OnTrack = 2,
  InSlot = 3,
  Leaving = 4,
  Gone = 5
}

export const enum Dir {
  Up = 0,
  Right = 1,
  Down = 2,
  Left = 3
}

export const enum CarSize {
  Small = 0,
  Medium = 1,
  Large = 2
}

export const enum PropType {
  Ufo = 0,
  Rocket = 1,
  Shuffle = 2
}

export const enum GameResult {
  Playing = 0,
  Win = 1,
  Fail = 2
}

export const enum EventType {
  CarBlocked = 0,
  CarExitLot = 1,
  CarEnterTrack = 2,
  CarToSlot = 3,
  CarLeaveTrack = 4,
  FruitCollected = 5,
  FruitMoved = 6,
  FruitSpawned = 7,
  SlotChanged = 8,
  PropUsed = 9,
  CarsShuffled = 10,
  LevelWin = 11,
  LevelFail = 12,
  LevelRevived = 13
}

export const enum BlockReason {
  None = 0,
  BlockedCar = 1,
  SlotFull = 2,
  Invalid = 3
}

export interface FruitSnapshot {
  id: number;
  color: number;
  settling: boolean;
  readyAt: number;
}

export interface CellSnapshot {
  id: number;
  ring: number;
  sector: number;
  x: number;
  y: number;
  scale: number;
  rot: number;
  fruit: FruitSnapshot | null;
}

export interface CarSnapshot {
  id: number;
  color: number;
  size: CarSize;
  cap: number;
  loaded: number;
  state: CarState;
  gx: number;
  gy: number;
  gw: number;
  gh: number;
  dir: Dir;
  slot: number;
  s: number;
  tx: number;
  ty: number;
  heading: number;
  phase: number;
  ufo: boolean;
  canGo: boolean;
}

export interface WorldSnapshot {
  levelId: number;
  levelName: string;
  levelSubtitle: string;
  now: number;
  alpha: number;
  result: GameResult;
  refillMode: number;
  moves: number;
  remainingFruits: number;
  initialFruits: number;
  rings: number;
  sectors: number;
  parkingCols: number;
  parkingRows: number;
  slotUsed: number;
  slotCap: number;
  slotMaxCap: number;
  slots: number[];
  props: { ufo: number; rocket: number; shuffle: number };
  cells: CellSnapshot[];
  cars: CarSnapshot[];
}

export interface GameEvent {
  type: EventType;
  car: number;
  otherCar: number;
  fruit: number;
  fromCell: number;
  toCell: number;
  color: number;
  ringDepth: number;
  slotIndex: number;
  slotUsed: number;
  slotCap: number;
  propType: PropType;
  blockReason: BlockReason;
  viaProp: boolean;
  duration: number;
  delay: number;
}

export interface TrackData {
  length: number;
  isLoop: boolean;
  arcStartS?: number;
  arcEndS?: number;
  points: [number, number][];
}

interface FarmWasmExports {
  memory: WebAssembly.Memory;
  _initialize?: () => void;
  farm_level_count: () => number;
  farm_load_level: (idx: number) => void;
  farm_set_refill_mode: (mode: number) => void;
  farm_update: (dt: number) => void;
  farm_tap_car: (carId: number) => number;
  farm_tap_slot: (slotIndex: number) => number;
  farm_use_prop: (propType: number, targetCarId: number, targetCellId: number) => number;
  farm_expand_slot: () => number;
  farm_revive: () => number;
  farm_get_track_json: () => number;
  farm_get_track_json_len: () => number;
  farm_get_snapshot_json: () => number;
  farm_get_snapshot_json_len: () => number;
  farm_poll_events_json: () => number;
  farm_poll_events_json_len: () => number;
}

export class WasmCoreClient {
  private exports!: FarmWasmExports;
  private decoder = new TextDecoder('utf-8');

  async init(wasmUrl = './wasm/farm_core.wasm'): Promise<void> {
    let memRef: WebAssembly.Memory | null = null;
    const getView = () => new DataView(memRef!.buffer);

    // Minimal WASI Preview 1 import table required by libc++ reactor module
    const wasiImports: Record<string, WebAssembly.ImportValue> = {
      args_sizes_get: (argcPtr: number, argvBufSizePtr: number) => {
        const dv = getView();
        dv.setUint32(argcPtr, 0, true);
        dv.setUint32(argvBufSizePtr, 0, true);
        return 0;
      },
      args_get: () => 0,
      environ_sizes_get: (countPtr: number, bufSizePtr: number) => {
        const dv = getView();
        dv.setUint32(countPtr, 0, true);
        dv.setUint32(bufSizePtr, 0, true);
        return 0;
      },
      environ_get: () => 0,
      clock_time_get: (_id: number, _precision: bigint, timePtr: number) => {
        const dv = getView();
        const ns = BigInt(Math.floor(performance.now() * 1e6));
        dv.setBigUint64(timePtr, ns, true);
        return 0;
      },
      fd_close: () => 0,
      fd_fdstat_get: () => 0,
      fd_prestat_get: () => 8, // EBADF
      fd_prestat_dir_name: () => 8,
      fd_seek: () => 0,
      fd_read: () => 0,
      fd_write: (_fd: number, iovsPtr: number, iovsLen: number, nwrittenPtr: number) => {
        const dv = getView();
        let written = 0;
        for (let i = 0; i < iovsLen; i++) {
          written += dv.getUint32(iovsPtr + i * 8 + 4, true);
        }
        dv.setUint32(nwrittenPtr, written, true);
        return 0;
      },
      proc_exit: (code: number) => {
        throw new Error(`WASM proc_exit(${code})`);
      },
      random_get: (bufPtr: number, bufLen: number) => {
        const bytes = new Uint8Array(memRef!.buffer, bufPtr, bufLen);
        crypto.getRandomValues(bytes);
        return 0;
      },
      sched_yield: () => 0
    };

    const resp = await fetch(wasmUrl);
    if (!resp.ok) {
      throw new Error(`Failed to fetch ${wasmUrl}: HTTP ${resp.status}`);
    }
    const bytes = await resp.arrayBuffer();
    const { instance } = await WebAssembly.instantiate(bytes, {
      wasi_snapshot_preview1: wasiImports
    });

    this.exports = instance.exports as unknown as FarmWasmExports;
    memRef = this.exports.memory;
    if (typeof this.exports._initialize === 'function') {
      this.exports._initialize();
    }
  }

  private readUtf8(ptr: number, len: number): string {
    const view = new Uint8Array(this.exports.memory.buffer, ptr, len);
    return this.decoder.decode(view);
  }

  levelCount(): number {
    return this.exports.farm_level_count();
  }

  loadLevel(index: number): void {
    this.exports.farm_load_level(index);
  }

  setRefillMode(mode: number): void {
    this.exports.farm_set_refill_mode(mode);
  }

  update(dt: number): void {
    this.exports.farm_update(dt);
  }

  tapCar(carId: number): boolean {
    return this.exports.farm_tap_car(carId) !== 0;
  }

  tapSlot(slotIndex: number): boolean {
    return this.exports.farm_tap_slot(slotIndex) !== 0;
  }

  useProp(propType: PropType, targetCarId = 0, targetCellId = -1): boolean {
    return this.exports.farm_use_prop(propType, targetCarId, targetCellId) !== 0;
  }

  expandSlot(): boolean {
    return this.exports.farm_expand_slot() !== 0;
  }

  revive(): boolean {
    return this.exports.farm_revive() !== 0;
  }

  getTrack(): TrackData {
    const ptr = this.exports.farm_get_track_json();
    const len = this.exports.farm_get_track_json_len();
    return JSON.parse(this.readUtf8(ptr, len)) as TrackData;
  }

  getSnapshot(): WorldSnapshot {
    const ptr = this.exports.farm_get_snapshot_json();
    const len = this.exports.farm_get_snapshot_json_len();
    return JSON.parse(this.readUtf8(ptr, len)) as WorldSnapshot;
  }

  pollEvents(): GameEvent[] {
    const ptr = this.exports.farm_poll_events_json();
    const len = this.exports.farm_poll_events_json_len();
    return JSON.parse(this.readUtf8(ptr, len)) as GameEvent[];
  }
}
