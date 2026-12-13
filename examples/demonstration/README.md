# OpelXID Demonstration Example

This example provides an interactive demonstration of all OpelXID library features, designed for exploring the display capabilities and documenting 7-bit code mappings.

## What It Does

The demonstration offers an interactive menu with five demonstrations:

1. **Character Set** — Displays all printable ASCII characters (0x20–0x7E) in groups matching your display width. Useful for verifying character rendering.

2. **Non-printable Codes** — Tests non-printable 7-bit payload values (0x00–0x1F and 0x7F). As you observe the hardware behavior, the built-in table documents which codes display correctly and what they show.

3. **All Symbols** — Toggles each symbol individually to verify all symbol flags work correctly (RDS, TP, STEREO, AS, etc.). Press return between each test.

4. **Edge Cases** — Tests boundary conditions like empty strings, text longer than display width, and non-printable character substitution.

5. **Run All** — Executes all demonstrations in sequence.

6. **Set Time (RFC3339)** — Sets the ESP32 UTC clock from an RFC3339 timestamp (for example `2026-08-06T13:51:00+01:00`) and stores the local UTC offset.

7. **Time Sync (RDS MJD)** — Uses the current ESP32 UTC clock and stored local offset to build an RDS-style MJD time payload, then sends a hardware time-sync update. This is gated on `set-time` having been called first.

## Building and Running

### Prerequisites

- ESP-IDF installed and set up
- ESP32 board connected to your computer
- Display properly wired to the ESP32 (see [WIRING.md](../../WIRING.md))
- Serial connection to monitor output and provide interactive input

### Build Steps

```bash
cd examples/demonstration
idf.py set-target esp32s3

# Open configuration menu to match your hardware
idf.py menuconfig
# Navigate: OpelXID Demonstration Configuration
# - Select display type (TID-8 or TID-10/MID)
# - Set separate IN/OUT pins (SDA=1/2, SCL=4/5, MRQ=9/10)

# Build the project
idf.py build

# Flash to ESP32
idf.py flash

# Start interactive monitoring
idf.py monitor
# (Press Ctrl+] to exit monitor)
```

### Default Configuration

- **Display Type**: TID-10/MID (10-digit display)
- **Target / Console**: ESP32-S3 / native USB Serial/JTAG
- **GPIO Pins (IN/OUT)**: SDA=1/2, SCL=4/5, MRQ=9/10

OUT high pulls the bus low through a 2N2222; OUT low releases it high.
IN pins require non-inverting, 3.3V-safe bus feedback. Modify via
`idf.py menuconfig` if your hardware differs. Existing shared-pin settings
must be replaced with the six `_IN`/`_OUT` settings.

For an existing ESP32-S3 build, regenerate the configuration after updating
the GPIO interface:

```bash
idf.py reconfigure
idf.py build
```

This preserves unrelated settings and adds the new IN/OUT defaults. A plain
build can otherwise use a stale generated configuration and fail with
`CONFIG_OPEL_DISPLAY_PIN_*_IN` / `*_OUT` undeclared errors. Verify the six pins
in `idf.py menuconfig` before flashing.

## Interactive Menu

After flashing, the demonstration displays a menu:

```
╔════════════════════════════════════════╗
║   OpelXID MID/TID Demonstration Menu   ║
╠════════════════════════════════════════╣
║ 1. Character Set (all printable ASCII) ║
║ 2. Non-printable codes (0x00–0x1F,7F)  ║
║ 3. All Symbols (Radio/Tape/CD)         ║
║ 4. Edge Cases                          ║
║ 5. Run All Demonstrations              ║
║ 6. Time Sync (UTC timestamp)           ║
║ 7. Exit                                ║
╚════════════════════════════════════════╝

Select (1–7): _
```

Select a demonstration by number and press return. Each test prompts you to press return before proceeding to the next action, giving you time to observe the display output.

## Discovering Non-Printable Codes

As you test characters with option 2, the code includes a table structure ready to document findings:

```c
struct {
    uint8_t code;
    uint8_t display_output;
    const char *note;
} char_map[];
```

When you discover which control/DEL codes produce useful or unusual output, you can add entries to this table to build a mapping for your specific hardware.

## Example Usage

```
Select (1–7): 1
Showing all printable characters in groups of 10:

0x20-0x29: ' !"#$%&' ()'
Press return to continue... _

0x2A-0x33:  *+,-./0123
Press return to continue... _

...
```

### Set-Time + Time-Sync Example

```
Select (1–7): 6

opelxid> set-time 2026-08-06T13:51:00+01:00
System UTC time set to 2026-08-06T12:51:00Z
Stored UTC offset: +01:00 (3600 seconds)

opelxid> time-sync
Time sync sent (clock payload): [0x77 0xA4 0xB3 0x30 0x80]
  MJD=61257 UTC=2026-08-06T12:51:00Z offset=+01:00
```

The demo supplies the same packed five-byte clock-time payload as Zafira:
17-bit MJD, 5-bit UTC hour, 6-bit UTC minute, 1-bit offset sign, and 5-bit
half-hour offset magnitude, followed by six zero padding bits. This is not
raw RDS block data. The library converts it into the display frame, preserving
odd MJD dates and negative UTC offsets. The function signature is unchanged,
but callers must supply five bytes rather than the former four-byte layout.

## See Also

- [WIRING.md](../../WIRING.md) — How to physically connect the ESP32 to the display
- [examples/basic_text/README.md](../basic_text/README.md) — Minimal "Hello World" example
- Main project [README.md](../../README.md)
