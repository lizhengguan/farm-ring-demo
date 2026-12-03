import { CarSize, Dir, PropType } from '../core-bridge/WasmCoreClient';

// Decouples logical ColorId / CarSize / PropType from concrete art file paths (Farm一测 ISkinProvider).
export interface ISkinProvider {
  preload(colorsInUse: number[]): Promise<void>;
  fruitImage(colorId: number): HTMLImageElement | null;
  carImageByHeading(colorId: number, size: CarSize, headingRad: number): HTMLImageElement | null;
  carImageByDir(colorId: number, size: CarSize, dir: Dir): HTMLImageElement | null;
  roadImage(): HTMLImageElement | null;
  backgroundImage(): HTMLImageElement | null;
  propImage(prop: PropType): HTMLImageElement | null;
  colorHex(colorId: number): string;
}

// Verified 1:1 visual mapping between ColorId, 水果资源_1..9.png, and Gameitems_盒子 colors
const FRUIT_FILE_BY_COLOR: Record<number, string> = {
  1: '水果资源_8.png', // 红草莓
  2: '水果资源_6.png', // 橙橘子
  3: '水果资源_4.png', // 黄柠檬
  4: '水果资源_9.png', // 亮绿青苹果
  5: '水果资源_5.png', // 蓝莓
  6: '水果资源_2.png', // 紫葡萄
  7: '水果资源_3.png', // 粉火龙果
  8: '水果资源_7.png', // 深绿西瓜
  9: '水果资源_1.png'  // 蜜桃
};

const CAR_COLOR_NAME: Record<number, string> = {
  0: '彩色',
  1: '红',
  2: '橙',
  3: '黄',
  4: '绿',
  5: '蓝',
  6: '紫',
  7: '粉',
  8: '青',
  9: '咖'
};

const COLOR_HEX: Record<number, string> = {
  0: '#ff66cc',
  1: '#ef3340',
  2: '#ff8a1e',
  3: '#ffd21f',
  4: '#5fd024',
  5: '#2574f5',
  6: '#8f2de2',
  7: '#f5389c',
  8: '#1fb69a',
  9: '#f38c6d'
};

const SIZE_NAME: Record<CarSize, string> = {
  [CarSize.Small]: '小',
  [CarSize.Medium]: '中',
  [CarSize.Large]: '大'
};

// Clockwise 8 compass directions starting from 0 rad (+X right) in screen space (+Y down)
const EIGHT_DIRS = ['右', '右下', '下', '左下', '左', '左上', '上', '右上'] as const;

const DIR_TO_CN: Record<Dir, string> = {
  [Dir.Up]: '上',
  [Dir.Right]: '右',
  [Dir.Down]: '下',
  [Dir.Left]: '左'
};

export class AssetSkinProvider implements ISkinProvider {
  private cache = new Map<string, HTMLImageElement>();

  private loadImage(url: string): Promise<HTMLImageElement | null> {
    const existing = this.cache.get(url);
    if (existing) return Promise.resolve(existing);

    return new Promise((resolve) => {
      const img = new Image();
      img.onload = () => {
        this.cache.set(url, img);
        resolve(img);
      };
      img.onerror = () => {
        console.warn('Missing asset:', url);
        resolve(null);
      };
      img.src = url;
    });
  }

  private spriteUrl(filename: string): string {
    return `./assets/sprites/${encodeURIComponent(filename)}`;
  }

  async preload(colorsInUse: number[]): Promise<void> {
    const urls: string[] = [
      this.spriteUrl('路线.png'),
      './assets/generated/bg_farm.jpg',
      './assets/generated/prop_ufo.png',
      './assets/generated/prop_rocket.png',
      './assets/generated/prop_shuffle.png'
    ];

    for (const c of colorsInUse) {
      const f = FRUIT_FILE_BY_COLOR[c];
      if (f) urls.push(this.spriteUrl(f));

      const cnColor = CAR_COLOR_NAME[c];
      if (!cnColor) continue;
      for (const size of [CarSize.Small, CarSize.Medium, CarSize.Large]) {
        for (const d of EIGHT_DIRS) {
          urls.push(this.spriteUrl(`Gameitems_盒子_${SIZE_NAME[size]}_${d}_${cnColor}.png`));
        }
      }
    }

    await Promise.all(urls.map((u) => this.loadImage(u)));
  }

  fruitImage(colorId: number): HTMLImageElement | null {
    const f = FRUIT_FILE_BY_COLOR[colorId];
    return f ? this.cache.get(this.spriteUrl(f)) ?? null : null;
  }

  carImageByHeading(colorId: number, size: CarSize, headingRad: number): HTMLImageElement | null {
    const cnColor = CAR_COLOR_NAME[colorId] ?? '绿';
    // Quantize heading into 8 compass sectors (45 deg each)
    let angle = headingRad;
    while (angle < 0) angle += Math.PI * 2;
    const octant = Math.round((angle / (Math.PI * 2)) * 8) % 8;
    const dirCn = EIGHT_DIRS[octant];
    const url = this.spriteUrl(`Gameitems_盒子_${SIZE_NAME[size]}_${dirCn}_${cnColor}.png`);
    return this.cache.get(url) ?? null;
  }

  carImageByDir(colorId: number, size: CarSize, dir: Dir): HTMLImageElement | null {
    const cnColor = CAR_COLOR_NAME[colorId] ?? '绿';
    const url = this.spriteUrl(`Gameitems_盒子_${SIZE_NAME[size]}_${DIR_TO_CN[dir]}_${cnColor}.png`);
    return this.cache.get(url) ?? null;
  }

  roadImage(): HTMLImageElement | null {
    return this.cache.get(this.spriteUrl('路线.png')) ?? null;
  }

  backgroundImage(): HTMLImageElement | null {
    return this.cache.get('./assets/generated/bg_farm.jpg') ?? null;
  }

  propImage(prop: PropType): HTMLImageElement | null {
    const map: Record<PropType, string> = {
      [PropType.Ufo]: './assets/generated/prop_ufo.png',
      [PropType.Rocket]: './assets/generated/prop_rocket.png',
      [PropType.Shuffle]: './assets/generated/prop_shuffle.png'
    };
    return this.cache.get(map[prop]) ?? null;
  }

  colorHex(colorId: number): string {
    return COLOR_HEX[colorId] ?? '#88cc44';
  }
}
