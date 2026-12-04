import {
  BlockReason,
  CarState,
  EventType,
  GameEvent,
  GameResult,
  PropType,
  WasmCoreClient,
  WorldSnapshot
} from '../core-bridge/WasmCoreClient';
import { AudioService } from '../infra/AudioService';
import { EffectLayer } from '../view/EffectLayer';
import { GameCanvasView } from '../view/GameCanvasView';
import { ISkinProvider } from '../view/ISkinProvider';

// Controller layer (MVC): converts View touch/click inputs into C++ WASM Commands,
// manages the single authoritative gameplayTimeScale (1x / 2x), level flow modals, and demo recording.
export class GameController {
  private currentLevelIdx = 0;
  private snap!: WorldSnapshot;
  private gameplayTimeScale = 1.0;
  private armedProp: PropType | null = null;
  private hoveredCarId = 0;
  private lastRafMs = 0;
  private toastTimeout: number | null = null;
  private modalShownResult: GameResult = GameResult.Playing;

  // Built-in 60fps Canvas video recorder for easy Farm二测 deliverable recording
  private mediaRecorder: MediaRecorder | null = null;
  private recordedChunks: BlobPart[] = [];

  constructor(
    private core: WasmCoreClient,
    private view: GameCanvasView,
    private effects: EffectLayer,
    private skin: ISkinProvider,
    private audio: AudioService,
    private canvas: HTMLCanvasElement
  ) {}

  async start(): Promise<void> {
    this.bindUi();
    await this.loadLevel(0);
    this.lastRafMs = performance.now();
    requestAnimationFrame((t) => this.loop(t));
  }

  async loadLevel(index: number): Promise<void> {
    const count = this.core.levelCount();
    this.currentLevelIdx = ((index % count) + count) % count;
    this.armedProp = null;
    this.modalShownResult = GameResult.Playing;
    this.effects.reset();

    this.core.loadLevel(this.currentLevelIdx);
    const sel = document.getElementById('sel-refill') as HTMLSelectElement | null;
    if (sel) this.core.setRefillMode(Number(sel.value));

    this.snap = this.core.getSnapshot();
    const colors = new Set<number>([0]);
    for (const c of this.snap.cells) if (c.fruit) colors.add(c.fruit.color);
    for (const car of this.snap.cars) colors.add(car.color);
    await this.skin.preload([...colors]);

    this.hideAllModals();
    this.syncHud();
    this.syncArmedBanner();
  }

  private loop(nowMs: number): void {
    const rawDt = Math.min(0.05, Math.max(0, (nowMs - this.lastRafMs) / 1000));
    this.lastRafMs = nowMs;

    // Single timeScale source: logic and gameplay animations accelerate strictly together
    const scaledDt = rawDt * this.gameplayTimeScale;
    const prevSnap = this.snap;

    this.core.update(scaledDt);
    this.snap = this.core.getSnapshot();
    const events = this.core.pollEvents();
    this.processEvents(events, prevSnap);

    this.effects.update(scaledDt, this.snap, this.view.mapper);
    this.view.render(this.snap, scaledDt, this.armedProp, this.hoveredCarId);
    this.syncHud();

    requestAnimationFrame((t) => this.loop(t));
  }

  private processEvents(events: GameEvent[], prevSnap: WorldSnapshot): void {
    let playedRefill = false;
    for (const ev of events) {
      this.effects.onEvent(ev, prevSnap, this.snap, this.view.mapper, this.skin);

      switch (ev.type) {
        case EventType.CarBlocked:
          this.audio.playBlocked();
          if (ev.blockReason === BlockReason.SlotFull) {
            this.showToast('候车位已满！可点候车车重发或点 + 扩容');
          } else {
            this.showToast('前方有车阻挡，请先移走挡路车辆');
          }
          break;
        case EventType.CarExitLot:
          if (this.snap.cars.find((c) => c.id === ev.car)?.ufo) {
            this.audio.playUfo();
          } else {
            this.audio.playDispatch();
          }
          break;
        case EventType.FruitCollected:
          this.audio.playCollect();
          break;
        case EventType.FruitMoved:
          if (!playedRefill) {
            this.audio.playRefill();
            playedRefill = true;
          }
          break;
        case EventType.CarLeaveTrack:
          this.audio.playFullLeave();
          break;
        case EventType.PropUsed:
          if (ev.propType === PropType.Rocket) this.audio.playRocket();
          else if (ev.propType === PropType.Shuffle) this.audio.playShuffle();
          break;
        case EventType.LevelWin:
          this.audio.playWin();
          this.openWinModal();
          break;
        case EventType.LevelFail:
          this.audio.playFail();
          this.openFailModal();
          break;
        case EventType.LevelRevived:
          this.hideAllModals();
          this.modalShownResult = GameResult.Playing;
          this.showToast('已扩容复活，继续收集！');
          break;
        default:
          break;
      }
    }
  }

  private handleCanvasPointer(clientX: number, clientY: number, isClick: boolean): void {
    const rect = this.canvas.getBoundingClientRect();
    const px = clientX - rect.left;
    const py = clientY - rect.top;
    const m = this.view.mapper;

    // Hover detection for parking cars
    let hitParkedCarId = 0;
    for (let i = this.snap.cars.length - 1; i >= 0; i--) {
      const car = this.snap.cars[i];
      if (car.state === CarState.Parked && m.hitTestPoint(px, py, m.parkingCarRect(car))) {
        hitParkedCarId = car.id;
        break;
      }
    }
    this.hoveredCarId = hitParkedCarId;
    if (!isClick) return;

    const prevSnap = this.snap;

    // 1) Check center '+' expand slot button
    if (this.snap.slotCap < this.snap.slotMaxCap && m.hitTestPoint(px, py, m.plusButtonRect)) {
      this.audio.playClick();
      if (this.core.expandSlot()) {
        this.snap = this.core.getSnapshot();
        this.processEvents(this.core.pollEvents(), prevSnap);
        this.showToast(`候车位已扩容至 ${this.snap.slotCap} 个`);
      }
      return;
    }

    // 2) Check waiting slot click
    for (let i = 0; i < m.slotRects.length; i++) {
      if (m.hitTestPoint(px, py, m.slotRects[i])) {
        const carId = this.snap.slots[i] ?? 0;
        const car = carId > 0 ? this.snap.cars.find((c) => c.id === carId) : undefined;
        if (car && car.state === CarState.InSlot) {
          if (this.armedProp === PropType.Rocket) {
            this.executeArmedProp(car.id);
            return;
          }
          if (this.armedProp === PropType.Ufo) {
            this.showToast('飞碟道具请选择下方停车场的车辆');
            return;
          }
          this.effects.recordExitOrigin(car.id, m.slotCenter(i), true, car.dir);
          this.core.tapSlot(i);
          this.snap = this.core.getSnapshot();
          this.processEvents(this.core.pollEvents(), prevSnap);
        }
        return;
      }
    }

    // 3) Check parking lot car click
    if (hitParkedCarId > 0) {
      if (this.armedProp === PropType.Ufo || this.armedProp === PropType.Rocket) {
        this.executeArmedProp(hitParkedCarId);
        return;
      }
      const car = this.snap.cars.find((c) => c.id === hitParkedCarId);
      if (car) this.effects.recordExitOrigin(car.id, m.parkingCarCenter(car), false, car.dir);
      this.core.tapCar(hitParkedCarId);
      this.snap = this.core.getSnapshot();
      this.processEvents(this.core.pollEvents(), prevSnap);
    }
  }

  private executeArmedProp(targetCarId: number): void {
    if (this.armedProp === null) return;
    const prop = this.armedProp;
    const prevSnap = this.snap;
    const ok = this.core.useProp(prop, targetCarId, -1);
    this.snap = this.core.getSnapshot();
    this.processEvents(this.core.pollEvents(), prevSnap);
    if (ok) {
      this.armedProp = null;
      this.syncArmedBanner();
    } else if (prop === PropType.Ufo && this.snap.slotUsed >= this.snap.slotCap) {
      this.showToast('候车位已满，无法吊车上轨');
    }
  }

  private onPropClicked(prop: PropType): void {
    this.audio.playClick();
    if (prop === PropType.Shuffle) {
      this.armedProp = null;
      this.syncArmedBanner();
      const prevSnap = this.snap;
      const ok = this.core.useProp(PropType.Shuffle, 0, -1);
      this.snap = this.core.getSnapshot();
      this.processEvents(this.core.pollEvents(), prevSnap);
      if (ok) this.showToast('已重新排列停车场车辆颜色');
      else this.showToast('当前无可重排的同规格车辆');
      return;
    }

    if (this.armedProp === prop) {
      this.armedProp = null;
    } else {
      this.armedProp = prop;
    }
    this.syncArmedBanner();
  }

  private syncArmedBanner(): void {
    const banner = document.getElementById('armed-banner')!;
    const text = document.getElementById('armed-text')!;
    const ufoBtn = document.getElementById('prop-ufo')!;
    const rocketBtn = document.getElementById('prop-rocket')!;

    ufoBtn.classList.toggle('armed', this.armedProp === PropType.Ufo);
    rocketBtn.classList.toggle('armed', this.armedProp === PropType.Rocket);

    if (this.armedProp === PropType.Ufo) {
      text.textContent = '🛸 飞碟已就绪：点击停车场任意车辆无视阻挡吊上轨道';
      banner.classList.remove('hidden');
    } else if (this.armedProp === PropType.Rocket) {
      text.textContent = '🚀 火箭已就绪：点击停车场或候车位车辆直接爆破清障';
      banner.classList.remove('hidden');
    } else {
      banner.classList.add('hidden');
    }
  }

  private syncHud(): void {
    const s = this.snap;
    document.getElementById('hud-level-name')!.textContent = s.levelName;
    document.getElementById('hud-level-sub')!.textContent = s.levelSubtitle.split('·')[0].trim();

    const collected = Math.max(0, s.initialFruits - s.remainingFruits);
    const pct = s.initialFruits > 0 ? (collected / s.initialFruits) * 100 : 0;
    (document.getElementById('hud-progress-fill') as HTMLElement).style.width = `${pct.toFixed(1)}%`;
    document.getElementById('hud-progress-text')!.textContent = `${collected} / ${s.initialFruits}`;

    const setProp = (id: string, badgeId: string, count: number) => {
      const btn = document.getElementById(id) as HTMLButtonElement;
      btn.disabled = count <= 0 || s.result !== GameResult.Playing;
      document.getElementById(badgeId)!.textContent = String(count);
    };
    setProp('prop-ufo', 'badge-ufo', s.props.ufo);
    setProp('prop-rocket', 'badge-rocket', s.props.rocket);
    setProp('prop-shuffle', 'badge-shuffle', s.props.shuffle);
  }

  private openWinModal(): void {
    if (this.modalShownResult === GameResult.Win) return;
    this.modalShownResult = GameResult.Win;
    const stats = document.getElementById('win-stats')!;
    stats.textContent = `完成 ${this.snap.levelName} · 共收果蔬 ${this.snap.initialFruits} 个 · 操作 ${this.snap.moves} 步`;
    const nextBtn = document.getElementById('btn-win-next')!;
    nextBtn.textContent = this.currentLevelIdx + 1 < this.core.levelCount() ? '下一关 →' : '从第1关重玩';
    document.getElementById('modal-win')!.classList.remove('hidden');
  }

  private openFailModal(): void {
    if (this.modalShownResult === GameResult.Fail) return;
    this.modalShownResult = GameResult.Fail;
    const revBtn = document.getElementById('btn-fail-revive')!;
    revBtn.textContent =
      this.snap.slotCap < this.snap.slotMaxCap ? '扩容复活 (+1位)' : '火箭清槽复活';
    document.getElementById('modal-fail')!.classList.remove('hidden');
  }

  private hideAllModals(): void {
    document.getElementById('modal-levels')!.classList.add('hidden');
    document.getElementById('modal-win')!.classList.add('hidden');
    document.getElementById('modal-fail')!.classList.add('hidden');
  }

  private openLevelSelect(): void {
    const list = document.getElementById('level-list')!;
    list.innerHTML = '';
    const labels = [
      { title: 'Level 1 · 阳光果园', tag: '3环·36果·入门' },
      { title: 'Level 2 · 丰收路口', tag: '3环·48果·博弈' },
      { title: 'Level 3 · 缤纷庄园', tag: '4环·64果·挑战' }
    ];
    for (let i = 0; i < this.core.levelCount(); i++) {
      const btn = document.createElement('button');
      btn.className = `level-item-btn${i === this.currentLevelIdx ? ' current' : ''}`;
      const info = labels[i] ?? { title: `Level ${i + 1}`, tag: '' };
      btn.innerHTML = `<span>${info.title}</span><span style="font-size:11px;color:#6c7a60">${info.tag}</span>`;
      btn.onclick = () => {
        this.audio.playClick();
        void this.loadLevel(i);
      };
      list.appendChild(btn);
    }
    document.getElementById('modal-levels')!.classList.remove('hidden');
  }

  private showToast(msg: string): void {
    const el = document.getElementById('toast')!;
    el.textContent = msg;
    el.classList.remove('hidden');
    if (this.toastTimeout !== null) window.clearTimeout(this.toastTimeout);
    this.toastTimeout = window.setTimeout(() => el.classList.add('hidden'), 1800);
  }

  private toggleRecording(): void {
    const btn = document.getElementById('btn-record')!;
    if (this.mediaRecorder && this.mediaRecorder.state === 'recording') {
      this.mediaRecorder.stop();
      btn.classList.remove('recording');
      btn.textContent = '● 录屏';
      return;
    }

    if (typeof MediaRecorder === 'undefined' || !this.canvas.captureStream) {
      this.showToast('当前浏览器不支持 Canvas 录屏');
      return;
    }
    const stream = this.canvas.captureStream(60);
    const mime = MediaRecorder.isTypeSupported('video/webm;codecs=vp9')
      ? 'video/webm;codecs=vp9'
      : 'video/webm';
    this.recordedChunks = [];
    this.mediaRecorder = new MediaRecorder(stream, { mimeType: mime, videoBitsPerSecond: 4_500_000 });
    this.mediaRecorder.ondataavailable = (e) => {
      if (e.data.size > 0) this.recordedChunks.push(e.data);
    };
    this.mediaRecorder.onstop = () => {
      const blob = new Blob(this.recordedChunks, { type: mime });
      const url = URL.createObjectURL(blob);
      const a = document.createElement('a');
      a.href = url;
      a.download = `farm_ring_demo_level${this.snap.levelId}.webm`;
      a.click();
      URL.revokeObjectURL(url);
      this.showToast('运行视频已导出 (.webm)');
    };
    this.mediaRecorder.start();
    btn.classList.add('recording');
    btn.textContent = '■ 停止';
    this.showToast('开始录制 60fps 运行视频...');
  }

  private bindUi(): void {
    this.canvas.addEventListener('pointermove', (e) => this.handleCanvasPointer(e.clientX, e.clientY, false));
    this.canvas.addEventListener('pointerleave', () => { this.hoveredCarId = 0; });
    this.canvas.addEventListener('pointerdown', (e) => this.handleCanvasPointer(e.clientX, e.clientY, true));

    document.getElementById('prop-ufo')!.addEventListener('click', () => this.onPropClicked(PropType.Ufo));
    document.getElementById('prop-rocket')!.addEventListener('click', () => this.onPropClicked(PropType.Rocket));
    document.getElementById('prop-shuffle')!.addEventListener('click', () => this.onPropClicked(PropType.Shuffle));
    document.getElementById('btn-cancel-prop')!.addEventListener('click', () => {
      this.armedProp = null;
      this.syncArmedBanner();
    });

    const speedBtn = document.getElementById('btn-speed')!;
    speedBtn.addEventListener('click', () => {
      this.audio.playClick();
      this.gameplayTimeScale = this.gameplayTimeScale === 1.0 ? 2.0 : 1.0;
      speedBtn.textContent = `${this.gameplayTimeScale}x`;
      speedBtn.classList.toggle('active', this.gameplayTimeScale > 1.0);
    });

    const soundBtn = document.getElementById('btn-sound')!;
    soundBtn.addEventListener('click', () => {
      const muted = this.audio.toggleMute();
      soundBtn.textContent = muted ? '🔇' : '🔊';
    });

    document.getElementById('btn-restart')!.addEventListener('click', () => {
      this.audio.playClick();
      void this.loadLevel(this.currentLevelIdx);
    });
    document.getElementById('btn-levels')!.addEventListener('click', () => {
      this.audio.playClick();
      this.openLevelSelect();
    });
    document.getElementById('btn-close-levels')!.addEventListener('click', () => this.hideAllModals());

    document.getElementById('btn-win-replay')!.addEventListener('click', () => {
      this.audio.playClick();
      void this.loadLevel(this.currentLevelIdx);
    });
    document.getElementById('btn-win-next')!.addEventListener('click', () => {
      this.audio.playClick();
      void this.loadLevel(this.currentLevelIdx + 1);
    });
    document.getElementById('btn-fail-retry')!.addEventListener('click', () => {
      this.audio.playClick();
      void this.loadLevel(this.currentLevelIdx);
    });
    document.getElementById('btn-fail-revive')!.addEventListener('click', () => {
      this.audio.playClick();
      const prevSnap = this.snap;
      this.core.revive();
      this.snap = this.core.getSnapshot();
      this.processEvents(this.core.pollEvents(), prevSnap);
    });

    document.getElementById('sel-refill')!.addEventListener('change', (e) => {
      const mode = Number((e.target as HTMLSelectElement).value);
      this.core.setRefillMode(mode);
      const names = ['按圈层轮末(原文)', '逐扇区轮末', '逐扇区即时'];
      this.showToast(`已热切换补位策略: ${names[mode] ?? ''}`);
    });

    document.getElementById('btn-record')!.addEventListener('click', () => this.toggleRecording());
  }
}
