# Patch Inline TrackMotion

修复 Android 16 上 USB 数位板笔悬停导致手机触摸屏失效的 KernelSU 模块。

## 问题

连接 USB 数位板（如 UGEE Q6）后，笔悬停在屏幕上方时，手机触摸屏会停止响应手指触摸。Android 16 的 InputDispatcher 在检测到 stylus memento 后，会将所有后续非 stylus 事件标记为 "inconsistent" 并丢弃。

## 根因

使用 thin-LTO 构建的 ROM 中，`InputState::trackMotion` 被内联到 `InputDispatcher::enqueueDispatchEntryLocked` 中。标准 AOSP 代码会检查上一个事件是否来自 stylus、新事件是否不是 — 如果满足条件则返回 false（丢弃事件）。独立的 `trackMotion` 符号是死代码。

## 模块原理

在开机时 patch `enqueueDispatchEntryLocked` 中**内联的** `trackMotion`：

- **文件偏移 `0x22a798`**：`tbnz w0, #0x0, <丢弃路径>` → `NOP`
- 绕过 stylus-memento 一致性检查，允许手指触摸事件正常通过，不受笔悬停状态影响
- 语义等同于 `enable_multi_device_same_window_stream=true`（AOSP DeviceConfig flag）

## 兼容性

- Android 16 (Baklava)
- KernelSU Next
- **仅适用于** Infinity-X v3.12 UNOFFICIAL mondrian 构建
  - libinputflinger.so MD5: `377ebf35456887c041b51642fb2d060e`
- 其他 ROM/设备的文件偏移不同，使用前需要自己计算

## 安装

1. 从 [Releases](https://github.com/LanRhyme/patch-inline-trackmotion/releases) 下载 `patch-inline-trackmotion.zip`
2. 打开 KernelSU Next 管理器 → 模块 → 从存储安装 → 选择 zip
3. 重启手机

## 卸载

在 KernelSU Next 管理器中禁用或移除模块，然后重启。补丁仅在运行时生效，不修改 /system 分区。

## 工作原理

`service.sh` 在开机后等待 `sys.boot_completed=1`，然后运行一个静态编译的 ARM64 补丁二进制：

1. 查找 `system_server` 进程 PID
2. 在 `/proc/<pid>/maps` 中定位 `libinputflinger.so` 的 `r-xp` 段
3. 计算运行时地址：`r-xp基址 + (文件偏移 - 段内文件偏移)`
4. 使用 `ptrace(PTRACE_POKEDATA)` 写入 NOP 指令
5. 通过 `PTRACE_SINGLESTEP` 刷新指令缓存

## 日志

补丁日志写入 `/data/local/tmp/inline-patch.log`。

## 编译

```bash
# 需要 Android NDK (r25+)
NDK=~/Android/Sdk/ndk/25.2.9519653
$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android33-clang \
    -o system/bin/patch-inline patch-inline.c -static

# 打包
zip -r patch-inline-trackmotion.zip system/ module.prop service.sh
```

## 致谢

根因分析由 [openclaw](https://github.com/openclaw) 完成 — 发现 thin-LTO 内联是独立函数补丁失效的根本原因。

---

# English

# Patch Inline TrackMotion

KernelSU module that fixes stylus-hover finger touch blocking on Android 16.

## Problem

When a USB digitizer (e.g. UGEE Q6) is connected, pen hover causes the phone's built-in touchscreen to stop responding to finger touch. Android 16's InputDispatcher drops all touch events as "inconsistent" when a stylus memento exists.

## Root Cause

On ROMs built with thin-LTO, `InputState::trackMotion` is inlined into `InputDispatcher::enqueueDispatchEntryLocked`. The standard AOSP code path checks if the last event was from a stylus and the new event is not — if so, it returns false (drops the event). The standalone `trackMotion` symbol is dead code.

## What This Module Does

Patches the **inlined** `trackMotion` inside `enqueueDispatchEntryLocked` at boot:

- **File offset `0x22a798`**: `tbnz w0, #0x0, <drop_path>` → `NOP`
- Bypasses the stylus-memento consistency check, allowing finger touch to pass through regardless of stylus hover state
- Semantically equivalent to `enable_multi_device_same_window_stream=true` (AOSP DeviceConfig flag)

## Compatibility

- Android 16 (Baklava)
- KernelSU Next
- **Only compatible with** Infinity-X v3.12 UNOFFICIAL mondrian
  - libinputflinger.so MD5: `377ebf35456887c041b51642fb2d060e`
- Other ROMs/devices have different file offsets — calculate your own before using

## Installation

1. Download `patch-inline-trackmotion.zip` from [Releases](https://github.com/LanRhyme/patch-inline-trackmotion/releases)
2. Open KernelSU Next manager → Modules → Install from storage → select the zip
3. Reboot

## Uninstall

Disable or remove the module in KernelSU Next manager, then reboot. The patch is runtime-only and does not modify /system.

## How It Works

At boot, `service.sh` waits for `sys.boot_completed=1`, then runs a static ARM64 binary that:

1. Finds `system_server` PID
2. Locates the `r-xp` mapping of `libinputflinger.so` in `/proc/<pid>/maps`
3. Calculates the runtime address: `r-xp_base + (file_offset - segment_file_offset)`
4. Uses `ptrace(PTRACE_POKEDATA)` to write the NOP instruction
5. Flushes the instruction cache via `PTRACE_SINGLESTEP`

## Logs

Patch logs are written to `/data/local/tmp/inline-patch.log`.

## Building

```bash
# Requires Android NDK (r25+)
NDK=~/Android/Sdk/ndk/25.2.9519653
$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android33-clang \
    -o system/bin/patch-inline patch-inline.c -static

# Package
zip -r patch-inline-trackmotion.zip system/ module.prop service.sh
```

## Credits

Root cause analysis by [openclaw](https://github.com/openclaw) — identified thin-LTO inlining as the reason standalone function patches were dead code.
