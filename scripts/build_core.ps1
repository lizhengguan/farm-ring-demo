param(
    [string]$ZigExe = ""
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$buildDir = Join-Path $root 'build'
$wasmOutDir = Join-Path $root 'web\public\wasm'
New-Item -ItemType Directory -Force $buildDir | Out-Null
New-Item -ItemType Directory -Force $wasmOutDir | Out-Null

# Locate compiler (prefer explicit -ZigExe, then PATH zig, then local scratch Zig)
if (-not $ZigExe) {
    $cmd = Get-Command zig -ErrorAction SilentlyContinue
    if ($cmd) { $ZigExe = $cmd.Source }
}
if (-not $ZigExe) {
    $fallback = 'C:\Users\youlaitepc001\.gemini\antigravity\brain\7dc10c3a-7161-45ef-b289-439d980442ff\scratch\zig\zig-x86_64-windows-0.17.1\zig.exe'
    if (Test-Path $fallback) { $ZigExe = $fallback }
}
if (-not $ZigExe -or -not (Test-Path $ZigExe)) {
    throw "Zig C++17 compiler not found. Pass -ZigExe <path> or install zig / clang++ / g++."
}

$cacheRoot = Join-Path $env:TEMP 'farm-ring-zig-cache'
$env:ZIG_GLOBAL_CACHE_DIR = Join-Path $cacheRoot 'global'
$env:ZIG_LOCAL_CACHE_DIR  = Join-Path $cacheRoot 'local'
New-Item -ItemType Directory -Force $env:ZIG_GLOBAL_CACHE_DIR | Out-Null
New-Item -ItemType Directory -Force $env:ZIG_LOCAL_CACHE_DIR  | Out-Null

$coreSources = @(
    'core/base/EventBus.cpp',
    'core/model/BoardModel.cpp',
    'core/model/RoadSlotModel.cpp',
    'core/layout/OmegaTrackPath.cpp',
    'core/layout/CircularLayout.cpp',
    'core/rule/RadialRingRefill.cpp',
    'core/rule/ChainCompactRefill.cpp',
    'core/rule/ParkingGridSource.cpp',
    'core/system/TrackSystem.cpp',
    'core/prop/PropRegistry.cpp',
    'core/command/Commands.cpp',
    'core/config/BuiltinLevels.cpp',
    'core/GameWorld.cpp'
) | ForEach-Object { Join-Path $root $_ }

Write-Host "[1/3] Compiling native Windows C++17 unit tests (farm_tests.exe)..."
& $ZigExe c++ -std=c++17 -O2 -Wall -Wextra -I"$root" @coreSources (Join-Path $root 'tests/core_tests.cpp') -o (Join-Path $buildDir 'farm_tests.exe')
if ($LASTEXITCODE -ne 0) { throw "farm_tests build failed" }

Write-Host "[2/3] Compiling native Windows C++17 LevelValidator (level_validator.exe)..."
& $ZigExe c++ -std=c++17 -O2 -Wall -Wextra -I"$root" @coreSources (Join-Path $root 'tools/level_validator.cpp') -o (Join-Path $buildDir 'level_validator.exe')
if ($LASTEXITCODE -ne 0) { throw "level_validator build failed" }

Write-Host "[3/3] Compiling C++17 Core + Bridge to WebAssembly (farm_core.wasm)..."
$wasmExports = @(
    '-Wl,--export=farm_level_count',
    '-Wl,--export=farm_load_level',
    '-Wl,--export=farm_set_refill_mode',
    '-Wl,--export=farm_update',
    '-Wl,--export=farm_tap_car',
    '-Wl,--export=farm_tap_slot',
    '-Wl,--export=farm_use_prop',
    '-Wl,--export=farm_expand_slot',
    '-Wl,--export=farm_revive',
    '-Wl,--export=farm_get_track_json',
    '-Wl,--export=farm_get_track_json_len',
    '-Wl,--export=farm_get_snapshot_json',
    '-Wl,--export=farm_get_snapshot_json_len',
    '-Wl,--export=farm_poll_events_json',
    '-Wl,--export=farm_poll_events_json_len'
)
& $ZigExe c++ -std=c++17 -Os -target wasm32-wasi -mexec-model=reactor -fno-exceptions -ffunction-sections -fdata-sections -Wall -Wextra `
    -I"$root" @coreSources (Join-Path $root 'bridge/wasm_bridge.cpp') `
    '-Wl,--gc-sections' '-Wl,--strip-all' @wasmExports -o (Join-Path $wasmOutDir 'farm_core.wasm')
if ($LASTEXITCODE -ne 0) { throw "farm_core.wasm build failed" }

Write-Host "`nRunning native C++17 unit tests..."
& (Join-Path $buildDir 'farm_tests.exe')
if ($LASTEXITCODE -ne 0) { throw "farm_tests failed!" }

Write-Host "`nRunning headless C++17 LevelValidator..."
& (Join-Path $buildDir 'level_validator.exe')
if ($LASTEXITCODE -ne 0) { throw "level_validator failed!" }

$wasmSize = (Get-Item (Join-Path $wasmOutDir 'farm_core.wasm')).Length
Write-Host "`nSUCCESS! Built farm_tests.exe, level_validator.exe, and farm_core.wasm ($wasmSize bytes)"
