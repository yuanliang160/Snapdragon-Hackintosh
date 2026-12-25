# Yoga daily build guide (2026.12.26-rc1)

**English** · [简体中文](../zh-CN/yoga-daily.md) · [繁體中文](../zh-TW/yoga-daily.md)

[Install guide](install.md) · [Upstream base](https://github.com/sqlsec/Snapdragon-Hackintosh/tree/eaa3489d52e7bc3b552530f6d96547f0ab8f8c2a)

> [!WARNING]
> This is a local candidate for review, not an accepted stable release. The first release targets only the Lenovo Yoga Slim 7 14Q8X9 (83ED, X1P-64-100, 10-core 4+3+3, 16 GB) running macOS 27.3 26C62. Other models, memory sizes, macOS versions and EL2 states are not verified. Installing or replacing the kernel cache (KC) can make the device unbootable: back up the original ESP, KC, ADT and a working recovery path, and test only on a spare machine or with rollback ready. Do not apply the patches directly to a running macOS system.

This guide covers two candidate artifacts: `Yoga-2026.12.26-rc1-source.tar.gz` and `Yoga-2026.12.26-rc1-patches.zip`. "Verified" below means there is evidence from an earlier daily build on hardware, not that every new combination has been re-flashed. Each new candidate combination still needs the minimum acceptance checks in the table.

## 1. Scope and package contents

- Fixed upstream base: `eaa3489d52e7bc3b552530f6d96547f0ab8f8c2a` from `sqlsec/Snapdragon-Hackintosh`. The first release stays on this used base instead of following newest main.
- Source package: the complete distributable source, tests, documentation, licenses and sanitized configuration examples from candidate branch `yoga-stable`. It contains no `.git`, build output, system files, firmware, KC, ESP, images or personal configuration.
- Patches package: per-feature patches based on the same base, an order/dependency table, checksums in `MANIFEST.sha256`, pinned-base patches for external components and configuration examples. Apply `snapdragon-hackintosh/01` through `18` in order for the main repository default set; optional/experimental patches are in `snapdragon-hackintosh/optional/`, external repositories are in `native-metal/`, `mesa/` and `ath12kwifi/`, and configuration-only items are in `config/`.
- Prepare yourself: macOS IPSW, firmware extracted from Linux/Windows, your own `config/machine.env` (serial, MLB, MAC, disk identifiers), a Linux build environment and a Mac/Xcode/Rust build environment. The project ships no installer, automatic builder or prebuilt system package.

## 2. Choosing a path

| Need | What to do |
| --- | --- |
| Build the daily version from scratch | Use the source package and follow the [install guide](install.md) to prepare prerequisites, partitions and your own identity. Default features are already included; do not apply patches again. |
| Start from source at the fixed base | Use the patches package, confirm base `eaa3489`, then apply the default sequence from section 3 in a copy. Skip features already present and verify. |
| Fix one symptom | Find its ID in the feature table and apply the minimal combination including prerequisites. D2, S2, S4 and S5 cannot be applied alone without their prerequisites. |
| Adjust runtime parameters only | Use section 4 configuration examples; first record whether files existed and their original values. Never commit configuration or publish personal values. |

## 3. Default features (apply in order)

`B1` (X1P-64-100 / 16 GB adaptation, upstream #59) and `B2` (Wi-Fi location scan-cache notification, base `eaa3489`) are already in the base and have no new patch. In the table below the `snapdragon-hackintosh/` prefix is omitted from patch names. Rebuild scope lists only related artifacts, not unrelated components.

| ID | Symptom or improvement | Patch and prerequisites | Files / component | Rebuild scope | Minimum acceptance | Rollback |
| --- | --- | --- | --- | --- | --- | --- |
| B3 | zstd-compressed GPU/Wi-Fi firmware fails to load, or empty firmware is not rejected | `01-B3-zstd-firmware.patch`, none | `build-kc-x1e.sh`, `make-wifi-addon.py` | Build tools; rebuild KC and Wi-Fi addon | Plain and `.zst` inputs work; empty input fails clearly | Reverse `git apply -R` |
| B4 | Audio DSP is not ready on cold boot; speakers/microphone absent | `02-B4-adsp-vfs-wait.patch`, none | `X1EAdspPas.h` | KC | Speakers and microphone work after cold boot | Reverse apply |
| D3 | Safe display mode, BGRA, XR10 or 10-bit full-range color problems | `03-D3-bgra-xr10.patch`, none | `X1EDpu10Bit.h`, `X1EGopDisplay.cpp`, `test_iomfb_swap_compat.cpp` | KC | Safe mode, normal mode, gradients and black/white levels | Reverse apply |
| D1 | 2-lane USB-C dock (Pin D/F) shows no output | `04-D1-dock-pin-df.patch`, none | Display KC files, display tests, `x1e-dp0d.c`, docs | KC and `x1e-dp0d` helper | Hot-plug dock and direct connections separately; check underruns. Some port orientations can still fail | Reverse apply |
| D2 | Central seam after external display scaling | `05-D2-single-vig-scale.patch`; needs `04` (D1) | Display KC files, `test_typec_dp.cpp`, docs | KC | Compare 1440p output with 2048×1152 HiDPI, center line and cursor crossing; `debug.x1e_dp_scale_single_vig` defaults to auto 3; `..._active=1` means single VIG | Reverse apply; `sysctl debug.x1e_dp_scale_single_vig=0` first returns to dual VIG |
| S1 | Lid not detected or state wrong after quick reopen | `06-S1-lid-gpio.patch`, none | `X1EGopDisplay.cpp` | KC | Close lid and quickly reopen; read correct lid state; check GPIO92/71 and 99 diagnostics | Reverse apply |
| W1 | Open Wi-Fi cannot associate; campus captive portal login fails | `07-W1-wifi-open-roam.patch` plus external `ath12kwifi/W1-Ath12kWifi-open-roam.patch`; none; external prerequisites in section 5 | `Ath12kWifi-open-roam.patch`, `build-supplicant-macos.sh`, external `prepare-supplicant.py` | Re-run supplicant build and addon packaging | Open network gets an address, portal login works, switching back to an encrypted hotspot works. Patch apply was checked here; full build and hardware need re-verification | Reverse host and external W1; see section 5 |
| W2 | Original Wi-Fi does not auto-join after cold boot | `08-W2-wifi-driver-ready-repost.patch`, none | `X1EApple80211.cpp` | KC | Original network auto-joins after cold boot | Reverse apply |
| C1 | Pink highlights when some channels saturate | `09-C1-camera-highlights.patch`, none | `x1e_isp.h`, `cmio/X1ECameraExtension.m`, `test_highlights.c` | KC and the self-signed CMIO extension 0.3/3 | No pink highlights; dark noise, ~15 fps in low light and jelly artifacts remain under observation; 0.4/4 is not deployed | Reverse apply and restore old extension |
| S3 | Wrong s2idle watchdog base; watchdog ownership not restored after wake | `10-S3-gwdt-rearm.patch`, none | `0038-x1e-s2idle-system-sleep.patch` | XNU / KC | Timed and manual wake without unexpected reboot; first test with sleep disabled | Reverse apply |
| S2 | External display sleep/resume or hot-plug while screen off fails; lid event missing while system sleep disabled | `11-S2-ext-sleep-lid-notify.patch`; needs `04`, `05`, `06` | Display KC files, docs | KC | On direct power, closing lid turns off only the internal panel; opening restores brightness; dock removal is re-evaluated | Reverse apply |
| S4 | Power key short/long press behaves incorrectly | `12-S4-powerkey.patch`; needs `04`, `05`, `11` | `X1EGopDisplay.cpp`, docs | KC | Short press locks and blanks, release does not double-trigger, next press wakes. Hardware long-press cutoff is not hardware-verified | Reverse apply |
| A2 | ISO9660/Joliet Office images do not mount | `13-A2-kc-cd9660.patch`, none | `tools/stage1-kc/kc-keep-x1e.txt` | KC | Original ISO mount, signature check, installer first screen only. Do not install Office, save portal credentials or bypass security checks. Single patch apply passed here | Reverse apply |
| S5 | System sleep defaults off; arm64e toolchain root-domain `powerChangeDone` not called; CNTFRQ=0 timing problem | `14-S5-sleep-default.patch`; needs `10` (S3) | `x1e_s2idle.c`, `IOServicePM.cpp` and other files in `0038` | XNU / KC | Default `x1e_sleep_on=1`; keeps the `(fPCDFunctionOverride \|\| IS_ROOT_DOMAIN)` guard and CNTFRQ=0 fallback to 19200000; excludes NVMe synchronous trace/debug writes. First test disabled behavior with `optional/S5-sleep-default-off.patch`, then verify enable, reboot readback and resume. Overnight was tested only on an old KC | Reverse apply, or apply `optional/S5-sleep-default-off.patch` to restore default 0 |
| W3 | Device close during recovery leaves the TX queue stuck | `15-W3-wifi-recovery-guard.patch` plus external `ath12kwifi/W3-Ath12kWifi-recovery-guard.patch`; none; external prerequisites in section 5 | `Ath12kWifi-recovery-guard.patch`, `prepare-ath12k.sh`, `build-ath12k-objs.py`, external `nw_wifi.c` / `nw_cfg80211_control.c` | Rebuild Ath12kWifi objects, KC and addon | Wake reconnects automatically and keeps transferring data. Static apply passed; this round lacked the Linux build tree for object compilation and hardware confirmation | Reverse host and external W3 |
| G1+G2+G3 | Tencent Meeting settings GL mipmap crash; Weather multi-level depth texture bug; rain animation black blocks | `16-G1-G2-G3-metal-build.patch` plus all `native-metal/` patches and two `mesa/` patches; none | Five `NativeMetal-G*.patch` files, `prepare-sources-on-mac.sh` | Rebuild `NativeAdrenoMetalV2.bundle` on a Mac with macOS 27 SDK and Rust nightly | Clean local build succeeded, not run on hardware. G1: GL repro, settings and audio/video page; G2: cold start, city switch, exit, pixel regression; G3: rain scene; standalone dependency of G3 is still to check, verified together with G2 in the same weather2 build | Reverse host 16 and external G3→G2c→G2b→G2a→G1; use a clean copy to return external sources to the pinned base |
| D4 | Idle black capsule at the top; ADT model mismatch | `17-D4-adt-mac17-9.patch`, none | `build-kc-x1e.sh` default `--identity Mac17,9`; example in `config/yoga-daily/adt-params.txt` | Regenerate ADT and KC with your own `config/machine.env` | Menu bar, scaling, network and audio. Keep an old ADT backup for rollback; never copy another machine's identity fields | Reverse apply; restore old ADT |
| Docs/config | Add this guide, configuration examples and license/source notes | `18-release-docs-config.patch`, none | `docs/{zh-CN,zh-TW,en}/yoga-daily.md`, `config/yoga-daily/`, `NOTICE`, README links | None | Three-language links and examples readable | Reverse apply |

## 4. Configuration-only items

### G4 - Tencent Meeting camera preview white blocks

Only for the v59 bundle that supports these two runtime parameters. Examples live in source package `config/yoga-daily/` (patches package `config/G4/`):

- `x1e_ws_gmem_mode.example` with value `0`, runtime path `/Library/GPUBundles/x1e_ws_gmem_mode`.
- `x1e_ws_trackA_flags.example` with value `46`, runtime path `/Library/GPUBundles/x1e_ws_trackA_flags`.

First note whether each path existed and its original value, back it up, then copy the examples. The bundle polls about every 2 seconds. To restore v59 defaults, remove both files (defaults `mode=9`, `flags=63`), or restore your backups if they existed. `0/46` is the final candidate combination and still needs separate checks for continuous preview and smooth window compositing.

### D4 - ADT parameter example

Run `tools/gen-identity.py` and create your own `config/machine.env` first. Never reuse another machine's serial, MLB, MAC or disk identifiers. See `config/yoga-daily/adt-params.txt` (patches package `config/D4/adt-params.txt`):

```text
X1E_ADT_GAMUT=sRGB
X1E_SOC=x1p-64-100-16g
X1E_MACHINE_ENV=config/machine.env
# build-kc-x1e.sh invokes build_x1e_adt.py:
#   --for-kc --no-ramdisk --window-gib 8 --lp-sip0 0x802 --identity Mac17,9 \
#   --soc x1p-64-100-16g --display-gamut sRGB --addon
```

Keep a verified backup of the previous ADT. After updating, check menu bar, scaling, network and audio; restore old ADT on regression.

### S5 - Sleep runtime switches

Candidate `0038` defaults to `x1e_sleep_on=1` and carries no NVMe synchronous trace or debug writes. Runtime switches:

```sh
sysctl machdep.x1e_sleep
# Disable: sudo sysctl -w debug.x1e_sleep_enable=0
# Enable:  sudo sysctl -w debug.x1e_sleep_enable=1
# Timed-wake cap in seconds; 0 means no cap, maximum 86400:
sudo sysctl -w debug.x1e_sleep_max=15
```

These are RAM-only values and reboot back to kernel defaults. Do not confuse them with system `pmset` policy, and do not change user power policy. It is recommended to apply `optional/S5-sleep-default-off.patch` first to verify disabled behavior, then return to defaults and check reboot readback and resume.

## 5. Optional and experimental items (apply after default set)

These patches are generated against the default candidate context. Apply `01` through `18` first, then any optional patch, and reverse in opposite order after testing:

| ID | Purpose and boundary | Patch / external files | Rebuild scope | Verification and rollback |
| --- | --- | --- | --- | --- |
| A1 | Camera/microphone system permission prompts; relaxes protections, separate risk, off by default and ships no personal permission store | `optional/A1-xnu-0016-sip-apple-internal.patch` | XNU / KC and boot configuration | Review separately first; test allow, deny, re-grant and protection state; restore original 0016 and rebuild to roll back |
| B5 | RAM-only NVRAM registration and device-tree options dedup; experimental, no cross-reboot persistence promise | `optional/B5-nvram-controller-options-dedup.patch` | KC and platform driver | Read/write a test value in the current boot; reboot and confirm it is gone; reverse apply |
| W4 | Wi-Fi iMSI interrupt handling during sleep; experimental | `optional/W4-wifi-msi-sleep-hooks.patch` | KC (display shared header, GopDisplay, X1EWifi) | No interrupt storm during sleep; network resumes after wake; first check sleep-disabled behavior; reverse apply |
| U1 | USB Ethernet adapter survives wake without replug; experimental, the current intermediate-state skip is not limited to sleeping | `optional/U1-usb-xhci-set-power-state.patch` | KC | Check awake power transitions, sleep power draw and post-wake networking; do not enable by default before validation; reverse apply |
| S5-off | Restore S5 default to 0 | `optional/S5-sleep-default-off.patch` (needs default `14`) | XNU / KC | Verify disabled behavior, reverse it, then test default enabled |

### 5.1 External component bases and order

- NativeMetal: `https://github.com/UniXNU/NativeMetal.git`, commit `f884d7ea60213e366d6b3da4d3427ac151b41ad2`. Apply in order from `native-metal/`: `NativeMetal-x1e-v59.patch`, `NativeMetal-x1e-compat.patch`, `NativeMetal-G1-gl-mipmap-targetinfo.patch`, `NativeMetal-G2a-pr106-depth-pm4.patch`, `NativeMetal-G2b-pr106-depth-frontend.patch`, `NativeMetal-G2c-argbuf-encoder.patch`, `NativeMetal-G3-f16div-pr81.patch`.
- Mesa: `https://gitlab.freedesktop.org/mesa/mesa.git`, commit `85fda3b36405bcaea8bffc64aa4f2651dc90770d`. Apply `mesa-85fda3b-x1e-ir3.patch`, then `mesa-85fda3b-loop-fmad.patch`.
- Ath12kWifi: `https://github.com/UniXNU/Ath12kWifi.git`, commit `61c3fac122ccfdc54c4adc70eae93c545918928c` (GPL-2.0 separate component). Apply `ath12kwifi/00-prereq-Ath12kWifi-x1e-overlay.patch` first, then optionally `W1-Ath12kWifi-open-roam.patch` and `W3-Ath12kWifi-recovery-guard.patch`. Source-package scripts apply overlay, W3 and W1 automatically.

G1-G3 reverse checks pass in reverse order individually; `NativeMetal-x1e-compat.patch` is not guaranteed to reverse alone, so use a clean copy to return to the pinned base. W1/W3 received static apply/reverse checks here; full object compilation and load confirmation need the Linux build tree.

## 6. Manual apply, checks and rollback

### 6.1 Main repository default set

```sh
git clone https://github.com/sqlsec/Snapdragon-Hackintosh.git
cd Snapdragon-Hackintosh
git checkout eaa3489d52e7bc3b552530f6d96547f0ab8f8c2a
git switch -c yoga-stable-rc1
U=<unpacked patches directory>
for p in "$U"/snapdragon-hackintosh/[0-9][0-9]-*.patch; do
  git apply --check "$p" && git apply "$p" || exit 1
done
```

Default order `01` through `18` passed per-patch check and apply on clean base `eaa3489`. Minimum dependencies: `05` needs `04`; `11` needs `04+05+06`; `12` needs `04+05+11`; `14` needs `10`. Reverse rollback:

```sh
for p in $(ls -1 "$U"/snapdragon-hackintosh/[0-9][0-9]-*.patch | sort -r); do
  git apply -R --check "$p" && git apply -R "$p" || exit 1
done
```

### 6.2 Common checks

```sh
python3 tools/check-bootargs-len.py
python3 tools/test_check_bootargs_len.py
cc -O2 -o /tmp/test_highlights tools/stage5-camera/test_highlights.c && /tmp/test_highlights
git diff --check
```

Host tests under `tools/stage1-kc/native-display/` (`test_typec_dp.cpp`, `test_dp0d.c`, `test_iomfb_swap_compat.cpp`) and optional B5 `native-aes/test_nvram_store.cpp` can also be used. `git diff --check` may report whitespace warnings for context lines inside patch files; distinguish those from source changes and apply results. A complete KC/XNU rebuild needs a Linux/Ubuntu build tree and toolchain; the Mac side prepares driver/patch sources and the Metal bundle.

## 7. Unverified items, known issues and gaps

- This candidate has not been re-deployed on the Yoga. Earlier daily evidence applies only to an existing macOS 27.3 26C62 build and does not prove every new combination.
- S5: default enable and reboot readback have records on the old daily build; overnight was tested only on an old KC, final hardware long-press cutoff is untested, and verifying disabled behavior first remains required.
- A2: only original ISO mount, signature check and installer first screen were verified; no Office install or activation.
- A1: off by default and not through dedicated security review.
- B5, W4 and U1 are experimental and not hardware-accepted; do not enable by default.
- G1/G2/G3: a clean local host build of the bundle succeeded but it has not been re-verified on Yoga; standalone G3 dependency remains to check.
- W1/W3: static apply checks passed, but full compilation/load needs the Linux build tree and hardware network verification.
- G4: `0/46` needs dedicated preview and compositing verification.
- Unresolved or not counted as fixed: Safari fullscreen line, lock screen flash line, camera low-light ~15 fps and jelly artifacts, speaker loudness, login/reboot issues and system app slimming. iPhone personal hotspot follows native macOS Logic and is not marked fixed.
- Shared benchmarks were not re-run for this candidate; existing shared baselines remain.

## 8. License and contributors

Local candidate preparation: `yuanliang160`. It builds on `sqlsec/Snapdragon-Hackintosh` and all upstream contributors. Public work referenced or ported includes PRs #56, #59, #60, #61, #62, #88, #92, #93, #95 (Tinnci participated in #88/#92/#93/#95), #106, #108, #109 and #110; NativeMetal G3 ports [UniXNU/NativeMetal #81](https://github.com/UniXNU/NativeMetal/pull/81); the Mesa loop-fmad patch is from GuangYiDing (UniXNU `cd5d1f5d`).

Licenses remain per file/component: original project code MIT; XNU patches APSL-2.0; NativeMetal per `tools/stage4-native-metal/LICENSE.NativeMetal` (BSD-2-Clause-Patent); Mesa patches MIT; Ath12kWifi GPL-2.0 as a separate component. See `NOTICE`. No Apple, Qualcomm or Lenovo binaries are included or distributed here.
