import { GameController } from './controller/GameController';
import { WasmCoreClient } from './core-bridge/WasmCoreClient';
import { AudioService } from './infra/AudioService';
import { EffectLayer } from './view/EffectLayer';
import { GameCanvasView } from './view/GameCanvasView';
import { AssetSkinProvider } from './view/ISkinProvider';
import { LayoutViewMapper } from './view/LayoutViewMapper';

async function bootstrap(): Promise<void> {
  const core = new WasmCoreClient();
  await core.init('./wasm/farm_core.wasm');

  const skin = new AssetSkinProvider();
  const mapper = new LayoutViewMapper();
  const effects = new EffectLayer();
  const audio = new AudioService();

  const canvas = document.getElementById('game-canvas') as HTMLCanvasElement;
  const view = new GameCanvasView(canvas, skin, mapper, effects);
  const controller = new GameController(core, view, effects, skin, audio, canvas);

  await controller.start();
}

bootstrap().catch((err) => {
  console.error('Farm Ring bootstrap failed:', err);
  const toast = document.getElementById('toast');
  if (toast) {
    toast.textContent = `加载 C++17 WASM 失败: ${String(err)}`;
    toast.classList.remove('hidden');
  }
});
