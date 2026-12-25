# Yoga daily configuration examples / 日用版配置示例 / 日用版設定範例

These files are examples only. Nothing in this directory is installed by a script.
本目录只是示例，不会由脚本自动安装。不要把序列号、MLB、MAC、磁盘标识或个人设置写进仓库。

## G4 / 腾讯会议预览白块 / 騰訊會議預覽白塊

- `x1e_ws_gmem_mode.example` -> `/Library/GPUBundles/x1e_ws_gmem_mode` (`0`)
- `x1e_ws_trackA_flags.example` -> `/Library/GPUBundles/x1e_ws_trackA_flags` (`46`)

Only for the v59 NativeMetal bundle that supports these runtime knobs; it reads both paths about every
2 seconds. 仅适用于支持这两个运行参数的 v59 bundle，约每 2 秒读取一次。Back up any existing files and
记录原本是否存在及原值。To restore v59 defaults, remove both files (defaults `9` and `63`) or restore your
backups. `0/46` remains a candidate combination and needs its own preview/compositing check.
恢复 v59 默认时删除这两个文件（默认 `9` 和 `63`），原本存在则还原备份；`0/46` 仍需单独验证。

## D4 / ADT 参数 / ADT 參數

`adt-params.txt` lists the ADT generation parameters used by `build-kc-x1e.sh` for the 14Q8X9 16 GB
profile. Always run `tools/gen-identity.py` and create your own `config/machine.env`; never reuse or
publish another machine's identity or disk IDs. Keep a verified backup of the previous ADT and restore it
to roll back. 总是先生成自己的 `config/machine.env`，保留旧 ADT 备份用于回退。

Full descriptions, dependencies, verification and rollback steps are in
`docs/zh-CN/yoga-daily.md`, `docs/zh-TW/yoga-daily.md` and `docs/en/yoga-daily.md`.
