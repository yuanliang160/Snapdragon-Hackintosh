# PR #59 raw benchmark logs (before / after, 3-run medians)

Hardware: Lenovo Yoga Slim 7 14Q8X9 (83ED), Snapdragon X1P-64-100 (10 cores, 4+3+3), 16 GiB RAM.
OS: macOS 27.3 (26C62), Darwin 25.5.0, 90 Hz internal display, AC power. Benchmark entry: `macos-dp` (`macOS 27 (90 Hz, native GPU, USB-C displays)`), identical `kern.bootargs` in both runs (byte-for-byte match).

- `before/`: baseline merge build commit `3df067f36a1df6b4a20cdad0da72fb626ca364b9` (`merge/main-c0d3d98`), `kc-x1e.macho` sha256 `7d97452ece2a6bf47927dfc76803d7d402c814249b2d80973719d9b51b4c9227`. Hardcoded 10-core topology and 10-core MEMLAT masks.
- `after/`: same `3df067f` tree plus PR #59 code changes (PR #59 `2e70dae` runtime topology/memlat changes), `kc-x1e.macho` sha256 `8bdace556e77998f85ca84392927411ec30668fa71bc645195dac21dddd59328`. Only `kc-x1e.macho` on the ESP was swapped between runs; ADT sidecar, `unixnu.toml`, and `BootOrder` were unchanged.

Why integrated build: `origin/main` (`c0d3d98`) defaults to a 12-core / 32 GiB ADT and cannot boot this 10-core / 16 GiB machine, and this macOS installation also relies on local display (`&b38`/`b3a8` pixel format), NVRAM and ADSP bring-up fixes present in `3df067f` (upstream PR #63 describes the same `WindowServer` `b3a8` SIGABRT loop). Building PR #59 directly on `origin/main` caused a `WindowServer` SIGABRT loop on this install; applying PR #59 on `3df067f` isolates PR #59 as the single variable.

Method (`tools/pr-perf/run-pr-bench.sh` with workspace helpers `gpu_microbench`, `pixels`, `auto_safari_drag`):
- Stage 1 (Safari not running): `--runs 3 --sysinfo --with-microbench --with-pixels` (microbench DCVS + OPP11 lock restored to 0 after each run; `pixel_regression` with `NATIVE_METAL_SINGLE_SAMPLE=0`).
- Stage 2: Safari front window bounds set to 1100×640 at (160,120); verified movement via `mid_xy`/`end_xy` in `safari-drag-r*.txt`; `--runs 3 --with-safari`.
- Stage 3 (Safari quit): `--runs 3 --with-gb7` (Geekbench 7.1.2 CPU / Metal / OpenCL × 3 rounds).

Notes:
- Pixel comparison reports (`pixels-compare-r*.txt`) and run summaries are included; raw pixel framebuffers are omitted to keep the branch small.
- Geekbench Browser upload returned placeholder ID `0` (`https://browser.geekbench.com/v7/cpu/0` and `/v7/gpu/0`) on this machine despite printing "Upload succeeded"; scores were parsed from local logs.
- `hw.memsize` on `after` = `17,179,869,184` bytes (exact 16 GiB, verifying the 0035 12–16 GiB rounding fix), `hw.ncpu` = `10`; `debug.x1e_memlat_status` = `run=1 ... fail=0/0`.
