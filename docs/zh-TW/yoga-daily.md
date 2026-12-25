# Yoga 日用版指南（2026.12.26-rc1）

**简体中文** · [繁體中文](../zh-TW/yoga-daily.md) · [English](../en/yoga-daily.md)

[安裝教學](install.md) · [上游基底](https://github.com/sqlsec/Snapdragon-Hackintosh/tree/eaa3489d52e7bc3b552530f6d96547f0ab8f8c2a)

> [!WARNING]
> 這是本地審閱候選，不是已驗收的穩定版。首版只針對聯想 Yoga Slim 7 14Q8X9（83ED，X1P-64-100，10 核 4+3+3，16 GB）與 macOS 27.3 26C62；其他型號、記憶體容量、系統版本與 EL2 狀態未驗證。安裝或替換核心快取（KC）可能讓裝置無法開機，請先備份原 ESP、KC、ADT 與可用的復原入口，只在備用機或已準備回退時測試。不要把補丁直接套用到正在執行的 macOS。

本指南對應兩份候選資料：`Yoga-2026.12.26-rc1-source.tar.gz` 與 `Yoga-2026.12.26-rc1-patches.zip`。內文「已驗證」表示有前次日用建置的實機證據，不代表每個新組合都已重新刷機；新候選組合仍須依表格最小驗收重新確認。

## 1. 適用範圍與套件內容

- 固定上游基底：`sqlsec/Snapdragon-Hackintosh` 的 `eaa3489d52e7bc3b552530f6d96547f0ab8f8c2a`。首版固定在這個已用基底，不跟隨最新主線。
- 原始碼包：候選分支 `yoga-stable` 的完整可散布原始碼、測試、文件、授權與去識別化設定範例；不含 `.git`、建置產物、系統檔案、韌體、KC、ESP、映像或個人設定。
- 補丁包：以同一基底為起點的分功能補丁、順序與相依表、校驗值 `MANIFEST.sha256`、外部元件固定基底補丁與設定範例。主儲存庫預設組合為 `snapdragon-hackintosh/01` 至 `18` 依序套用；可選/實驗補丁在 `optional/`，外部儲存庫在 `native-metal/`、`mesa/`、`ath12kwifi/`，僅設定項目在 `config/`。
- 自行準備：macOS IPSW、從 Linux/Windows 擷取的韌體、本機 `config/machine.env`、Linux 建置環境、Mac/Xcode/Rust 建置環境。專案不提供安裝器、自動建置器或預編譯系統套件。

## 2. 如何選擇

| 需求 | 做法 |
| --- | --- |
| 從頭建置日用版 | 用原始碼包，依 [安裝教學](install.md) 準備依賴、分割區與本機身份。預設功能已包含，不要再重複套補丁。 |
| 已有固定基底原始碼 | 用補丁包，核對基底 `eaa3489` 後依第 3 節順序套用在副本；已有等價程式碼先略過並檢查。 |
| 只修一個現象 | 先在功能表找到編號，依「前置」套用最小組合。D2、S2、S4、S5 不能脫離前置單獨使用。 |
| 只調執行參數 | 用第 4 節設定範例，先記錄原檔案與原值，不把設定寫進原始碼或公開儲存庫。 |

## 3. 預設功能（依序套用）

`B1`（X1P-64-100 / 16 GB 適配，上游 #59）與 `B2`（地圖 Wi-Fi 定位快取通知，基底 `eaa3489`）已包含在基底，無新增補丁。下表「補丁」省略前綴 `snapdragon-hackintosh/`；重建範圍是與該改動相關的產物，不要求改動無關元件。

| 編號 | 現象或改進 | 補丁與前置 | 檔案 / 元件 | 重建範圍 | 最小驗收 | 撤銷 |
| --- | --- | --- | --- | --- | --- | --- |
| B3 | GPU/Wi-Fi 韌體為 zstd 壓縮時讀取失敗，或空韌體未被拒絕 | `01-B3-zstd-firmware.patch`，無前置 | `build-kc-x1e.sh`、`make-wifi-addon.py` | 建置工具；重建 KC 與 Wi-Fi addon | 一般與 `.zst` 輸入可讀，空輸入明確報錯 | 逆序 `git apply -R` |
| B4 | 冷啟動後音訊 DSP 尚未就緒，喇叭/麥克風無聲 | `02-B4-adsp-vfs-wait.patch`，無前置 | `X1EAdspPas.h` | KC | 冷啟動後喇叭、麥克風可用 | 逆序撤銷 |
| D3 | 安全顯示模式、BGRA、XR10 或 10 位全範圍色彩異常 | `03-D3-bgra-xr10.patch`，無前置 | `X1EDpu10Bit.h`、`X1EGopDisplay.cpp`、`test_iomfb_swap_compat.cpp` | KC | 安全模式、正常模式、漸層與黑白階 | 逆序撤銷 |
| D1 | 2-lane USB-C 擴充座（Pin D/F）不亮 | `04-D1-dock-pin-df.patch`，無前置 | 顯示 KC 檔案、顯示測試、`x1e-dp0d.c`、文件 | KC 與 `x1e-dp0d` 輔助程式 | 擴充座與直連分別熱插拔，查欠載；部分埠方向仍可能失敗 | 逆序撤銷 |
| D2 | 外接螢幕縮放後中央接縫 | `05-D2-single-vig-scale.patch`；前置 `04`（D1） | 顯示 KC 檔案、`test_typec_dp.cpp`、文件 | KC | 1440p 對照 2048×1152 HiDPI、中線與游標跨螢幕；`debug.x1e_dp_scale_single_vig` 預設 3 自動 | 逆序撤銷；`sysctl debug.x1e_dp_scale_single_vig=0` 可先回雙路 |
| S1 | 合蓋無偵測、快速反開狀態錯誤 | `06-S1-lid-gpio.patch`，無前置 | `X1EGopDisplay.cpp` | KC | 合蓋、快速反開均讀到正確狀態 | 逆序撤銷 |
| W1 | 開放網路無法關聯，校園入口登入失敗 | `07-W1-wifi-open-roam.patch` + 外部 `ath12kwifi/W1-Ath12kWifi-open-roam.patch`；無前置；外部前置見第 5 節 | `Ath12kWifi-open-roam.patch`、`build-supplicant-macos.sh`、外部 `prepare-supplicant.py` | 重跑 supplicant 建置與 addon 打包 | 開放網取得位址、入口登入後上網、切回加密熱點；本輪靜態套用通過，完整建置/實機需重驗 | 逆序撤銷宿主與外部 W1 |
| W2 | 冷啟動後不自動加入原 Wi-Fi | `08-W2-wifi-driver-ready-repost.patch`，無前置 | `X1EApple80211.cpp` | KC | 冷啟動後原網路自動加入 | 逆序撤銷 |
| C1 | 部分通道飽和時高光偏粉 | `09-C1-camera-highlights.patch`，無前置 | `x1e_isp.h`、CMIO 擴充、`test_highlights.c` | KC 與自行簽署啟用的 CMIO 擴充 0.3/3 | 高光無粉斑；暗部噪點、低光約 15 fps 與果凍感仍觀察；未部署 0.4/4 | 逆序撤銷並恢復舊擴充 |
| S3 | s2idle 看門狗基址錯誤、喚醒後未重新接管 | `10-S3-gwdt-rearm.patch`，無前置 | `0038-x1e-s2idle-system-sleep.patch` | XNU / KC | 定時及手動喚醒，無異常重開機；先驗關閉睡眠行為 | 逆序撤銷 |
| S2 | 外接螢幕睡眠/恢復或息屏熱插異常；關閉睡眠時合蓋不通知 | `11-S2-ext-sleep-lid-notify.patch`；前置 `04`、`05`、`06` | 顯示 KC 檔案、文件 | KC | 直充外接螢幕合蓋只滅內頁，開蓋亮度恢復，拔座重判 | 逆序撤銷 |
| S4 | 電源鍵短按/長按行為不符 | `12-S4-powerkey.patch`；前置 `04`、`05`、`11` | `X1EGopDisplay.cpp`、文件 | KC | 短按鎖屏息屏、放開不重複觸發、再按喚亮；長按硬斷電未實機驗證 | 逆序撤銷 |
| A2 | ISO9660/Joliet 格式 Office 映像無法掛載 | `13-A2-kc-cd9660.patch`，無前置 | `tools/stage1-kc/kc-keep-x1e.txt` | KC | 原 ISO 掛載、簽章檢查、安裝器首屏；不安裝 Office、不儲存入口憑證、不繞過安全檢查；本輪單補丁套用通過 | 逆序撤銷 |
| S5 | 系統睡眠預設關閉；arm64e 工具鏈 root domain `powerChangeDone` 未呼叫；CNTFRQ 為 0 時計時異常 | `14-S5-sleep-default.patch`；前置 `10`（S3） | `0038` 中的 `x1e_s2idle.c`、`IOServicePM.cpp` 等 | XNU / KC | 預設 `x1e_sleep_on=1`；保留 `(fPCDFunctionOverride \|\| IS_ROOT_DOMAIN)` 保護與 CNTFRQ=0 回退 19200000；不含 NVMe 同步追蹤/偵錯寫入。先用 `optional/S5-sleep-default-off.patch` 驗關閉行為，再驗啟用、重開讀回與恢復；過夜只在舊 KC 驗過 | 逆序撤銷；或套用 `optional/S5-sleep-default-off.patch` 改回預設 0 |
| W3 | 恢復期關閉裝置導致傳送佇列卡死 | `15-W3-wifi-recovery-guard.patch` + 外部 `ath12kwifi/W3-Ath12kWifi-recovery-guard.patch`；無前置；外部前置見第 5 節 | `Ath12kWifi-recovery-guard.patch`、`prepare-ath12k.sh`、`build-ath12k-objs.py`、外部 `nw_wifi.c`/`nw_cfg80211_control.c` | 重建 Ath12kWifi objects、KC 與 addon | 喚醒後自動重連並持續傳輸；靜態套用通過；本輪缺 Linux 建置樹，未完成物件編譯與實機確認 | 逆序撤銷宿主與外部 W3 |
| G1+G2+G3 | 騰訊會議設定 GL mipmap 崩潰；天氣多級深度紋理異常；雨滴動畫黑塊 | `16-G1-G2-G3-metal-build.patch` + 外部 `native-metal/` 全部補丁、`mesa/` 兩個補丁；無前置 | 5 個 `NativeMetal-G*.patch`、`prepare-sources-on-mac.sh` | 在 Mac 以 macOS 27 SDK/Rust nightly 重建 `NativeAdrenoMetalV2.bundle` | 本地乾淨建置成功，未上機；G1 驗 GL 重現、設定頁與音影片頁；G2 驗冷啟動/切城市/退出/像素回歸；G3 驗下雨場景；單獨相依待查 | 逆序撤銷宿主 16 與外部 G3→G2c→G2b→G2a→G1；外部回固定基底用乾淨副本 |
| D4 | 頂部閒置黑膠囊；ADT 機型不匹配 | `17-D4-adt-mac17-9.patch`，無前置 | `build-kc-x1e.sh` 預設 `--identity Mac17,9`；配置見 `config/yoga-daily/adt-params.txt` | 用本機 `machine.env` 重新產生 ADT 與 KC | 選單列、縮放、網路、音訊；保留舊 ADT 備份可回退；禁止複製他人身份欄位 | 逆序撤銷；恢復舊 ADT |
| 文件與設定 | 加入本指南、設定範例與授權/來源說明 | `18-release-docs-config.patch`，無前置 | 三語指南、`config/yoga-daily/`、`NOTICE`、三語 README 連結 | 無需重建 | 三語連結與設定範例可讀 | 逆序撤銷 |

## 4. 僅設定項目（不產生空補丁）

### G4 · 騰訊會議攝影機預覽白塊

僅適用於支援這兩個參數的 v59 bundle。範例在原始碼包 `config/yoga-daily/`（補丁包 `config/G4/`）：

- `x1e_ws_gmem_mode.example`：內容 `0`，執行路徑 `/Library/GPUBundles/x1e_ws_gmem_mode`。
- `x1e_ws_trackA_flags.example`：內容 `46`，執行路徑 `/Library/GPUBundles/x1e_ws_trackA_flags`。

先記錄兩個路徑原本是否存在與原值，備份後再複製範例到執行路徑；bundle 約每 2 秒讀取一次。恢復 v59 預設時刪除兩個檔案（預設 `mode=9`、`flags=63`）；原本存在則用備份還原。`0/46` 是候選組合，仍需單獨驗證連續預覽與視窗合成。

### D4 · ADT 參數範例

先自行執行 `tools/gen-identity.py` 產生自己的 `config/machine.env`，不要複製他人的序號、MLB、MAC 或磁碟識別碼。範例見 `config/yoga-daily/adt-params.txt`（補丁包 `config/D4/adt-params.txt`）：

```text
X1E_ADT_GAMUT=sRGB
X1E_SOC=x1p-64-100-16g
X1E_MACHINE_ENV=config/machine.env
# build-kc-x1e.sh 呼叫 build_x1e_adt.py：
#   --for-kc --no-ramdisk --window-gib 8 --lp-sip0 0x802 --identity Mac17,9 \
#   --soc x1p-64-100-16g --display-gamut sRGB --addon
```

保留舊 ADT 的已驗證備份；更新後核對選單列、縮放、網路與音訊，異常時恢復舊 ADT。

### S5 · 睡眠執行開關

候選 `0038` 預設 `x1e_sleep_on=1`，不含 NVMe 同步追蹤或偵錯寫入。執行時開關：

```sh
sysctl machdep.x1e_sleep
# 關閉：sudo sysctl -w debug.x1e_sleep_enable=0
# 啟用：sudo sysctl -w debug.x1e_sleep_enable=1
# 定時喚醒上限（秒，0 表示不設上限，最大 86400）：
sudo sysctl -w debug.x1e_sleep_max=15
```

這些是 RAM 暫存值，重開機回到核心預設；不要與系統 `pmset` 策略混同，也不要修改使用者電源策略。建議先套 `optional/S5-sleep-default-off.patch` 驗關閉行為，再切回預設並核對重開讀回與恢復。

## 5. 可選與實驗項目（先套預設組合）

以下補丁基於預設候選上下文產生，先套用 `01` 至 `18`，再按需套用並於驗證後逆序撤銷：

| 編號 | 用途與邊界 | 補丁 / 外部檔案 | 重建範圍 | 驗證與回退 |
| --- | --- | --- | --- | --- |
| A1 | 攝影機/麥克風等系統授權對話框；放寬保護，風險單列，首版預設不啟用 | `optional/A1-xnu-0016-sip-apple-internal.patch` | XNU / KC 與啟動設定 | 先專項審查；驗允許、拒絕、重新授權與保護狀態；回退原 0016 重建 |
| B5 | 記憶體 NVRAM 註冊與裝置樹 options 去重；實驗，無跨重開機持久化承諾 | `optional/B5-nvram-controller-options-dedup.patch` | KC 與平台驅動 | 本次開機讀寫測試值，重開核對不保留；逆序撤銷 |
| W4 | 睡眠期 Wi-Fi iMSI 中斷處理；實驗 | `optional/W4-wifi-msi-sleep-hooks.patch` | KC（顯示共享標頭、GopDisplay、X1EWifi） | 睡眠期間無中斷風暴，醒後網路恢復；先驗關閉睡眠行為；逆序撤銷 |
| U1 | USB 網卡喚醒後免重插；實驗 | `optional/U1-usb-xhci-set-power-state.patch` | KC | 同時驗清醒電源轉換、休眠功耗、醒後連網；驗證前不預設啟用；逆序撤銷 |
| S5-off | 將 S5 預設值改回 0 | `optional/S5-sleep-default-off.patch`（前置預設 `14`） | XNU / KC | 先驗關閉行為，再逆序撤銷並驗預設啟用 |

### 5.1 外部元件固定基底與順序

- NativeMetal：`https://github.com/UniXNU/NativeMetal.git`，`f884d7ea60213e366d6b3da4d3427ac151b41ad2`。依序套用 `native-metal/`：`NativeMetal-x1e-v59.patch`、`NativeMetal-x1e-compat.patch`、`NativeMetal-G1-gl-mipmap-targetinfo.patch`、`NativeMetal-G2a-pr106-depth-pm4.patch`、`NativeMetal-G2b-pr106-depth-frontend.patch`、`NativeMetal-G2c-argbuf-encoder.patch`、`NativeMetal-G3-f16div-pr81.patch`。
- Mesa：`https://gitlab.freedesktop.org/mesa/mesa.git`，`85fda3b36405bcaea8bffc64aa4f2651dc90770d`，依序套用 `mesa-85fda3b-x1e-ir3.patch`、`mesa-85fda3b-loop-fmad.patch`。
- Ath12kWifi：`https://github.com/UniXNU/Ath12kWifi.git`，`61c3fac122ccfdc54c4adc70eae93c545918928c`（GPL-2.0 獨立元件）。先套 `ath12kwifi/00-prereq-Ath12kWifi-x1e-overlay.patch`，再按需套 `W1-Ath12kWifi-open-roam.patch`、`W3-Ath12kWifi-recovery-guard.patch`。原始碼包腳本會自動套 overlay、W3 與 W1。

G1-G3 可逐個 `git apply -R --check` 逆序驗證；`NativeMetal-x1e-compat.patch` 不承諾單獨逆序撤銷，回固定基底請用乾淨副本。W1/W3 本輪只完成靜態套用/逆序檢查，缺 Linux 建置樹未完成物件編譯與載入確認。

## 6. 手動套用、檢查與回退

### 6.1 主儲存庫預設組合

```sh
git clone https://github.com/sqlsec/Snapdragon-Hackintosh.git
cd Snapdragon-Hackintosh
git checkout eaa3489d52e7bc3b552530f6d96547f0ab8f8c2a
git switch -c yoga-stable-rc1
U=<解包後的補丁包目錄>
for p in "$U"/snapdragon-hackintosh/[0-9][0-9]-*.patch; do
  git apply --check "$p" && git apply "$p" || exit 1
done
```

預設順序 `01` 至 `18` 已在乾淨 `eaa3489` 基底逐項檢查並套用通過。最小相依：`05` 需 `04`；`11` 需 `04+05+06`；`12` 需 `04+05+11`；`14` 需 `10`。逆序撤銷：

```sh
for p in $(ls -1 "$U"/snapdragon-hackintosh/[0-9][0-9]-*.patch | sort -r); do
  git apply -R --check "$p" && git apply -R "$p" || exit 1
done
```

### 6.2 常用驗證

```sh
python3 tools/check-bootargs-len.py
python3 tools/test_check_bootargs_len.py
cc -O2 -o /tmp/test_highlights tools/stage5-camera/test_highlights.c && /tmp/test_highlights
git diff --check
```

另可用 `tools/stage1-kc/native-display/` 下 `test_typec_dp.cpp`、`test_dp0d.c`、`test_iomfb_swap_compat.cpp`，以及 B5 的 `native-aes/test_nvram_store.cpp`。`git diff --check` 對補丁上下文空白可能警告，需與實際程式碼區分。重建完整 KC/XNU 需 Linux/Ubuntu 建置樹與工具鏈，Mac 側只能準備驅動/補丁原始碼與 Metal bundle。

## 7. 未驗證、已知問題與缺口

- 本候選尚未在 Yoga 重新部署；前次日用證據僅對應 macOS 27.3 26C62 的既有建置，不能挪用證明新候選每個組合。
- S5：預設啟用與重開讀回在舊日用建置有記錄；過夜只在舊 KC 驗過，最終長按電源硬斷電未測，先驗關閉行為仍必要。
- A2：只驗原 ISO 掛載、簽章檢查與安裝器首屏，不含 Office 安裝或啟用。
- A1：未預設啟用，未完成專項安全審查。
- B5、W4、U1：實驗項，未實機驗收，不能預設啟用。
- G1/G2/G3：本機乾淨建置 bundle 成功，尚未在 Yoga 復驗；G3 單獨相依待查。
- W1/W3：靜態套用檢查通過，缺 Linux 建置樹未完整編譯/載入；實機網路需復驗。
- G4：`0/46` 需單獨驗證預覽與合成。
- 仍未解決或未計入修復：Safari 全螢幕線、鎖屏閃線、相機低光約 15 fps 與果凍感、外放響度、登入與重開機、系統應用精簡。iPhone 個人熱點維持 macOS 原生邏輯，不列已解決。
- 本輪未重跑共享跑分，沿用既有基線。

## 8. 授權與貢獻者

本地候選整理：`yuanliang160`。基礎來自 `sqlsec/Snapdragon-Hackintosh` 及全部上游貢獻者；參考/移植的公開工作包含 PR #56、#59、#60、#61、#62、#88、#92、#93、#95（Tinnci 參與 #88/#92/#93/#95）、#106、#108、#109、#110；NativeMetal G3 移植自 [UniXNU/NativeMetal #81](https://github.com/UniXNU/NativeMetal/pull/81)；Mesa loop-fmad 來自 GuangYiDing（UniXNU `cd5d1f5d`）。

授權依檔案與元件區分：專案原創程式碼 MIT；XNU 補丁 APSL-2.0；NativeMetal 見 `tools/stage4-native-metal/LICENSE.NativeMetal`（BSD-2-Clause-Patent）；Mesa 補丁 MIT；Ath12kWifi GPL-2.0 獨立元件；詳見 `NOTICE`。本儲存庫不包含或散布任何 Apple、Qualcomm、Lenovo 二進位檔案。
