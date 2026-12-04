import {
  BlockReason,
  CarSnapshot,
  Dir,
  EventType,
  GameEvent,
  PropType,
  WorldSnapshot
} from '../core-bridge/WasmCoreClient';
import { ISkinProvider } from './ISkinProvider';
import { LayoutViewMapper, Point } from './LayoutViewMapper';

interface FlyingFruit {
  color: number;
  startX: number;
  startY: number;
  targetCarId: number;
  trackLiveCar: boolean;
  lastTargetX: number;
  lastTargetY: number;
  elapsed: number;
  duration: number;
  size: number;
}

export interface ExitOriginInfo {
  pt: Point;
  fromSlot: boolean;
  dir: Dir;
}

interface RefillAnim {
  fruitId: number;
  color: number;
  fromX: number;
  fromY: number;
  toX: number;
  toY: number;
  fromScale: number;
  toScale: number;
  delay: number;
  elapsed: number;
  duration: number;
}

interface Particle {
  x: number;
  y: number;
  vx: number;
  vy: number;
  gravity: number;
  size: number;
  color: string;
  alpha: number;
  elapsed: number;
  life: number;
  rot: number;
  vrot: number;
  shape: 'circle' | 'rect' | 'star';
}

interface FloatingText {
  text: string;
  x: number;
  y: number;
  color: string;
  elapsed: number;
  life: number;
}

interface BumpAnim {
  carId: number;
  dx: number;
  dy: number;
  elapsed: number;
  duration: number;
}

interface RocketStrike {
  startX: number;
  startY: number;
  endX: number;
  endY: number;
  elapsed: number;
  duration: number;
}

interface UfoBeam {
  carId: number;
  elapsed: number;
  duration: number;
}

function easeOutCubic(t: number): number {
  return 1 - Math.pow(1 - t, 3);
}

function easeOutBack(t: number): number {
  const c1 = 1.70158;
  const c3 = c1 + 1;
  return 1 + c3 * Math.pow(t - 1, 3) + c1 * Math.pow(t - 1, 2);
}

export class EffectLayer {
  private flyingFruits: FlyingFruit[] = [];
  private refillAnims = new Map<number, RefillAnim>();
  private particles: Particle[] = [];
  private texts: FloatingText[] = [];
  private bumps = new Map<number, BumpAnim>();
  private rockets: RocketStrike[] = [];
  private ufoBeams = new Map<number, UfoBeam>();
  private exitOrigins = new Map<number, ExitOriginInfo>();
  private slotFlashTimer = 0;
  private shuffleAnimTimer = 0;

  reset(): void {
    this.flyingFruits = [];
    this.refillAnims.clear();
    this.particles = [];
    this.texts = [];
    this.bumps.clear();
    this.rockets = [];
    this.ufoBeams.clear();
    this.exitOrigins.clear();
    this.slotFlashTimer = 0;
    this.shuffleAnimTimer = 0;
  }

  recordExitOrigin(carId: number, pt: Point, fromSlot = false, dir: Dir = Dir.Up): void {
    this.exitOrigins.set(carId, { pt, fromSlot, dir });
  }

  getExitOriginInfo(carId: number): ExitOriginInfo | undefined {
    return this.exitOrigins.get(carId);
  }

  getExitOrigin(carId: number): Point | undefined {
    return this.exitOrigins.get(carId)?.pt;
  }

  getSlotFlashAlpha(): number {
    if (this.slotFlashTimer <= 0) return 0;
    return Math.abs(Math.sin(this.slotFlashTimer * 18)) * Math.min(1, this.slotFlashTimer * 2);
  }

  getShufflePopScale(): number {
    if (this.shuffleAnimTimer <= 0) return 1;
    const p = 1 - this.shuffleAnimTimer / 0.35;
    return 1 + Math.sin(p * Math.PI) * 0.16;
  }

  getBumpOffset(carId: number): Point {
    const b = this.bumps.get(carId);
    if (!b) return { x: 0, y: 0 };
    const t = Math.min(1, b.elapsed / b.duration);
    // Quick lunge out then spring back
    const mag = t < 0.35 ? (t / 0.35) : (1 - (t - 0.35) / 0.65) * Math.cos((t - 0.35) * Math.PI * 1.5);
    return { x: b.dx * mag, y: b.dy * mag };
  }

  getActiveRefillAnim(fruitId: number): RefillAnim | undefined {
    return this.refillAnims.get(fruitId);
  }

  getUfoBeam(carId: number): UfoBeam | undefined {
    return this.ufoBeams.get(carId);
  }

  onEvent(
    ev: GameEvent,
    prevSnap: WorldSnapshot | null,
    currSnap: WorldSnapshot,
    mapper: LayoutViewMapper,
    skin: ISkinProvider
  ): void {
    switch (ev.type) {
      case EventType.CarBlocked: {
        if (ev.blockReason === BlockReason.SlotFull) {
          this.slotFlashTimer = 0.75;
        } else if (ev.blockReason === BlockReason.BlockedCar) {
          const car = currSnap.cars.find((c) => c.id === ev.car);
          if (car) {
            let dx = 0;
            let dy = 0;
            if (car.dir === Dir.Up) dy = -12;
            else if (car.dir === Dir.Down) dy = 12;
            else if (car.dir === Dir.Left) dx = -12;
            else if (car.dir === Dir.Right) dx = 12;
            this.bumps.set(car.id, { carId: car.id, dx, dy, elapsed: 0, duration: 0.24 });
            const c = mapper.parkingCarCenter(car);
            this.spawnBurst(c.x + dx * 1.4, c.y + dy * 1.4, '#ffffff', 6, 'star');
          }
        }
        break;
      }

      case EventType.CarExitLot: {
        const prevCar = prevSnap?.cars.find((c) => c.id === ev.car);
        const currCar = currSnap.cars.find((c) => c.id === ev.car);
        if (prevCar) {
          const fromSlot = prevCar.slot >= 0 && prevCar.state === 3;
          const origin = fromSlot
            ? mapper.slotCenter(prevCar.slot)
            : mapper.parkingCarCenter(prevCar);
          this.exitOrigins.set(ev.car, { pt: origin, fromSlot, dir: prevCar.dir });
        }
        if (currCar?.ufo) {
          this.ufoBeams.set(ev.car, { carId: ev.car, elapsed: 0, duration: ev.duration || 0.55 });
        }
        break;
      }

      case EventType.CarEnterTrack: {
        this.exitOrigins.delete(ev.car);
        this.ufoBeams.delete(ev.car);
        break;
      }

      case EventType.FruitCollected: {
        const cell = currSnap.cells[ev.fromCell];
        const currCar = currSnap.cars.find((c) => c.id === ev.car);
        const prevCar = prevSnap?.cars.find((c) => c.id === ev.car);
        if (cell) {
          const start = mapper.logicToScreen(cell.x, cell.y);
          let target: Point;
          if (ev.viaProp) {
            // Rocket-blasted fruit flies toward the actual rocket-struck car (parking stall or slot),
            // never to the unused track ramp coordinate (-5.4, 3.55).
            if (prevCar) {
              target =
                prevCar.state === 3 && prevCar.slot >= 0
                  ? mapper.slotCenter(prevCar.slot)
                  : mapper.parkingCarCenter(prevCar);
            } else {
              target = start;
            }
          } else {
            target = currCar
              ? mapper.logicToScreen(currCar.tx, currCar.ty)
              : { x: mapper.originX, y: mapper.originY };
          }
          const size = mapper.fruitBasePx(currSnap.sectors) * cell.scale;
          this.flyingFruits.push({
            color: ev.color,
            startX: start.x,
            startY: start.y,
            targetCarId: ev.car,
            trackLiveCar: !ev.viaProp,
            lastTargetX: target.x,
            lastTargetY: target.y,
            elapsed: 0,
            duration: Math.max(0.16, ev.duration || 0.24),
            size
          });
          this.spawnBurst(start.x, start.y, ev.viaProp ? '#ff7b39' : skin.colorHex(ev.color), 7, ev.viaProp ? 'star' : 'circle');
          this.texts.push({
            text: ev.viaProp ? 'BOOM!' : '+1',
            x: start.x,
            y: start.y - 6,
            color: ev.viaProp ? '#ff6b35' : skin.colorHex(ev.color),
            elapsed: 0,
            life: 0.52
          });
        }
        break;
      }

      case EventType.FruitMoved: {
        const fromCell = currSnap.cells[ev.fromCell];
        const toCell = currSnap.cells[ev.toCell];
        if (fromCell && toCell) {
          const fromPt = mapper.logicToScreen(fromCell.x, fromCell.y);
          const toPt = mapper.logicToScreen(toCell.x, toCell.y);
          this.refillAnims.set(ev.fruit, {
            fruitId: ev.fruit,
            color: ev.color,
            fromX: fromPt.x,
            fromY: fromPt.y,
            toX: toPt.x,
            toY: toPt.y,
            fromScale: fromCell.scale,
            toScale: toCell.scale,
            delay: ev.delay,
            elapsed: 0,
            duration: Math.max(0.18, ev.duration || 0.30)
          });
        }
        break;
      }

      case EventType.CarLeaveTrack: {
        // Skip track-ramp starburst when cleared by RocketProp (PropUsed already renders blast at car)
        if (ev.viaProp) break;
        const car = currSnap.cars.find((c) => c.id === ev.car);
        if (car) {
          const pt = mapper.logicToScreen(car.tx, car.ty);
          this.spawnBurst(pt.x, pt.y, '#ffd84d', 14, 'star');
          this.texts.push({
            text: 'FULL!',
            x: pt.x,
            y: pt.y - 16,
            color: '#ffb700',
            elapsed: 0,
            life: 0.75
          });
        }
        break;
      }

      case EventType.PropUsed: {
        if (ev.propType === PropType.Rocket) {
          const prevCar = prevSnap?.cars.find((c) => c.id === ev.car);
          if (prevCar) {
            const pt =
              prevCar.state === 3 && prevCar.slot >= 0
                ? mapper.slotCenter(prevCar.slot)
                : mapper.parkingCarCenter(prevCar);
            this.rockets.push({
              startX: mapper.width + 30,
              startY: 30,
              endX: pt.x,
              endY: pt.y,
              elapsed: 0,
              duration: 0.38
            });
            this.spawnBurst(pt.x, pt.y, '#ff6b35', 18, 'star');
          }
        }
        break;
      }

      case EventType.CarsShuffled: {
        this.shuffleAnimTimer = 0.35;
        for (const car of currSnap.cars) {
          if (car.state === 0) {
            const pt = mapper.parkingCarCenter(car);
            this.spawnBurst(pt.x, pt.y, '#59c8ff', 4, 'star');
          }
        }
        break;
      }

      case EventType.LevelWin: {
        this.spawnConfetti(mapper.width, mapper.height);
        break;
      }

      default:
        break;
    }
  }

  private spawnBurst(x: number, y: number, color: string, count: number, shape: 'circle' | 'star'): void {
    for (let i = 0; i < count; i++) {
      const a = (Math.PI * 2 * i) / count + (Math.random() - 0.5) * 0.5;
      const spd = 65 + Math.random() * 110;
      this.particles.push({
        x,
        y,
        vx: Math.cos(a) * spd,
        vy: Math.sin(a) * spd - 35,
        gravity: 260,
        size: shape === 'star' ? 6 + Math.random() * 4 : 3.5 + Math.random() * 3.5,
        color,
        alpha: 1,
        elapsed: 0,
        life: 0.35 + Math.random() * 0.25,
        rot: Math.random() * Math.PI * 2,
        vrot: (Math.random() - 0.5) * 10,
        shape
      });
    }
  }

  private spawnConfetti(w: number, h: number): void {
    const palette = ['#ff4d6d', '#ffb703', '#38b000', '#00b4d8', '#9b5de5', '#ff7b00'];
    for (let i = 0; i < 65; i++) {
      this.particles.push({
        x: w * (0.15 + Math.random() * 0.7),
        y: h * 0.18 + (Math.random() - 0.5) * 40,
        vx: (Math.random() - 0.5) * 260,
        vy: -140 - Math.random() * 200,
        gravity: 340,
        size: 6 + Math.random() * 5,
        color: palette[i % palette.length],
        alpha: 1,
        elapsed: 0,
        life: 1.6 + Math.random() * 1.1,
        rot: Math.random() * Math.PI * 2,
        vrot: (Math.random() - 0.5) * 12,
        shape: 'rect'
      });
    }
  }

  update(dt: number, snap: WorldSnapshot, mapper: LayoutViewMapper): void {
    if (this.slotFlashTimer > 0) this.slotFlashTimer = Math.max(0, this.slotFlashTimer - dt);
    if (this.shuffleAnimTimer > 0) this.shuffleAnimTimer = Math.max(0, this.shuffleAnimTimer - dt);

    // Flying fruits track live car position cleanly (unless blasted by prop toward static target)
    this.flyingFruits = this.flyingFruits.filter((f) => {
      f.elapsed += dt;
      if (f.trackLiveCar) {
        const car = snap.cars.find((c) => c.id === f.targetCarId);
        if (car && (car.state === 2 || car.state === 4)) {
          const pt = mapper.logicToScreen(car.tx, car.ty);
          f.lastTargetX = pt.x;
          f.lastTargetY = pt.y;
        }
      }
      return f.elapsed < f.duration;
    });

    // Refill cascade animations
    for (const [fid, anim] of this.refillAnims.entries()) {
      anim.elapsed += dt;
      if (anim.elapsed >= anim.delay + anim.duration) {
        this.refillAnims.delete(fid);
      }
    }

    // Blocked car bumps
    for (const [cid, b] of this.bumps.entries()) {
      b.elapsed += dt;
      if (b.elapsed >= b.duration) this.bumps.delete(cid);
    }

    // UFO beams
    for (const [cid, beam] of this.ufoBeams.entries()) {
      beam.elapsed += dt;
      if (beam.elapsed >= beam.duration) this.ufoBeams.delete(cid);
    }

    // Rocket strikes
    this.rockets = this.rockets.filter((r) => {
      r.elapsed += dt;
      return r.elapsed < r.duration;
    });

    // Particles
    this.particles = this.particles.filter((p) => {
      p.elapsed += dt;
      p.vy += p.gravity * dt;
      p.x += p.vx * dt;
      p.y += p.vy * dt;
      p.rot += p.vrot * dt;
      p.alpha = Math.max(0, 1 - p.elapsed / p.life);
      return p.elapsed < p.life;
    });

    // Floating texts
    this.texts = this.texts.filter((t) => {
      t.elapsed += dt;
      t.y -= 38 * dt;
      return t.elapsed < t.life;
    });
  }

  renderFruitRefillOverride(
    ctx: CanvasRenderingContext2D,
    anim: RefillAnim,
    basePx: number,
    skin: ISkinProvider
  ): void {
    const rawT = (anim.elapsed - anim.delay) / anim.duration;
    const t = Math.max(0, Math.min(1, rawT));
    const eased = rawT <= 0 ? 0 : easeOutBack(t);
    const x = anim.fromX + (anim.toX - anim.fromX) * eased;
    const y = anim.fromY + (anim.toY - anim.fromY) * eased;
    const sc = anim.fromScale + (anim.toScale - anim.fromScale) * easeOutCubic(t);
    const bounce = t > 0.7 ? 1 + Math.sin(((t - 0.7) / 0.3) * Math.PI) * 0.1 : 1;
    const drawSize = basePx * sc * bounce;
    const img = skin.fruitImage(anim.color);
    if (img) {
      ctx.drawImage(img, x - drawSize * 0.5, y - drawSize * 0.5, drawSize, drawSize);
    }
  }

  renderOverlay(ctx: CanvasRenderingContext2D, skin: ISkinProvider, snap: WorldSnapshot, mapper: LayoutViewMapper): void {
    // 1) Flying fruits along elevated parabolic arcs
    for (const f of this.flyingFruits) {
      const t = Math.min(1, f.elapsed / f.duration);
      const e = easeOutCubic(t);
      const x = f.startX + (f.lastTargetX - f.startX) * e;
      const arcLift = Math.sin(t * Math.PI) * 44;
      const y = f.startY + (f.lastTargetY - f.startY) * e - arcLift;
      const sz = f.size * (1 - t * 0.45);
      const img = skin.fruitImage(f.color);
      if (img) {
        ctx.save();
        ctx.translate(x, y);
        ctx.rotate(t * Math.PI * 0.8);
        ctx.drawImage(img, -sz * 0.5, -sz * 0.5, sz, sz);
        ctx.restore();
      }
    }

    // 2) UFO tractor beam overlay
    for (const beam of this.ufoBeams.values()) {
      const car = snap.cars.find((c) => c.id === beam.carId);
      if (!car) continue;
      const orig = this.getExitOrigin(car.id) ?? mapper.parkingCarCenter(car);
      const entry = mapper.logicToScreen(-5.4, 3.55);
      const t = Math.min(1, beam.elapsed / beam.duration);
      const x = orig.x + (entry.x - orig.x) * easeOutCubic(t);
      const y = orig.y + (entry.y - orig.y) * easeOutCubic(t) - Math.sin(t * Math.PI) * 58;
      ctx.save();
      const grad = ctx.createLinearGradient(x, y - 55, x, y + 30);
      grad.addColorStop(0, 'rgba(62, 232, 255, 0.72)');
      grad.addColorStop(1, 'rgba(62, 232, 255, 0.0)');
      ctx.fillStyle = grad;
      ctx.beginPath();
      ctx.moveTo(x - 12, y - 48);
      ctx.lineTo(x + 12, y - 48);
      ctx.lineTo(x + 34, y + 26);
      ctx.lineTo(x - 34, y + 26);
      ctx.closePath();
      ctx.fill();
      const ufoImg = skin.propImage(PropType.Ufo);
      if (ufoImg) {
        ctx.drawImage(ufoImg, x - 26, y - 78, 52, 52);
      }
      ctx.restore();
    }

    // 3) Rocket strikes
    for (const r of this.rockets) {
      const t = Math.min(1, r.elapsed / r.duration);
      const e = easeOutCubic(t);
      const x = r.startX + (r.endX - r.startX) * e;
      const y = r.startY + (r.endY - r.startY) * e;
      const img = skin.propImage(PropType.Rocket);
      if (img) {
        ctx.save();
        ctx.translate(x, y);
        ctx.rotate(Math.atan2(r.endY - r.startY, r.endX - r.startX) + Math.PI * 0.25);
        ctx.drawImage(img, -28, -28, 56, 56);
        ctx.restore();
      }
    }

    // 4) Particles (juice drops, stars, confetti)
    for (const p of this.particles) {
      ctx.save();
      ctx.globalAlpha = p.alpha;
      ctx.translate(p.x, p.y);
      ctx.rotate(p.rot);
      ctx.fillStyle = p.color;
      if (p.shape === 'circle') {
        ctx.beginPath();
        ctx.arc(0, 0, p.size, 0, Math.PI * 2);
        ctx.fill();
      } else if (p.shape === 'rect') {
        ctx.fillRect(-p.size * 0.6, -p.size * 0.35, p.size * 1.2, p.size * 0.7);
      } else {
        ctx.beginPath();
        for (let k = 0; k < 5; k++) {
          const ang = (k * Math.PI * 2) / 5 - Math.PI / 2;
          const rOut = p.size;
          const rIn = p.size * 0.45;
          ctx.lineTo(Math.cos(ang) * rOut, Math.sin(ang) * rOut);
          ctx.lineTo(Math.cos(ang + Math.PI / 5) * rIn, Math.sin(ang + Math.PI / 5) * rIn);
        }
        ctx.closePath();
        ctx.fill();
      }
      ctx.restore();
    }

    // 5) Floating +1 / FULL! text
    for (const ft of this.texts) {
      const alpha = Math.max(0, 1 - ft.elapsed / ft.life);
      ctx.save();
      ctx.globalAlpha = alpha;
      ctx.font = 'bold 16px PoetsenOne, "Microsoft YaHei", sans-serif';
      ctx.textAlign = 'center';
      ctx.textBaseline = 'middle';
      ctx.lineWidth = 3.5;
      ctx.strokeStyle = '#ffffff';
      ctx.strokeText(ft.text, ft.x, ft.y);
      ctx.fillStyle = ft.color;
      ctx.fillText(ft.text, ft.x, ft.y);
      ctx.restore();
    }
  }
}
