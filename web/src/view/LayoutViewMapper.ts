import { CarSnapshot, TrackData, WorldSnapshot } from '../core-bridge/WasmCoreClient';

export interface Rect {
  x: number;
  y: number;
  w: number;
  h: number;
}

export interface Point {
  x: number;
  y: number;
}

// Maps C++17 logical units (1.0 unit = 100 px in 路线.png space, origin at Ω loop center)
// onto the responsive Canvas viewport with strict alignment and zero visual clipping.
export class LayoutViewMapper {
  width = 440;
  height = 660;

  // Board / Track coordinate transform
  originX = 220;
  originY = 195;
  unitPx = 36;

  // Road sprite 路线.png (1414x658) pixel center measured at (697.5, 244.0)
  roadRect: Rect = { x: 0, y: 0, w: 0, h: 0 };

  // Center x/5 + pill button rect (sits cleanly inside Ω inner hole)
  counterBadgeRect: Rect = { x: 0, y: 0, w: 0, h: 0 };
  plusButtonRect: Rect = { x: 0, y: 0, w: 0, h: 0 };

  // Waiting slots bar
  slotBarRect: Rect = { x: 0, y: 0, w: 0, h: 0 };
  slotRects: Rect[] = [];

  // Parking lot deck
  parkingDeckRect: Rect = { x: 0, y: 0, w: 0, h: 0 };
  parkingCellSize = 42;
  parkingOriginX = 0;
  parkingOriginY = 0;
  private entryLogic: Point = { x: -5.4, y: 3.55 };
  private exitLogic: Point = { x: 5.4, y: 3.55 };

  update(canvasWidth: number, canvasHeight: number, snap: WorldSnapshot): void {
    this.width = canvasWidth;
    this.height = canvasHeight;

    // 1) Upper Board Zone (~50% of canvas height)
    const boardZoneTop = 8;
    const boardZoneH = Math.floor(canvasHeight * 0.49);

    // Compute maximal logical extent of outer fruit ring + road ramps
    const outerExtentX = snap.rings >= 4 ? 6.10 : 5.80;
    const outerTopY = snap.rings >= 4 ? 5.75 : 5.20;
    const outerBottomY = 3.85;

    const unitByW = (canvasWidth - 22) / (outerExtentX * 2);
    const unitByH = (boardZoneH - 14) / (outerTopY + outerBottomY);
    this.unitPx = Math.max(20, Math.min(unitByW, unitByH));

    this.originX = canvasWidth * 0.5;
    this.originY = boardZoneTop + outerTopY * this.unitPx + 6;

    // Road sprite 路线.png (1414 x 658) has loop center at (697.5, 244.0) with 100 px = 1 unit
    const roadScale = this.unitPx / 100;
    this.roadRect = {
      x: this.originX - 697.5 * roadScale,
      y: this.originY - 244.0 * roadScale,
      w: 1414 * roadScale,
      h: 658 * roadScale
    };

    // Counter badge ("2/5 +") right inside the Ω central open plaza
    const badgeW = Math.max(82, this.unitPx * 2.45);
    const badgeH = Math.max(30, this.unitPx * 0.90);
    this.counterBadgeRect = {
      x: this.originX - badgeW * 0.5,
      y: this.originY + this.unitPx * 0.12 - badgeH * 0.5,
      w: badgeW,
      h: badgeH
    };
    const plusSize = badgeH - 8;
    this.plusButtonRect = {
      x: this.counterBadgeRect.x + this.counterBadgeRect.w - plusSize - 5,
      y: this.counterBadgeRect.y + 4,
      w: plusSize,
      h: plusSize
    };

    // 2) Waiting Slot Bar (middle strip right beneath the Ω road ramps)
    const slotTop = Math.max(
      this.roadRect.y + this.roadRect.h - this.unitPx * 0.08,
      boardZoneTop + boardZoneH + 2
    );
    const slotH = Math.min(58, Math.max(46, Math.floor(canvasHeight * 0.088)));
    const slotBarPadX = 14;
    this.slotBarRect = {
      x: slotBarPadX,
      y: slotTop,
      w: canvasWidth - slotBarPadX * 2,
      h: slotH
    };

    this.slotRects = [];
    const cap = Math.max(1, snap.slotCap);
    const innerPad = 10;
    const gap = cap > 5 ? 6 : 8;
    const availW = this.slotBarRect.w - innerPad * 2 - gap * (cap - 1);
    const sW = Math.min(58, availW / cap);
    const sH = slotH - 10;
    const totalW = sW * cap + gap * (cap - 1);
    const startX = this.slotBarRect.x + (this.slotBarRect.w - totalW) * 0.5;
    for (let i = 0; i < cap; i++) {
      this.slotRects.push({
        x: startX + i * (sW + gap),
        y: this.slotBarRect.y + (slotH - sH) * 0.5,
        w: sW,
        h: sH
      });
    }

    // 3) Parking Lot Deck (lower zone)
    const deckTop = this.slotBarRect.y + this.slotBarRect.h + 10;
    const deckBottom = canvasHeight - 10;
    const deckPadX = 14;
    this.parkingDeckRect = {
      x: deckPadX,
      y: deckTop,
      w: canvasWidth - deckPadX * 2,
      h: Math.max(120, deckBottom - deckTop)
    };

    const gridPad = 12;
    const cellW = (this.parkingDeckRect.w - gridPad * 2) / Math.max(1, snap.parkingCols);
    const cellH = (this.parkingDeckRect.h - gridPad * 2) / Math.max(1, snap.parkingRows);
    this.parkingCellSize = Math.floor(Math.min(cellW, cellH));

    const gridTotalW = this.parkingCellSize * snap.parkingCols;
    const gridTotalH = this.parkingCellSize * snap.parkingRows;
    this.parkingOriginX = this.parkingDeckRect.x + (this.parkingDeckRect.w - gridTotalW) * 0.5;
    this.parkingOriginY = this.parkingDeckRect.y + (this.parkingDeckRect.h - gridTotalH) * 0.5;
  }

  logicToScreen(lx: number, ly: number): Point {
    return {
      x: this.originX + lx * this.unitPx,
      y: this.originY + ly * this.unitPx
    };
  }

  setTrack(track: TrackData): void {
    if (track.points.length >= 2) {
      const first = track.points[0];
      const last = track.points[track.points.length - 1];
      this.entryLogic = { x: first[0], y: first[1] };
      this.exitLogic = { x: last[0], y: last[1] };
    }
  }

  trackEntryPoint(): Point {
    return this.logicToScreen(this.entryLogic.x, this.entryLogic.y);
  }

  trackExitPoint(): Point {
    return this.logicToScreen(this.exitLogic.x, this.exitLogic.y);
  }

  fruitBasePx(sectors: number): number {
    // Guarantees crisp separation between adjacent fruits in Ring 0 across 12 and 16 sectors
    const arcLen = 3.08 * (216 * Math.PI / 180);
    const spacingUnits = arcLen / Math.max(1, sectors - 1);
    return Math.min(this.unitPx * 0.78, spacingUnits * this.unitPx * 0.86);
  }

  parkingCarRect(car: CarSnapshot): Rect {
    const pad = 2;
    return {
      x: this.parkingOriginX + car.gx * this.parkingCellSize + pad,
      y: this.parkingOriginY + car.gy * this.parkingCellSize + pad,
      w: car.gw * this.parkingCellSize - pad * 2,
      h: car.gh * this.parkingCellSize - pad * 2
    };
  }

  parkingCarCenter(car: CarSnapshot): Point {
    const r = this.parkingCarRect(car);
    return { x: r.x + r.w * 0.5, y: r.y + r.h * 0.5 };
  }

  slotCenter(slotIndex: number): Point {
    const r = this.slotRects[slotIndex] ?? this.slotRects[0];
    if (!r) return { x: this.originX, y: this.slotBarRect.y + this.slotBarRect.h * 0.5 };
    return { x: r.x + r.w * 0.5, y: r.y + r.h * 0.5 };
  }

  hitTestPoint(px: number, py: number, r: Rect): boolean {
    return px >= r.x && px <= r.x + r.w && py >= r.y && py <= r.y + r.h;
  }
}
