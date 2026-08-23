# Vivado Implementation Results

The complete hardware design was implemented using **Vivado 2019.1** for the **XC7Z010CLG400-1** device.

The reported resources include the complete programmable-logic system, including the JPEG accelerator, AXI DMA, AXI interconnect/SmartConnect and supporting logic.

## Resource utilization

| Resource | Used |
|---|---:|
| LUT | 9,147 |
| FF | 10,621 |
| BRAM | 3 |
| DSP | 77 |

The design uses 77 of the 80 DSP48E resources available on the Zynq-7010 device, making DSP utilization one of the main constraints of the current accelerator architecture.

## Timing

| Metric | Result |
|---|---:|
| Worst Negative Slack (WNS) | +0.355 ns |
| Total Negative Slack (TNS) | 0.000 ns |
| Worst Hold Slack (WHS) | +0.013 ns |
| Total Hold Slack (THS) | 0.000 ns |
| Failing endpoints | 0 |

Vivado reports that all user-specified timing constraints are met.

## Power estimate

Vivado reports an estimated total on-chip power of approximately:

**1.536 W**

This is a tool-generated estimate rather than a physical board power measurement.
