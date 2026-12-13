# OpelXID Board Test Example

This example is a hardware probing utility for a voltmeter.

It does not use the Opel MID protocol. It drives the 2N2222 transistor outputs
and reads separate bus inputs so you can verify wiring and inverted output behavior.

## Behavior

- Every 1 second, SDA, SCL, and MRQ are toggled together between low and high.
- OUT GPIOs remain push-pull outputs (`GPIO_MODE_OUTPUT`): high pulls the bus
  low through the transistor; low releases the bus to its external pull-up.
- IN GPIOs remain inputs and report actual bus levels after a settling delay.
- Mismatched feedback is logged as an error; probing continues.
- Internal pull-ups and pull-downs are disabled.

## Configuration

Run `idf.py menuconfig` and open:

- `OpelXID Board Test Configuration`

Set:

- SDA IN / OUT GPIO pins (defaults: 1 / 2)
- SCL IN / OUT GPIO pins (defaults: 4 / 5)
- MRQ IN / OUT GPIO pins (defaults: 9 / 10)

All six pins must be distinct. IN signals must be non-inverting and 3.3V-safe.
There is no transistor OE control. See [WIRING.md](../../WIRING.md).
Existing shared-pin settings must be replaced with the six `_IN`/`_OUT` settings.

## Build and Run

```bash
cd examples/boardtest
idf.py set-target esp32s3
idf.py build
idf.py flash monitor
```

The default console uses native USB Serial/JTAG on ESP32-S3. Watch logs for
the bus target, inverted OUT GPIO levels, and IN feedback while probing pins.
