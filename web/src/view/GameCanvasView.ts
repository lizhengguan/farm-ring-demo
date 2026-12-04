import {
  CarSize,
  CarSnapshot,
  CarState,
  Dir,
  PropType,
  WorldSnapshot
} from '../core-bridge/WasmCoreClient';
import { EffectLayer } from './EffectLayer';
import { ISkinProvider } from './ISkinProvider';
import { LayoutViewMapper, Rect } from './LayoutViewMapper';

function roundRectPath(ctx: CanvasRenderingContext2D, r: Rect, radius: number): void {
  const rad = Math.min(radius, r.w * 0.5, r.h * 0.5);
  ctx.beginPath();
  ctx.moveTo(r.x + rad, r.y);
  ctx.arcTo(r.x + r.w, r.y, r.x + r.w, r.y + r.h, rad);
  ctx.arcTo(r.x + r.w, r.y + r.h, r.x, r.y + r.h, rad);
  ctx.arcTo(r.x, r.y + r.h, r.x, r.y, rad);
  ctx.arcTo(r.x, r.y, r.x + r.w, r.y, rad);
  ctx.closePath();
}

function easeOutCubic(t: number): number {
  return 1 - Math.pow(1 - t, 3);
}

// Pure View layer: renders WorldSnapshot & EffectLayer at 60fps high-DPI. Contains zero game rules.
export class GameCanvasView {
  private ctx: CanvasRenderingContext2D;
  private dpr = 1;
  private cssW = 440;
  private cssH = 660;
  private pulseClock = 0;

  constructor(
    private canvas: HTMLCanvasElement,
    private skin: ISkinProvider,
    public readonly mapper: LayoutViewMapper,
    private effects: EffectLayer
  ) {
    const context = canvas.getContext('2d');
    if (!context) throw new Error('2D Canvas context unavailable');
    this.ctx = context;
  }

  resize(snap: WorldSnapshot): void {
    const rect = this.canvas.getBoundingClientRect();
    this.cssW = Math.max(300, Math.floor(rect.width));
    this.cssH = Math.max(460, Math.floor(rect.height));
    this.dpr = Math.min(2, window.devicePixelRatio || 1);

    if (this.canvas.width !== Math.floor(this.cssW * this.dpr) ||
        this.canvas.height !== Math.floor(this.cssH * this.dpr)) {
      this.canvas.width = Math.floor(this.cssW * this.dpr);
      this.canvas.height = Math.floor(this.cssH * this.dpr);
    }
    this.mapper.update(this.cssW, this.cssH, snap);
  }

  render(
    snap: WorldSnapshot,
    dt: number,
    armedProp: PropType | null,
    hoveredCarId: number
  ): void {
    this.pulseClock += dt;
    this.resize(snap);

    const ctx = this.ctx;
    ctx.save();
    ctx.scale(this.dpr, this.dpr);

    this.drawBackground(ctx);
    this.drawRoadAndFruitRings(ctx, snap);
    this.drawCenterCounterBadge(ctx, snap);
    this.drawTrackCars(ctx, snap);
    this.drawWaitingSlotBar(ctx, snap, armedProp);
    this.drawParkingLot(ctx, snap, armedProp, hoveredCarId);
    this.effects.renderOverlay(ctx, this.skin, snap, this.mapper);

    ctx.restore();
  }

  private drawBackground(ctx: CanvasRenderingContext2D): void {
    const bg = this.skin.backgroundImage();
    if (bg) {
      // Cover-fit portrait farm background cleanly
      const scale = Math.max(this.cssW / bg.width, this.cssH / bg.height);
      const dw = bg.width * scale;
      const dh = bg.height * scale;
      ctx.drawImage(bg, (this.cssW - dw) * 0.5, (this.cssH - dh) * 0.5, dw, dh);
    } else {
      ctx.fillStyle = '#f5efe2';
      ctx.fillRect(0, 0, this.cssW, this.cssH);
    }
  }

  private drawRoadAndFruitRings(ctx: CanvasRenderingContext2D, snap: WorldSnapshot): void {
    // 1) Draw soft contact shadow under the Ω road + road sprite 路线.png
    const road = this.skin.roadImage();
    if (road) {
      ctx.save();
      ctx.shadowColor = 'rgba(54, 48, 36, 0.20)';
      ctx.shadowBlur = 10;
      ctx.shadowOffsetY = 4;
      const rr = this.mapper.roadRect;
      ctx.drawImage(road, rr.x, rr.y, rr.w, rr.h);
      ctx.restore();

      // Subtle dashed lane divider along road ramps for polished depth
      this.drawRoadEntryArrows(ctx);
    }

    // 2) Draw concentric fruit rings from outer ring -> inner ring for natural 3D depth overlap
    const basePx = this.mapper.fruitBasePx(snap.sectors);
    const cellsByRing: typeof snap.cells[] = Array.from({ length: snap.rings }, () => []);
    for (const c of snap.cells) {
      if (c.ring >= 0 && c.ring < snap.rings) {
        cellsByRing[c.ring].push(c);
      }
    }

    // Subtle soft ring shadow tray underneath occupied cells
    for (let r = snap.rings - 1; r >= 0; r--) {
      for (const cell of cellsByRing[r]) {
        const pt = this.mapper.logicToScreen(cell.x, cell.y);
        const sz = basePx * cell.scale;

        // Subtle recessed coaster spot on ring 0 so cleared holes read clearly
        if (r === 0) {
          ctx.fillStyle = 'rgba(130, 114, 88, 0.14)';
          ctx.beginPath();
          ctx.arc(pt.x, pt.y + 2, sz * 0.36, 0, Math.PI * 2);
          ctx.fill();
        }

        if (!cell.fruit) continue;

        const refillAnim = this.effects.getActiveRefillAnim(cell.fruit.id);
        if (refillAnim) {
          this.effects.renderFruitRefillOverride(ctx, refillAnim, basePx, this.skin);
          continue;
        }

        const img = this.skin.fruitImage(cell.fruit.color);
        if (img) {
          ctx.save();
          ctx.translate(pt.x, pt.y);
          ctx.rotate(cell.rot);
          ctx.shadowColor = 'rgba(50, 38, 22, 0.25)';
          ctx.shadowBlur = 4;
          ctx.shadowOffsetY = 3;
          // Subtle warm highlight rim on inner collectable fruits
          ctx.drawImage(img, -sz * 0.5, -sz * 0.5, sz, sz);
          ctx.restore();
        }
      }
    }
  }

  private drawRoadEntryArrows(ctx: CanvasRenderingContext2D): void {
    // Draw small subtle directional chevrons on entry/exit ramps so direction reads at a glance
    const pts: Array<{ lx: number; ly: number; ang: number }> = [
      { lx: -4.2, ly: 2.86, ang: -0.52 },
      { lx: -3.2, ly: 2.30, ang: -0.52 },
      { lx: 3.2, ly: 2.30, ang: 0.52 },
      { lx: 4.2, ly: 2.86, ang: 0.52 }
    ];
    ctx.save();
    ctx.strokeStyle = 'rgba(255, 255, 255, 0.42)';
    ctx.lineWidth = 2.4;
    ctx.lineCap = 'round';
    ctx.lineJoin = 'round';
    for (const p of pts) {
      const s = this.mapper.logicToScreen(p.lx, p.ly);
      ctx.save();
      ctx.translate(s.x, s.y);
      ctx.rotate(p.ang);
      ctx.beginPath();
      ctx.moveTo(-4, -5);
      ctx.lineTo(3, 0);
      ctx.lineTo(-4, 5);
      ctx.stroke();
      ctx.restore();
    }
    ctx.restore();
  }

  private drawCenterCounterBadge(ctx: CanvasRenderingContext2D, snap: WorldSnapshot): void {
    const r = this.mapper.counterBadgeRect;
    const flash = this.effects.getSlotFlashAlpha();

    ctx.save();
    // 3D pill shadow
    ctx.fillStyle = flash > 0.1 ? '#a82323' : '#26449e';
    roundRectPath(ctx, { x: r.x, y: r.y + 3, w: r.w, h: r.h }, 11);
    ctx.fill();

    // Pill body
    const grad = ctx.createLinearGradient(r.x, r.y, r.x, r.y + r.h);
    if (flash > 0.1) {
      grad.addColorStop(0, '#ff6868');
      grad.addColorStop(1, '#d93232');
    } else {
      grad.addColorStop(0, '#4f86f7');
      grad.addColorStop(1, '#2f5fd6');
    }
    ctx.fillStyle = grad;
    roundRectPath(ctx, r, 11);
    ctx.fill();
    ctx.lineWidth = 2.2;
    ctx.strokeStyle = '#ffffff';
    ctx.stroke();

    // Count text ("2/5")
    const canExpand = snap.slotCap < snap.slotMaxCap;
    const textX = canExpand ? r.x + (r.w - this.mapper.plusButtonRect.w - 4) * 0.5 : r.x + r.w * 0.5;
    ctx.fillStyle = '#ffffff';
    ctx.font = `bold ${Math.max(14, Math.floor(r.h * 0.56))}px PoetsenOne, sans-serif`;
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    ctx.fillText(`${snap.slotUsed}/${snap.slotCap}`, textX, r.y + r.h * 0.52);

    // Green '+' expand button when below maxSlots
    if (canExpand) {
      const pr = this.mapper.plusButtonRect;
      ctx.fillStyle = '#4ad649';
      roundRectPath(ctx, pr, 7);
      ctx.fill();
      ctx.lineWidth = 1.6;
      ctx.strokeStyle = '#ffffff';
      ctx.stroke();

      ctx.strokeStyle = '#ffffff';
      ctx.lineWidth = 2.8;
      ctx.lineCap = 'round';
      const cx = pr.x + pr.w * 0.5;
      const cy = pr.y + pr.h * 0.5;
      const arm = pr.w * 0.27;
      ctx.beginPath();
      ctx.moveTo(cx - arm, cy);
      ctx.lineTo(cx + arm, cy);
      ctx.moveTo(cx, cy - arm);
      ctx.lineTo(cx, cy + arm);
      ctx.stroke();
    }
    ctx.restore();
  }

  private drawTrackCars(ctx: CanvasRenderingContext2D, snap: WorldSnapshot): void {
    // Draw ExitingLot, OnTrack, Leaving, and docking-to-slot (InSlot with phase < 1) cars
    const active = snap.cars
      .filter(
        (c) =>
          c.state === CarState.ExitingLot ||
          c.state === CarState.OnTrack ||
          c.state === CarState.Leaving ||
          (c.state === CarState.InSlot && c.phase < 0.99)
      )
      .sort((a, b) => a.ty - b.ty);

    const entry = this.mapper.logicToScreen(-5.4, 3.55);
    const exitEnd = this.mapper.logicToScreen(5.4, 3.55);

    for (const car of active) {
      let x = 0;
      let y = 0;
      let heading = car.heading;
      let scale = 1;
      let alpha = 1;

      if (car.state === CarState.ExitingLot) {
        const info = this.effects.getExitOriginInfo(car.id);
        const origin = info?.pt ?? this.mapper.parkingCarCenter(car);
        const t = easeOutCubic(car.phase);

        if (car.ufo) {
          // UFO tractor-beam high arc lift
          x = origin.x + (entry.x - origin.x) * t;
          y = origin.y + (entry.y - origin.y) * t - Math.sin(car.phase * Math.PI) * 58;
          heading = car.phase >= 0.95 ? -0.52 : Math.atan2(entry.y - origin.y, entry.x - origin.x);
          scale = 1 + Math.sin(car.phase * Math.PI) * 0.16;
        } else {
          // Smooth quadratic Bezier pull-out: first glides along vehicle's own arrow dir,
          // then curves cleanly onto the left diagonal entry ramp.
          const dir = info?.dir ?? car.dir;
          const pullDist = info?.fromSlot ? this.mapper.unitPx * 1.1 : this.mapper.parkingCellSize * 1.65;
          let ctrlX = origin.x;
          let ctrlY = origin.y;
          if (info?.fromSlot) {
            ctrlX = (origin.x + entry.x) * 0.5 - 24;
            ctrlY = Math.min(origin.y, entry.y) - 24;
          } else if (dir === Dir.Up) {
            ctrlY -= pullDist;
          } else if (dir === Dir.Down) {
            ctrlY += pullDist;
          } else if (dir === Dir.Left) {
            ctrlX -= pullDist;
          } else {
            ctrlX += pullDist;
          }

          const u = 1 - t;
          x = u * u * origin.x + 2 * u * t * ctrlX + t * t * entry.x;
          y = u * u * origin.y + 2 * u * t * ctrlY + t * t * entry.y;
          const dx = 2 * u * (ctrlX - origin.x) + 2 * t * (entry.x - ctrlX);
          const dy = 2 * u * (ctrlY - origin.y) + 2 * t * (entry.y - ctrlY);
          // Align cleanly with entry ramp heading (-0.52 rad) when approaching or waiting at entry
          heading = car.phase >= 0.94 ? -0.52 : Math.atan2(dy, dx);
          scale = 0.94 + 0.06 * t;
        }
      } else if (car.state === CarState.OnTrack) {
        const pt = this.mapper.logicToScreen(car.tx, car.ty);
        x = pt.x;
        y = pt.y;
      } else if (car.state === CarState.InSlot) {
        // Smooth docking flight from right exit ramp into target waiting slot well
        const dst = this.mapper.slotCenter(Math.max(0, car.slot));
        const t = easeOutCubic(car.phase);
        x = exitEnd.x + (dst.x - exitEnd.x) * t;
        y = exitEnd.y + (dst.y - exitEnd.y) * t - Math.sin(car.phase * Math.PI) * 24;
        heading = t > 0.72 ? -Math.PI * 0.5 : Math.atan2(dst.y - exitEnd.y, dst.x - exitEnd.x);
        scale = 1 - 0.16 * t;
      } else if (car.state === CarState.Leaving) {
        // Stay strictly on C++ track centerline (TrackSystem glides s forward at 1.45x)
        // with a celebratory pop & clean fadeout — zero off-track lateral drift!
        const pt = this.mapper.logicToScreen(car.tx, car.ty);
        x = pt.x;
        y = pt.y - Math.sin(car.phase * Math.PI) * 10;
        scale = 1 + car.phase * 0.14;
        alpha = Math.max(0, 1 - Math.max(0, (car.phase - 0.35) / 0.65));
      }

      this.drawVehicleSprite(ctx, car, x, y, heading, scale, alpha, true);
    }
  }

  private drawVehicleSprite(
    ctx: CanvasRenderingContext2D,
    car: CarSnapshot,
    x: number,
    y: number,
    heading: number,
    scale: number,
    alpha: number,
    showRemainBadge: boolean
  ): void {
    const img = this.skin.carImageByHeading(car.color, car.size, heading);
    const sizeFactor = car.size === CarSize.Large ? 1.56 : car.size === CarSize.Medium ? 1.34 : 1.12;
    const maxDim = this.mapper.unitPx * 1.15 * sizeFactor * scale;

    ctx.save();
    ctx.globalAlpha = alpha;
    ctx.shadowColor = 'rgba(30, 28, 20, 0.32)';
    ctx.shadowBlur = 7;
    ctx.shadowOffsetY = 4;

    if (img) {
      const ratio = Math.min(maxDim / img.width, maxDim / img.height);
      const dw = img.width * ratio;
      const dh = img.height * ratio;
      ctx.drawImage(img, x - dw * 0.5, y - dh * 0.5, dw, dh);
    } else {
      ctx.fillStyle = this.skin.colorHex(car.color);
      ctx.beginPath();
      ctx.arc(x, y, maxDim * 0.3, 0, Math.PI * 2);
      ctx.fill();
    }

    if (showRemainBadge) {
      const remain = Math.max(0, car.cap - car.loaded);
      this.drawCapacityPill(ctx, x, y - maxDim * 0.34, remain, car.color);
    }
    ctx.restore();
  }

  private drawCapacityPill(
    ctx: CanvasRenderingContext2D,
    x: number,
    y: number,
    remain: number,
    colorId: number
  ): void {
    const r = 11;
    ctx.save();
    ctx.shadowColor = 'rgba(0,0,0,0.28)';
    ctx.shadowBlur = 3;
    ctx.shadowOffsetY = 1.5;
    ctx.fillStyle = '#ffffff';
    ctx.beginPath();
    ctx.arc(x, y, r, 0, Math.PI * 2);
    ctx.fill();
    ctx.lineWidth = 2;
    ctx.strokeStyle = this.skin.colorHex(colorId);
    ctx.stroke();

    ctx.shadowColor = 'transparent';
    ctx.fillStyle = '#24292f';
    ctx.font = 'bold 12px PoetsenOne, sans-serif';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    ctx.fillText(String(remain), x, y + 0.5);
    ctx.restore();
  }

  private drawWaitingSlotBar(
    ctx: CanvasRenderingContext2D,
    snap: WorldSnapshot,
    armedProp: PropType | null
  ): void {
    const bar = this.mapper.slotBarRect;
    const flash = this.effects.getSlotFlashAlpha();

    ctx.save();
    // Recessed wooden/stone tray for waiting slots
    ctx.fillStyle = flash > 0.1 ? 'rgba(255, 92, 92, 0.25)' : 'rgba(189, 169, 134, 0.45)';
    roundRectPath(ctx, bar, 16);
    ctx.fill();
    ctx.lineWidth = 2;
    ctx.strokeStyle = flash > 0.1 ? '#ff4d4d' : 'rgba(155, 132, 95, 0.55)';
    ctx.stroke();

    const pulse = 0.5 + 0.5 * Math.sin(this.pulseClock * 5.2);

    for (let i = 0; i < this.mapper.slotRects.length; i++) {
      const sr = this.mapper.slotRects[i];
      const carId = snap.slots[i] ?? 0;
      const car = carId > 0 ? snap.cars.find((c) => c.id === carId) : undefined;
      const isDocking = Boolean(car && car.state === CarState.InSlot && car.phase < 0.99);
      const isWaiting = Boolean(car && car.state === CarState.InSlot && car.phase >= 0.99);
      const isRocketTarget = armedProp === PropType.Rocket && isWaiting;
      const isMatchReady = isWaiting && Boolean(car?.canGo);

      // Slot well
      ctx.fillStyle = isWaiting ? '#fffdf8' : 'rgba(143, 123, 91, 0.26)';
      roundRectPath(ctx, sr, 12);
      ctx.fill();

      if (isRocketTarget) {
        ctx.lineWidth = 2.6;
        ctx.strokeStyle = `rgba(255, 96, 42, ${0.65 + 0.35 * pulse})`;
        ctx.stroke();
      } else if (isDocking) {
        // Soft warm ring showing where the incoming vehicle is docking
        ctx.lineWidth = 2.4;
        ctx.strokeStyle = `rgba(255, 193, 7, ${0.55 + 0.45 * pulse})`;
        ctx.stroke();
      } else if (isMatchReady) {
        // Pulsing green ring signals "inner ring has matching fruits -> click to relaunch!"
        ctx.lineWidth = 2.6;
        ctx.strokeStyle = `rgba(46, 204, 113, ${0.55 + 0.45 * pulse})`;
        ctx.stroke();
      } else {
        ctx.lineWidth = 1.5;
        ctx.strokeStyle = 'rgba(130, 110, 78, 0.38)';
        ctx.stroke();
      }

      if (isWaiting && car) {
        const img = this.skin.carImageByDir(car.color, car.size, Dir.Up);
        const cx = sr.x + sr.w * 0.5;
        const cy = sr.y + sr.h * 0.52;
        if (img) {
          const ratio = Math.min((sr.w - 8) / img.width, (sr.h - 8) / img.height);
          const dw = img.width * ratio;
          const dh = img.height * ratio;
          ctx.drawImage(img, cx - dw * 0.5, cy - dh * 0.5, dw, dh);
        }
        const remain = Math.max(0, car.cap - car.loaded);
        this.drawCapacityPill(ctx, sr.x + sr.w - 9, sr.y + 9, remain, car.color);
      } else if (car && (car.state === CarState.ExitingLot || car.state === CarState.OnTrack)) {
        // Subtle "in transit" badge showing this slot belongs to an active road car
        ctx.fillStyle = this.skin.colorHex(car.color);
        ctx.globalAlpha = 0.32;
        roundRectPath(ctx, { x: sr.x + 6, y: sr.y + 6, w: sr.w - 12, h: sr.h - 12 }, 8);
        ctx.fill();
        ctx.globalAlpha = 1;
        ctx.fillStyle = '#5c4b32';
        ctx.font = 'bold 10px "Microsoft YaHei", sans-serif';
        ctx.textAlign = 'center';
        ctx.textBaseline = 'middle';
        ctx.fillText('在途', sr.x + sr.w * 0.5, sr.y + sr.h * 0.5);
      }
    }
    ctx.restore();
  }

  private drawParkingLot(
    ctx: CanvasRenderingContext2D,
    snap: WorldSnapshot,
    armedProp: PropType | null,
    hoveredCarId: number
  ): void {
    const deck = this.mapper.parkingDeckRect;

    ctx.save();
    // Parking lot deck floor
    ctx.fillStyle = '#e7dbc3';
    roundRectPath(ctx, deck, 18);
    ctx.fill();
    ctx.lineWidth = 2.5;
    ctx.strokeStyle = '#cab794';
    ctx.stroke();

    // Subtle stall grid lines
    const cs = this.mapper.parkingCellSize;
    const ox = this.mapper.parkingOriginX;
    const oy = this.mapper.parkingOriginY;
    ctx.strokeStyle = 'rgba(164, 143, 108, 0.28)';
    ctx.lineWidth = 1;
    for (let x = 0; x <= snap.parkingCols; x++) {
      ctx.beginPath();
      ctx.moveTo(ox + x * cs, oy);
      ctx.lineTo(ox + x * cs, oy + snap.parkingRows * cs);
      ctx.stroke();
    }
    for (let y = 0; y <= snap.parkingRows; y++) {
      ctx.beginPath();
      ctx.moveTo(ox, oy + y * cs);
      ctx.lineTo(ox + snap.parkingCols * cs, oy + y * cs);
      ctx.stroke();
    }

    // Draw parked cars top-to-bottom for clean 3D depth
    const parked = snap.cars
      .filter((c) => c.state === CarState.Parked)
      .sort((a, b) => a.gy - b.gy || a.gx - b.gx);

    const shuffleScale = this.effects.getShufflePopScale();
    const pulse = 0.5 + 0.5 * Math.sin(this.pulseClock * 5.5);

    for (const car of parked) {
      const r = this.mapper.parkingCarRect(car);
      const bump = this.effects.getBumpOffset(car.id);
      const cx = r.x + r.w * 0.5 + bump.x;
      const cy = r.y + r.h * 0.5 + bump.y;

      const isTargetable =
        armedProp === PropType.Ufo || armedProp === PropType.Rocket;
      const isHovered = hoveredCarId === car.id;
      const hoverScale = isHovered ? 1.045 : 1.0;

      // Subtle occupied-footprint mat so multi-cell blocking stalls are crystal clear
      ctx.save();
      ctx.fillStyle = 'rgba(138, 118, 86, 0.14)';
      roundRectPath(ctx, { x: r.x + bump.x + 2, y: r.y + bump.y + 2, w: r.w - 4, h: r.h - 4 }, 9);
      ctx.fill();
      ctx.restore();

      // Target-selection highlight when UFO or Rocket is armed
      if (isTargetable) {
        ctx.save();
        ctx.fillStyle =
          armedProp === PropType.Ufo
            ? `rgba(42, 206, 255, ${0.14 + 0.14 * pulse})`
            : `rgba(255, 107, 53, ${0.14 + 0.14 * pulse})`;
        ctx.strokeStyle =
          armedProp === PropType.Ufo
            ? `rgba(26, 178, 255, ${0.65 + 0.35 * pulse})`
            : `rgba(255, 92, 42, ${0.65 + 0.35 * pulse})`;
        ctx.lineWidth = 2.4;
        roundRectPath(ctx, { x: r.x + bump.x, y: r.y + bump.y, w: r.w, h: r.h }, 10);
        ctx.fill();
        ctx.stroke();
        ctx.restore();
      } else if (isHovered && car.canGo) {
        ctx.save();
        ctx.fillStyle = 'rgba(255, 255, 255, 0.32)';
        roundRectPath(ctx, r, 10);
        ctx.fill();
        ctx.restore();
      }

      const img = this.skin.carImageByDir(car.color, car.size, car.dir);
      ctx.save();
      ctx.shadowColor = 'rgba(54, 42, 24, 0.30)';
      ctx.shadowBlur = isHovered ? 9 : 5;
      ctx.shadowOffsetY = isHovered ? 5 : 3;

      const sc = hoverScale * shuffleScale;
      let drawnW = r.w * 0.85;
      let drawnH = r.h * 0.85;
      if (img) {
        // Fit generously to stall while preserving crisp 3D vehicle proportions
        const allowW = car.gw > car.gh ? r.w * 0.96 : r.w * 1.12;
        const allowH = car.gh > car.gw ? r.h * 0.96 : r.h * 1.12;
        const ratio = Math.min(allowW / img.width, allowH / img.height) * sc;
        drawnW = img.width * ratio;
        drawnH = img.height * ratio;
        ctx.drawImage(img, cx - drawnW * 0.5, cy - drawnH * 0.5, drawnW, drawnH);
      } else {
        ctx.fillStyle = this.skin.colorHex(car.color);
        roundRectPath(ctx, r, 8);
        ctx.fill();
      }
      ctx.restore();

      // Anchor capacity pill directly to the actual drawn vehicle body (never detached!)
      const remain = Math.max(0, car.cap - car.loaded);
      const badgeX = cx + drawnW * 0.30;
      const badgeY = cy + drawnH * 0.30;
      this.drawCapacityPill(ctx, badgeX, badgeY, remain, car.color);
    }

    ctx.restore();
  }
}
