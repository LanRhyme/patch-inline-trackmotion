# Patch Inline TrackMotion

KernelSU module that fixes stylus-hover finger touch blocking on Android 16 (AOSP/LineageOS-based ROMs).

## Problem

When a USB digitizer (e.g. UGEE Q6) is connected, pen hover causes the phone's built-in touchscreen to stop responding to finger touch. Android 16's InputDispatcher drops all touch events as "inconsistent" when a stylus memento exists.

## Root Cause

On ROMs built with thin-LTO, `InputState::trackMotion` is inlined into `InputDispatcher::enqueueDispatchEntryLocked`. The standard AOSP code path checks if the last event was from a stylus and the new event is not — if so, it returns false (drops the event). The standalone `trackMotion` symbol is dead code.

## What This Module Does

Patches the **inlined** `trackMotion` inside `enqueueDispatchEntryLocked` at boot:

- **File offset `0x22a798`**: `tbnz w0, #0x0, <drop_path>` → `NOP`
- This bypasses the stylus-memento consistency check, allowing finger touch to pass through regardless of stylus hover state
- Semantically equivalent to `enable_multi_device_same_window_stream=true` (AOSP DeviceConfig flag)

## Compatibility

- Android 16 (Baklava)
- KernelSU Next
- Requires the specific `libinputflinger.so` from **Infinity-X v3.12 UNOFFICIAL mondrian** (MD5: `377ebf35456887c041b51642fb2d060e`)
- Other ROMs/fingerprints will have different file offsets — use at your own risk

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
