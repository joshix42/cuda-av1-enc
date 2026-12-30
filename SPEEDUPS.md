# Speedups on top of v0.3.0

By Joshix42 & Claude.

The output is byte-identical to v0.3.0 (all four presets, 8 and 10 bit, `-q`, `--bitrate`, `--keepgrain 1`). Tested on Linux with a GTX 1080 Ti only.

## Result

Frames per second of the whole encoder, 1920x800, 10 bit, 360 frames, median of 5 runs. A CPU encoder was running beside it, so look at the differences more than at the absolute numbers.

| After step | `best -q 84` | `best --keepgrain 1 -q 113` |
|---|---|---|
| v0.3.0 | 93.2 | 117.2 |
| 1. Texture, one kernel per block size | 95.4 | 121.5 |
| 2. Neighbours read once | 95.7 | 122.0 |
| 3. Four frames in flight | **107.0 (+15 %)** | **132.4 (+13 %)** |

## What is done in which stage

| Stage of the encoder | Kernel | Change |
|---|---|---|
| Reference frame is finished | `k_totex` (new) | Copies the 16 sub-pixel planes into a CUDA array, four pixels per texel. Costs 18 ms per 129 frames. |
| Fine motion search | `k_refine8`, `16`, `32`, `64` (were `k_refine`) | Pixels come from the texture: one `tex2Dgather` returns two rows of eight pixels and calculates the address itself. One kernel per block size instead of one for all. 113 -> 70 ms per 129 frames. |
| Block decisions that read reference pixels | all users of `cellRef`, such as `k_mergs` and `k_lk` | The same texture reads. Small gain, because `k_mergs` mostly waits for its order and not for pixels. |
| Merge decisions | `k_mergs` | The 36 cells around a superblock are read once instead of again for every candidate, and the cost cache is loaded in one go. 232 -> 221 ms per 129 frames. |
| Frame scheduling (CPU) | - | `--lanes` is 4 by default, was 2. While blocks of one frame wait for their neighbours, other frames use the card. About 150 MB more video memory; `--lanes 2` gives the old behaviour. |
| Profiling | - | `--prof` no longer crashes with more than two lanes. |

The kernel times were measured one frame at a time in test copies of the same code.

## Tried, but not included

- More threads per group, more groups per processor, a queue of ready blocks for the intra blocks: 0 to 2 %.
- Guessing the result of a neighbour in `k_mergs` and checking it afterwards: right in 73 to 96 % of the cases, but only 2 % less time in this kernel.
- 16-bit multiplications for the addresses: no gain.

---

Co-authors: Joshix42 & Claude
