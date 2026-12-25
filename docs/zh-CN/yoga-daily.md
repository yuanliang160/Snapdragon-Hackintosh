# Yoga 日用版指南（2026.12.26-rc1）

**简体中文** · [繁體中文](../zh-TW/yoga-daily.md) · [English](../en/yoga-daily.md)

[安装教程](install.md) · [上游基底](https://github.com/sqlsec/Snapdragon-Hackintosh/tree/eaa3489d52e7bc3b552530f6d96547f0ab8f8c2a)

> [!WARNING]
> 这是本地审阅候选，不是已验收的稳定版。首版只面向联想 Yoga Slim 7 14Q8X9（83ED，X1P-64-100，10 核 4+3+3，16 GB）与 macOS 27.3 26C62；其他型号、内存容量、系统版本和 EL2 状态未验证。安装或替换内核缓存（KC）可能让设备无法启动，先备份原 ESP、KC、ADT 和可用的恢复入口，只在备用机或已准备好回退时测试。不要把补丁直接打到正在运行的 macOS 上。

本指南对应两份候选材料：`Yoga-2026.12.26-rc1-source.tar.gz` 与 `Yoga-2026.12.26-rc1-patches.zip`。正文的“已验证”表示有前次日用构建的实机证据，不代表每个新组合都已重新刷机；发布候选的新组合需按表中最小验收重新确认。

## 1. 适用范围与包内容

- 固定上游基底：`sqlsec/Snapdragon-Hackintosh` 的 `eaa3489d52e7bc3b552530f6d96547f0ab8f8c2a`。首版固定在这个已用基底，不跟随最新主线。
- 源码包：候选分支 `yoga-stable` 的完整可分发源码、测试、文档、许可与脱敏配置示例，不含 `.git`、构建产物、系统文件、固件、KC、ESP、镜像或个人配置。
- 补丁包：以同一基底为起点的分功能补丁、顺序和依赖表、校验值 `MANIFEST.sha256`、外部组件固定基底补丁及配置示例。主仓库默认组合为 `snapdragon-hackintosh/01` 至 `18` 按序应用；可选/实验补丁在 `snapdragon-hackintosh/optional/`，外部仓库在 `native-metal/`、`mesa/`、`ath12kwifi/`，仅配置项在 `config/`。
- 自行准备：macOS IPSW、Linux/Windows 提取的固件、本机 `config/machine.env`（序列号、MLB、MAC、磁盘标识）、Linux 构建环境、Mac/Xcode/Rust 构建环境。项目不提供安装器、自动构建器或预编译系统包。

## 2. 怎么选

| 需求 | 做法 |
| --- | --- |
| 从头构建日用版 | 用源码包，按 [安装教程](install.md) 完成依赖、分区和本机身份后构建。默认功能已经包含，不要再重复打补丁。 |
| 已有固定基底源码 | 用补丁包，核对基底 `eaa3489` 后按第 3 节顺序在副本应用；已有等价代码先跳过并检查。 |
| 只修一个现象 | 先在功能表找到编号，按“前置”应用最小组合。D2、S2、S4、S5 不能脱离前置单独套用。 |
| 只调运行参数 | 用第 4 节的配置示例，先记录原文件和原值，不把配置写进源码或公开仓库。 |

## 3. 默认功能（按顺序应用）

`B1`（X1P-64-100 / 16 GB 适配，上游 #59）和 `B2`（地图 Wi-Fi 定位缓存通知，基底 `eaa3489`）已在基底内，无新增补丁。下表“补丁”省略前缀 `snapdragon-hackintosh/`；重建范围是与该改动有关的产物，不要求改动无关组件。

| 编号 | 现象或改进 | 补丁与前置 | 文件 / 组件 | 重建范围 | 最小验收 | 撤销 |
| --- | --- | --- | --- | --- | --- | --- |
| B3 | GPU/Wi-Fi 固件以 zstd 压缩时读取失败，或空固件未被拒绝 | `01-B3-zstd-firmware.patch`，无前置 | `tools/stage1-kc/build-kc-x1e.sh`、`tools/stage5-wifi/make-wifi-addon.py` | 构建工具；重建 KC 和 Wi-Fi addon | 普通与 `.zst` 输入均可读，空输入明确报错 | 逆序 `git apply -R` 该补丁 |
| B4 | 冷启动后音频 DSP 尚未就绪，扬声器/麦克风无声 | `02-B4-adsp-vfs-wait.patch`，无前置 | `tools/stage1-kc/native-display/X1EAdspPas.h` | KC | 冷启动后扬声器、麦克风可用 | 逆序撤销 |
| D3 | 安全显示模式、BGRA、XR10 或 10 位全范围颜色异常 | `03-D3-bgra-xr10.patch`，无前置 | `X1EDpu10Bit.h`、`X1EGopDisplay.cpp`、`test_iomfb_swap_compat.cpp` | KC | 安全模式、正常模式、渐变和黑白阶检查 | 逆序撤销 |
| D1 | 2-lane USB-C 扩展坞（Pin D/F）不亮 | `04-D1-dock-pin-df.patch`，无前置 | `X1EExternalDisplay.h`、`X1EGopDisplay.cpp`、`X1ETypecDp.h`、显示测试、`x1e-dp0d.c`、相关文档 | KC 与 `x1e-dp0d` 辅助程序 | 坞与直连分别热插拔，查欠载；部分端口方向仍可能失败 | 逆序撤销 |
| D2 | 外屏缩放后中央接缝 | `05-D2-single-vig-scale.patch`；前置 `04`（D1） | 显示 KC 文件、`test_typec_dp.cpp`、相关文档 | KC | 1440p 输出对照 2048×1152 HiDPI、中线与光标跨屏；`debug.x1e_dp_scale_single_vig` 默认 3 自动，`..._active=1` 表示单路 | 逆序撤销；`sysctl debug.x1e_dp_scale_single_vig=0` 可先退回双路 |
| S1 | 合盖无检测、快速反开状态错误 | `06-S1-lid-gpio.patch`，无前置 | `X1EGopDisplay.cpp` | KC | 合盖、快速反开均读到正确盖子状态；核对 GPIO92/71 与 99 诊断 | 逆序撤销 |
| W1 | 开放网络无法关联，校园网门户登录失败 | `07-W1-wifi-open-roam.patch` + 外部 `ath12kwifi/W1-Ath12kWifi-open-roam.patch`；无前置；外部前置见第 5 节 | `patches/drivers/Ath12kWifi-open-roam.patch`、`build-supplicant-macos.sh`、外部 `tools/prepare-supplicant.py` | 重跑 supplicant 构建与 addon 打包 | 开放网取得地址、门户登录后上网、回切加密热点；本轮补丁静态应用通过，完整构建/实机需重验 | 逆序撤销宿主和外部 W1；外部回退见第 5 节 |
| W2 | 冷启动后不自动加入原 Wi-Fi | `08-W2-wifi-driver-ready-repost.patch`，无前置 | `X1EApple80211.cpp` | KC | 冷启动后原网络自动加入 | 逆序撤销 |
| C1 | 部分通道饱和时高光发粉 | `09-C1-camera-highlights.patch`，无前置 | `x1e_isp.h`、`cmio/X1ECameraExtension.m`、`test_highlights.c` | KC 与自行签名激活的 CMIO 扩展 0.3/3 | 高光无粉斑；暗部噪点、低光约 15 fps 和果冻感仍需观察；未部署 0.4/4 | 逆序撤销并恢复旧扩展 |
| S3 | s2idle 看门狗基址错误、唤醒后未重新接管 | `10-S3-gwdt-rearm.patch`，无前置 | `patches/xnu-x1e/0038-x1e-s2idle-system-sleep.patch` | XNU / KC | 定时及手动唤醒，无异常重启；先在睡眠关闭时验证 | 逆序撤销 |
| S2 | 外屏睡眠/恢复或息屏热插异常；睡眠关闭时合盖不通知 | `11-S2-ext-sleep-lid-notify.patch`；前置 `04`、`05`、`06`（D1+D2+S1） | 显示 KC 文件、相关文档 | KC | 直充外屏合盖只灭内屏，开盖亮度恢复，拔坞重判；与 D1/D2 同文件，按组合应用 | 逆序撤销 |
| S4 | 电源键短按/长按行为不符合预期 | `12-S4-powerkey.patch`；前置 `04`、`05`、`11`（D1+D2+S2） | `X1EGopDisplay.cpp`、相关文档 | KC | 短按锁屏息屏、松手不重复触发、再按唤亮；长按硬断电需代码检查或注入，未实机验证 | 逆序撤销 |
| A2 | ISO9660/Joliet 格式的 Office 镜像无法挂载 | `13-A2-kc-cd9660.patch`，无前置 | `tools/stage1-kc/kc-keep-x1e.txt` | KC | 原 ISO 挂载、签名检查、安装器首屏；不安装 Office、不保存门户凭据、不绕过安全检查；本轮单补丁应用通过 | 逆序撤销 |
| S5 | 系统睡眠默认关闭；arm64e 工具链下 root domain `powerChangeDone` 未调用；CNTFRQ 读数为 0 时定时异常 | `14-S5-sleep-default.patch`；前置 `10`（S3） | `0038` 补丁中的 `x1e_s2idle.c`、`IOServicePM.cpp` 等 | XNU / KC | 默认 `x1e_sleep_on=1`；保留 `(fPCDFunctionOverride \|\| IS_ROOT_DOMAIN)` 保护与 CNTFRQ=0 回退 19200000；不含 NVMe 同步跟踪/调试写入。先用 `optional/S5-sleep-default-off.patch` 验关闭行为，再验启用、重启读回与恢复；过夜只在旧 KC 验过 | 逆序撤销；或应用 `optional/S5-sleep-default-off.patch` 将默认值改回 0 |
| W3 | 恢复期关闭设备导致发送队列卡死 | `15-W3-wifi-recovery-guard.patch` + 外部 `ath12kwifi/W3-Ath12kWifi-recovery-guard.patch`；无前置；外部前置见第 5 节 | `patches/drivers/Ath12kWifi-recovery-guard.patch`、`prepare-ath12k.sh`、`build-ath12k-objs.py`、外部 `src/nw_wifi.c` / `nw_cfg80211_control.c` | 重建 Ath12kWifi objects 与 KC、addon | 唤醒后自动重连并持续传输；补丁单独/组合静态应用通过；本轮缺 Linux 构建树，未完成对象编译和实机确认 | 逆序撤销宿主与外部 W3 |
| G1+G2+G3 | 腾讯会议设置 GL mipmap 崩溃；天气多级深度纹理异常；雨滴动画黑块 | `16-G1-G2-G3-metal-build.patch` + 外部 `native-metal/` 全部补丁、`mesa/` 两个补丁；无前置；外部顺序见第 5 节 | 5 个 `NativeMetal-G*.patch`、`prepare-sources-on-mac.sh` | 在 Mac 上用 macOS 27 SDK/Rust nightly 重建 `NativeAdrenoMetalV2.bundle` | 本地干净构建成功，未上机；G1 验 GL 最小复现、设置页和音视频页；G2 验冷启动/切城市/退出/像素回归；G3 验下雨场景；G3 单独依赖待查，沿用 G2 同一 weather2 构建验证 | 逆序撤销宿主 16 与外部 G3→G2c→G2b→G2a→G1；外部回到固定基底用干净副本 |
| D4 | 顶部空闲黑胶囊；ADT 机型不匹配 | `17-D4-adt-mac17-9.patch`，无前置 | `build-kc-x1e.sh` 默认 `--identity Mac17,9`；配置示例见 `config/yoga-daily/adt-params.txt` | 用本机 `config/machine.env` 重新生成 ADT 与 KC | 菜单栏、缩放、网络、音频；保留旧 ADT 备份可回退；禁止复制他人身份字段 | 逆序撤销；恢复旧 ADT |
| 文档与配置 | 加入本指南、配置示例与许可/来源说明 | `18-release-docs-config.patch`，无前置 | `docs/{zh-CN,zh-TW,en}/yoga-daily.md`、`config/yoga-daily/`、`NOTICE`、三语 README 链接 | 无需重建 | 三语链接和配置示例可读 | 逆序撤销 |

## 4. 仅配置项（不生成空补丁）

### G4 · 腾讯会议摄像头预览白块

只适用于支持这两个参数的 v59 bundle。示例文件在源码包 `config/yoga-daily/`（补丁包 `config/G4/`）：

- `x1e_ws_gmem_mode.example`：内容 `0`，运行路径 `/Library/GPUBundles/x1e_ws_gmem_mode`。
- `x1e_ws_trackA_flags.example`：内容 `46`，运行路径 `/Library/GPUBundles/x1e_ws_trackA_flags`。

先记录这两个路径原本是否存在以及原值，备份后再把示例复制到运行路径；bundle 约每 2 秒读取一次。要恢复 v59 默认，删除这两个文件（默认 `mode=9`、`flags=63`）；原先存在的文件用备份还原。`0/46` 是最终候选组合，仍需单验连续预览、窗口合成流畅度；不要把它当成默认已验。

### D4 · ADT 参数示例

先自行运行 `tools/gen-identity.py` 并生成自己的 `config/machine.env`，不要复制他人的序列号、MLB、MAC 或磁盘标识。示例参数见 `config/yoga-daily/adt-params.txt`（补丁包 `config/D4/adt-params.txt`）：

```text
X1E_ADT_GAMUT=sRGB
X1E_SOC=x1p-64-100-16g
X1E_MACHINE_ENV=config/machine.env
# build-kc-x1e.sh 调用 build_x1e_adt.py：
#   --for-kc --no-ramdisk --window-gib 8 --lp-sip0 0x802 --identity Mac17,9 \
#   --soc x1p-64-100-16g --display-gamut sRGB --addon
```

保留旧 ADT 的已验证备份；更新后核对菜单栏、缩放、网络与音频，异常时恢复旧 ADT。

### S5 · 睡眠运行开关

候选 `0038` 默认 `x1e_sleep_on=1`，不含 NVMe 同步跟踪或调试写入。运行时只读/临时开关：

```sh
sysctl machdep.x1e_sleep
# 关闭：sudo sysctl -w debug.x1e_sleep_enable=0
# 启用：sudo sysctl -w debug.x1e_sleep_enable=1
# 定时唤醒上限（秒，0 表示不设上限，最大 86400）：
sudo sysctl -w debug.x1e_sleep_max=15
```

这些是 RAM 临时值，重启后回到内核默认；不要把它们和系统 `pmset` 策略混同，也不要修改用户电源策略。推荐先打 `optional/S5-sleep-default-off.patch` 验证关闭时行为，再切回默认启用并核对重启读回与恢复。

## 5. 可选与实验项（默认组合应用后再套用）

以下补丁都基于默认候选的上下文生成，先应用 `01` 至 `18`，再按需应用，并在验证后按逆序撤销：

| 编号 | 用途与边界 | 补丁 / 外部文件 | 重建范围 | 验证与回退 |
| --- | --- | --- | --- | --- |
| A1 | 摄像头/麦克风等系统授权弹框；放宽保护，风险单列，首版默认不启用，不携带个人授权库 | `optional/A1-xnu-0016-sip-apple-internal.patch`（修改 0016） | XNU / KC 与启动配置 | 先做专项审查；分别验证允许、拒绝、重新授权及保护状态；回退恢复原 0016 并重建 |
| B5 | 内存 NVRAM 注册与设备树 options 去重；绝无跨重启持久化承诺，实验 | `optional/B5-nvram-controller-options-dedup.patch` | KC 与平台驱动 | 本次启动读写测试值，重启核对不保留；逆序撤销 |
| W4 | 睡眠期 Wi-Fi iMSI 中断处理；实验 | `optional/W4-wifi-msi-sleep-hooks.patch` | KC（显示共享头、GopDisplay、X1EWifi） | 睡眠期间无中断风暴，醒后网络恢复；先验关闭睡眠时行为；逆序撤销 |
| U1 | USB 网卡唤醒后免重插；当前中间电源态跳过降电未以 sleeping 限定，实验 | `optional/U1-usb-xhci-set-power-state.patch` | KC | 同时验证清醒时电源转换、休眠功耗、醒后联网；验证前不默认启用；逆序撤销 |
| S5-off | 将 S5 默认值改回 0，便于先验关闭行为 | `optional/S5-sleep-default-off.patch`（前置默认 `14`） | XNU / KC | 验证关闭时行为后逆序撤销，再验默认启用 |

## 5.1 外部组件固定基底与应用顺序

外部仓库补丁都在对应固定基底上应用；完整来源与校验值见补丁包 `MANIFEST.sha256` 和各目录说明。

### NativeMetal（G1/G2/G3）与 Mesa

固定仓库与基底：

- NativeMetal：`https://github.com/UniXNU/NativeMetal.git`，提交 `f884d7ea60213e366d6b3da4d3427ac151b41ad2`。
- Mesa：`https://gitlab.freedesktop.org/mesa/mesa.git`，提交 `85fda3b36405bcaea8bffc64aa4f2651dc90770d`。

在 NativeMetal 源码目录按顺序应用补丁包 `native-metal/` 文件：

```text
NativeMetal-x1e-v59.patch
NativeMetal-x1e-compat.patch
NativeMetal-G1-gl-mipmap-targetinfo.patch
NativeMetal-G2a-pr106-depth-pm4.patch
NativeMetal-G2b-pr106-depth-frontend.patch
NativeMetal-G2c-argbuf-encoder.patch
NativeMetal-G3-f16div-pr81.patch
```

Mesa 在固定基底上依次应用 `mesa-85fda3b-x1e-ir3.patch`、`mesa-85fda3b-loop-fmad.patch`。更便捷的复建方式是使用源码包 `tools/stage4-native-metal/prepare-sources-on-mac.sh --force` 和 `build-bundle-on-mac.sh`（需 Xcode/macOS 27 SDK、Homebrew python/meson/ninja/bison/llvm@22、rustup nightly 与 rust-src）。G1-G3 逆序逐个 `git apply -R --check` 已验证；`NativeMetal-x1e-compat.patch` 不承诺单独逆序撤销，回退到底基底请使用干净副本或保留的原始目录。

### Ath12kWifi（W1/W3）

固定仓库与基底：`https://github.com/UniXNU/Ath12kWifi.git`，提交 `61c3fac122ccfdc54c4adc70eae93c545918928c`，GPL-2.0 独立组件。先应用 `ath12kwifi/00-prereq-Ath12kWifi-x1e-overlay.patch`（X1E overlay），再按需应用 `W1-Ath12kWifi-open-roam.patch`、`W3-Ath12kWifi-recovery-guard.patch`。源码包构建会由 `tools/stage5-wifi/prepare-ath12k.sh` 应用 overlay 与 W3，由 `build-supplicant-macos.sh` 在 overlay 后幂等应用 W1；W3 的 object 构建脚本会在缺少 guard 时自动应用并触发一次全量重编。本轮仅完成静态应用/逆序检查，缺 Linux 构建树未完成对象编译与装载确认。

## 6. 手动应用、检查与回退

### 6.1 主仓库默认组合

```sh
git clone https://github.com/sqlsec/Snapdragon-Hackintosh.git
cd Snapdragon-Hackintosh
git checkout eaa3489d52e7bc3b552530f6d96547f0ab8f8c2a
git switch -c yoga-stable-rc1
U=<解包后的补丁包目录>
for p in "$U"/snapdragon-hackintosh/[0-9][0-9]-*.patch; do
  git apply --check "$p" && git apply "$p" || exit 1
done
```

已确认默认顺序 `01` 至 `18` 在干净 `eaa3489` 基底可逐项 `git apply --check` 并应用；除依赖关系外可单选，最小依赖为：`05` 需 `04`；`11` 需 `04+05+06`；`12` 需 `04+05+11`；`14` 需 `10`。默认顺序已满足这些前置。逆序撤销：

```sh
for p in $(ls -1 "$U"/snapdragon-hackintosh/[0-9][0-9]-*.patch | sort -r); do
  git apply -R --check "$p" && git apply -R "$p" || exit 1
done
```

### 6.2 常用验证命令

```sh
python3 tools/check-bootargs-len.py
python3 tools/test_check_bootargs_len.py
cc -O2 -o /tmp/test_highlights tools/stage5-camera/test_highlights.c && /tmp/test_highlights
git diff --check
```

显示与相机相关的主机测试还可用 `tools/stage1-kc/native-display/` 下的 `test_typec_dp.cpp`、`test_dp0d.c`、`test_iomfb_swap_compat.cpp`，以及可选 B5 的 `native-aes/test_nvram_store.cpp`。`git diff --check` 对补丁文件中的上下文空白可能报告 warning，按实际代码改动与补丁应用结果区分。重建完整 KC/XNU 需要 Linux/Ubuntu 构建树与配套工具链，Mac 侧仅能准备驱动/补丁源码与 Metal bundle。

## 7. 未验证、已知问题与缺口

- 本候选尚未在 Yoga 上重新部署；前次日用证据只对应 macOS 27.3 26C62 的已有构建，不能挪用来证明新候选的每个组合。
- S5：默认启用和重启读回在旧日用构建有记录；过夜仅旧 KC 验过，最终长按电源键硬断电未测，先验关闭行为仍是必要步骤。
- A2：只验证原 ISO 挂载、签名检查和安装器首屏，不包含 Office 安装或激活，不绕过安全检查，不保存门户凭证。
- A1：未默认启用，未完成专项安全审查，只提供差异补丁。
- B5、W4、U1 为实验项，未实机验收，不能默认启用。
- G1/G2/G3：本地主机干净构建 bundle 成功，尚未在 Yoga 上复验；G3 单独依赖仍待查，需与 G2 同构建并跑像素回归。
- W1/W3：外部补丁与脚本静态应用检查通过，缺 Linux 构建树未完整编译/装载；实机开放网络/门户/恢复重连需复验。
- G4：`0/46` 为最终候选运行参数，仍需单验预览与窗口合成。
- 已知但仍未解决或不计入修复：Safari 全屏线、锁屏闪线、相机低光约 15 fps 与果冻感、外放响度、登录与重启、系统应用精简。iPhone 个人热点按 macOS 原生逻辑处理，不列为已解决。
- 未在本轮重新运行共享跑分；沿用既有共享基线，不把它们当作候选新结果。

## 8. 许可与贡献者

本地候选整理：`yuanliang160`。基础来自 `sqlsec/Snapdragon-Hackintosh` 及全部上游贡献者，参考/移植的公开工作包括 PR [#56](https://github.com/sqlsec/Snapdragon-Hackintosh/pull/56)、[#59](https://github.com/sqlsec/Snapdragon-Hackintosh/pull/59)、[#60](https://github.com/sqlsec/Snapdragon-Hackintosh/pull/60)、[#61](https://github.com/sqlsec/Snapdragon-Hackintosh/pull/61)、[#62](https://github.com/sqlsec/Snapdragon-Hackintosh/pull/62)、[#88](https://github.com/sqlsec/Snapdragon-Hackintosh/pull/88)、[#92](https://github.com/sqlsec/Snapdragon-Hackintosh/pull/92)、[#93](https://github.com/sqlsec/Snapdragon-Hackintosh/pull/93)、[#95](https://github.com/sqlsec/Snapdragon-Hackintosh/pull/95)、[#106](https://github.com/sqlsec/Snapdragon-Hackintosh/pull/106)、[#108](https://github.com/sqlsec/Snapdragon-Hackintosh/pull/108)、[#109](https://github.com/sqlsec/Snapdragon-Hackintosh/pull/109)、[#110](https://github.com/sqlsec/Snapdragon-Hackintosh/pull/110)，其中 #88/#92/#93/#95 由 Tinnci 参与。NativeMetal G3 移植自 [UniXNU/NativeMetal #81](https://github.com/UniXNU/NativeMetal/pull/81)；Mesa loop-fmad 补丁来自 GuangYiDing（UniXNU `cd5d1f5d`）。

许可证按文件与组件区分：项目原创代码 MIT；XNU 补丁沿用 APSL-2.0；NativeMetal 见 `tools/stage4-native-metal/LICENSE.NativeMetal`（BSD-2-Clause-Patent）；Mesa 补丁 MIT；Ath12kWifi 补丁 GPL-2.0，作为独立组件构建；详见 `NOTICE`。本仓库不包含或分发任何 Apple、Qualcomm、Lenovo 二进制文件。
