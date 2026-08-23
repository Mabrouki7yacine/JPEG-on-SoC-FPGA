# Runtime Benchmark

Preliminary end-to-end timing measured on the Zynq-7010 platform for the current JPEG encoder implementation.

## Test result

| Stage | Time |
|---|---:|
| BMP read from SD card | 45.804 ms |
| BMP → JPEG processing | 61.480 ms |
| ↳ PL/DMA stage | 19.919 ms |
| JPEG write to SD card | 11.544 ms |
| **Total end-to-end** | **118.828 ms** |

The encoded entropy payload for this run was:

- **173,440 bits**
- **21,680 bytes**

## Important note

The `PL/DMA stage` measurement includes more than the execution time of the DCT/quantization accelerator itself. It also includes DMA setup, memory transfers, cache maintenance and software polling.

Therefore, the current **19.919 ms** result should not be interpreted as the pure PL execution latency.

Similarly, these results do not yet demonstrate a speedup over a software-only implementation.

A CPU-only implementation of the same DCT and quantization stages is still required for a fair comparison.
