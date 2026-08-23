# HLS Synthesis Results

The JPEG accelerator implements the 2-D DCT and quantization stages in programmable logic.

## Synthesis configuration

| Parameter | Value |
|---|---:|
| Target clock period | 10.00 ns |
| Target frequency | 100 MHz |
| HLS estimated clock period | 8.750 ns |

> The estimated clock period is an HLS synthesis estimate. Final timing is evaluated separately after Vivado implementation.

## Resource estimates

| Resource | Used | Available | Utilization |
|---|---:|---:|---:|
| BRAM_18K | 0 | 120 | 0% |
| DSP48E | 72 | 80 | 90% |
| FF | 11,848 | 35,200 | 33% |
| LUT | 7,890 | 17,600 | 44% |

The high DSP utilization is mainly due to the parallelized DCT computation. The current implementation prioritizes computational parallelism over resource minimization.

## Latency

Vivado HLS does not provide a fixed top-level latency for `my_core` because the accelerator operates as a streaming design.

Individual synthesized functions show fixed pipeline characteristics, but these should not be interpreted as the complete MCU processing latency.

End-to-end accelerator performance is therefore measured on the Zynq platform, including AXI DMA transfers, and reported separately.
