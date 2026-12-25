# 睡眠与显示 PR 批次共享性能原始数据（2026-12-25）

本目录保存本批三个候选 PR 共用的同机前后性能数据，供 PR 描述引用。

- `before/`：同机共享基线 `prA-before-merged`（此前 #59/#60/#61 已共用的合并构建 `3df067f3` / KC `7d97452e…` 的 3 轮中位数与原始日志）。
- `after/`：本批三个 PR 合并构建 `bench/pr-batch@37ebb85`（KC `2525a4a5…`，与最终三个 PR 分支并集逐文件一致）的改动后 3 轮测量结果。
- `comparison.md`：前后 3 轮中位数对比表。

条件与方法：同一台 Lenovo Yoga Slim 7 14Q8X9（83ED / Snapdragon X1P-64-100 / 10 核 / 16 GB），macOS 27.3（26C62）/ Darwin 25.5.0，默认 `macos-dp` 启动项，90 Hz；每项 3 轮取中位数；Safari 拖窗窗口 1100×640，三轮均实际移动（`mid_xy=(164,195)`、`end_xy=(160,120)`，`drag_fail=0`），GB7 前关闭 Safari；microbench 分别记录 DCVS 与 OPP11，测试后 `debug.x1e_gpu_opp_lock` 已还原为 0。基线测量时 AC 96%；后测时 AC 80%（用户设置 80% 充电上限，`not charging`），未改动设置。

说明：
- Geekbench 7.1.2 自动上传返回占位结果 ID `0`（`/v7/cpu/0`、`/v7/gpu/0`），无法提供有效 Geekbench Browser 链接；分数取自本目录原始日志。
- 辅助 microbench 项 `BW_SCALAR` 后测中位 66.39 GB/s 低于共享基线 73.22 GB/s，`DISPATCH_RAW`/`SUBMIT_SYNC` 也有波动；按要求不做第二次改动后复测，PR 主表使用 `BENCH_BW_VEC4`（-1.90%，在 ±2% 内）并如实记录辅助项。
- 已脱敏：替换了主机名与内核构建用户名；未包含像素帧缓存图片（`pixels-yoga-r*`）；不含原始内核日志、序列号、UUID、内网 IP、个人路径或密码。
