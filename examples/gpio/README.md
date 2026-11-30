# GPIO

See the [common configuration convention](../README.md).

- [inputs.c](inputs.c): input with caller-selected pin and pull configuration, followed by a read.
- [outputs.c](outputs.c): push-pull output with an explicit initial level, followed by a write.
- [open_drain.c](open_drain.c): an initially released open-drain line that can be driven LOW or released.

Pin assignments and electrical bias come from the caller. The output's initial latch is established before enabling its output mode. Open-drain release stops actively driving the line; its sampled voltage depends on external circuitry and pulls. It does not actively drive HIGH.

`read()` observes the pin through its existing handle, without creating a second owner. Device/BSP rules must protect pins reserved for debug, oscillators, or another peripheral.
