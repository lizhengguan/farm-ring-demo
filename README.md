# Farm Ring — 环形轨道果蔬挪车收集 Demo（Farm 二测交付工程）

基于 **Farm 一测架构方案** 实现的 **模式一（环形 Ω 轨道）** 可玩 Demo。

- **纯 C++17 核心逻辑层（`core/`）**：零渲染/零引擎依赖，同时编译为原生 Windows 可执行文件（`farm_tests.exe` 29 项单元测试、`level_validator.exe` 无头关卡守恒与自动求解器）与 **WebAssembly（`web/public/wasm/farm_core.wasm`，约 121 KB）**。
- **MVC 表现与控制层（`web/`）**：TypeScript + HTML5 Canvas 2D 高清 60fps 渲染，**零玩法逻辑冗余**——所有点击输入都以 `ICommand` 下发至 C++17 WASM 执行，View 仅消费 `WorldSnapshot` 与 `EventBus` 事件流。
- **美术与音效**：完整集成官方 `水果资源.zip`（Ω `路线.png`、9 种 3D 果蔬、240 张 8 方向 3D 车辆贴图）与 `font.zip` 卡通字体；缺失的 3 枚 3D 道具图标与俯视农场背景使用 AI 生图补齐并做透明去底；内置 Web Audio 合成音效与一键 60fps 演示视频录制（`.webm`）。

---

## 一、快速运行 Demo

### 方式 A：直接运行预构建静态版本（无需安装依赖，只需 Node.js）

```powershell
node scripts/serve_demo.mjs
```
浏览器打开输出地址 `http://127.0.0.1:4173/` 即可直接游玩（内部运行编译好的 C++17 `farm_core.wasm`）。

### 方式 B：Vite 开发模式运行 / 重新构建前端

```powershell
cd web
npm install
npm run dev      # 开发模式 http://127.0.0.1:5173/
npm run build    # TypeScript 严格校验 + 生产构建 web/dist/
```

---

## 二、编译与验证纯 C++17 核心层

### 1. 一键编译原生测试 + 无头关卡校验器 + WASM

```powershell
powershell -ExecutionPolicy Bypass -File scripts/build_core.ps1
```

也可以通过标准 **CMake**（支持 MSVC / g++ / clang++ / Zig）编译原生库与测试：

```powershell
cmake -B build
cmake --build build --config Release
ctest --test-dir build --output-on-failure
```

### 2. 运行 WebAssembly 端到端冒烟测试

```powershell
node tests/wasm_smoke.mjs
```

---

## 三、工程结构与交付文档索引

```text
farm-ring-demo/
├─ core/                  # 纯 C++17 核心逻辑层（libfarm_core，零引擎依赖）
│  ├─ base/               # Types.h, EventBus, IRandom(SeededRandom), TimingConfig
│  ├─ model/              # FruitModel, BoardModel, CarModel/CarRepository, RoadSlotModel
│  ├─ layout/             # ITrackPath, OmegaTrackPath, IBoardLayout, CircularLayout, LayoutFactory
│  ├─ rule/               # IRefillPolicy(RadialRing / ChainCompact), ISpawnSource, ParkingGridSource,
│  │                      # ICollectRule, ILoopEndPolicy, IGameRuleChecker
│  ├─ prop/               # IProp, PropRegistry (UfoProp / RocketProp / ShuffleProp)
│  ├─ command/            # ICommand (TapCar / TapSlotCar / UseProp / ExpandSlot / Revive)
│  ├─ system/             # Dispatch / Track / Collect / Refill / Slot / Prop / Rule
│  ├─ config/             # LevelConfig, BuiltinLevels (3 个已验可解关卡)
│  └─ GameWorld.h/.cpp    # Core 唯一门面（固定步长 1/60s + 帧间插值）
├─ bridge/                # wasm_bridge.cpp（极薄 C ABI -> farm_core.wasm）
├─ tests/                 # core_tests.cpp (29 项 C++ 单测) + wasm_smoke.mjs
├─ tools/                 # level_validator.cpp（无头容量守恒 + 自动求解器）
├─ web/                   # TypeScript + Vite + Canvas 2D MVC 表现层 + 预构建 dist/
├─ scripts/               # build_core.ps1, serve_demo.mjs
├─ CMakeLists.txt         # 跨平台标准 CMake 工程
└─ docs/                  # 二测全部配套文档
   ├─ 架构说明.md          # 模块职责、数据流、状态流、自补全规则、扩展点
   ├─ 扩展示例.md          # 新增第 4 种道具（RainbowProp 彩虹涂装）的完整改动清单
   ├─ 自评说明.md          # 已完成、未完成、风险与下一步计划
   └─ AI协作说明.md        # AI 参与环节、Agent 协同记录与四道人工/自动复核门禁
```

---

## 四、玩法操作与演示亮点

- **挪车出库**：点击下方停车场车辆，沿车身白箭头直线检测阻挡；被挡时撞击回弹，无遮挡且有空位时驶入 Ω 轨道收集内圈同色果蔬。
- **候车位与重发**：共享 5 车位（可点中央 `+` 扩容至 7 位）；未装满车辆停入候车位，内圈补出同色果蔬时候车位亮起绿色呼吸框，点击即可重发上轨。
- **3 个守恒道具**：**飞碟**（无视阻挡吊车上轨）、**火箭**（爆破目标车余量对应同色果蔬并清障，不破守恒）、**刷新**（重排同规格车辆颜色）。
- **策略热切换**：底部工具栏可实时切换 `IRefillPolicy`（按圈层轮末 / 逐扇区轮末 / 逐扇区即时），直观验证策略封装。
- **一键录屏**：点击右下角 `● 录屏` 可直接录制 60fps Canvas 运行视频并导出 `.webm`。
