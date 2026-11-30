# I2C

See the [common configuration convention](../README.md).

- [controller.c](controller.c) selects the instance, SCL/SDA pins, clock tree, bus frequency, and pull-up policy, then shows a bounded write.
- [target.c](target.c) selects the instance, pins, clock tree, seven-bit address, pull-up policy, and clock-stretching policy.

The caller supplies the device routes and electrical parameters. Controller timing defaults to a 1000 ns rise and 300 ns fall for standard mode. Use `stmini_i2c_controller_with_rise_time_ns()` / `with_fall_time_ns()` for measured timings; fast mode requires rise <=300 ns. The computed clock is no faster than the requested bus frequency. Controller and target are distinct interfaces; the target does not select the bus frequency. Seven-bit addresses are unshifted; the driver forms the address/RW byte. Backend validation must reject unsupported roles, addresses, timings, or pin routes.

The controller owns its configured pins and borrows the clock tree. `write()` returns a status and a byte count so partial progress remains visible on error. Its timeout is for the entire operation, not restarted for each byte. For target servicing, call `stmini_i2c_target_wait_address()` and then `stmini_i2c_target_receive()` or `stmini_i2c_target_transmit()` for the reported direction. The address flag remains pending until servicing starts; respond promptly when clock stretching is enabled. RX ends on STOP or repeated START. TX counts bytes queued, which may include a byte not clocked if the controller ends its read early. Application framing remains separate.


For foreground applications that must keep running during bus activity, `stmini_i2c_target_listen()` enables an interrupt mailbox. Its RX buffer stays owned by the caller at a stable address. Poll `stmini_i2c_target_request()`; RESOURCE_BUSY means no request is complete. On success, inspect both length and transfer status before executing the frame, then call `stmini_i2c_target_respond()` with stable response bytes. A queued read/write address remains stretched until this response is supplied. STOP and repeated START both end a request. Oversized writes are drained and reported OVERFLOW. NACK ends reads normally; each read starts at response byte zero and extra bytes return 0xff. The initial response is all 0xff. Do not mutate the TX buffer until a new completed request is available (or the bus is idle for initial seeding). No application callback runs in the ISR. Deinitializing the target disables listening and releases its event/error IRQs. The optional default vector forwarding handles I2C1/2/3 where implemented; custom vectors must call `stmini_device_on_irq()` for both IRQs.

Mailbox mode is mutually exclusive with the blocking target API and requires clock stretching. It has no automatic bus deadline; a stalled controller does not block the CPU. The application/controller must recover an abandoned physical bus as appropriate.
