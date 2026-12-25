| 项目 · Item | 共享基线（前 · before） | 本批合并构建（后 · after） | 变化 · Δ |
| --- | ---: | ---: | ---: |
| GB7 CPU Single-Core | 2211 | 2225 | +0.63% |
| GB7 CPU Multi-Core | 14396 | 14760 | +2.53% |
| GB7 Metal | 21205 | 21232 | +0.13% |
| GB7 OpenCL | 15703 | 15817 | +0.73% |
| GPU BW `BENCH_BW_VEC4` (GB/s) | 75.22 | 73.79 | -1.90% |
| Safari drag avg FPS / 1% low | 89.97 / 89.93 | 89.99 / 89.93 | +0.02% / +0.01% |
| `pixel_regression` | 21 / 21 | 21 / 21 | 0 错误像素 |

3 轮原始值：GB7 CPU 单核 2227/2225/2215、多核 14747/14760/14846；Metal 21372/21220/21232；OpenCL 15750/15821/15817；`BENCH_BW_VEC4` DCVS 73.34/73.87/73.79（OPP11 73.98/73.91/73.79）；Safari avg 90.003/89.990/89.990、1% low 89.928/89.933/89.935；`pixel_regression` 3/3 轮 `Total wrong pixels: 0`（21/21）。
