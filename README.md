# OpelXID

ESP-IDF component for driving Vauxhall/Opel MID and TID displays from an ESP32.

## GPIO interface

Each of the three bus lines uses separate IN and OUT GPIOs:

| Bus line | IN GPIO | OUT GPIO |
|---|---|---|
| SDA | 1 | 2 |
| SCL | 4 | 5 |
| MRQ | 9 | 10 |

IN pins sense the bus through a non-inverting, 3.3V-safe interface. Each OUT
pin drives a 2N2222 pull-down transistor: **OUT high = bus low; OUT low = bus
released/high**. External pull-ups raise released lines. See [WIRING.md](WIRING.md).

The configuration API now uses `pin_sda_in`, `pin_sda_out`, `pin_scl_in`,
`pin_scl_out`, `pin_mrq_in`, and `pin_mrq_out` instead of the three shared-pin
fields. All six pins must be distinct. Example menuconfig settings likewise
use separate `_IN` and `_OUT` suffixes. Run `idf.py reconfigure` before building
an existing project so its generated configuration includes the new settings,
then verify the six GPIO assignments in `idf.py menuconfig`.

Examples target **ESP32-S3** and use the native USB Serial/JTAG console.
GPIOs 9 and 10 are reserved for flash on typical original ESP32 boards, and
GPIO 1 conflicts with their default UART console; use different assignments
and console settings if targeting another board.

GPIO regression tests for the ESP-IDF Unity test runner are in
[components/opel_mid/test](components/opel_mid/test). They mock GPIOs to check
initialization, output inversion, SDA release/ACK handling, and power-on
feedback/error recovery without a connected display.

## Display variants

Three display types are supported. They share the same 3-wire bus (SDA, SCL, MRQ)
and the same underlying protocol, but differ in slave address, frame layout, and
the number of physical character positions.

### 8-digit TID (`OPEL_MID_TYPE_TID_8`)

Fitted to the **Astra F** and **Corsa B / Tigra**.

| Property | Value |
|---|---|
| Slave address | `0x4A` (74 decimal) |
| Symbol bytes per frame | 2 (Radio Status, Tape Status) |
| Data bytes per frame | 8 |
| Total bytes per frame | 1 (address) + 2 (symbols) + 8 (data) = **11** |

The two symbol bytes carry icons for RDS, TP, Stereo, AS, Dolby B/C, CPS, cr,
and CD-In. There is no CD Status byte. Any `cd` field in `opel_mid_symbols_t`
is silently ignored for this type.

### 10-digit TID (`OPEL_MID_TYPE_TID_10`)

Fitted to the **Astra G** and **Corsa C**.

| Property | Value |
|---|---|
| Slave address | `0x4D` (77 decimal) |
| Symbol bytes per frame | 3 (Radio Status, Tape Status, CD Status) |
| Data bytes per frame | 10 |
| Total bytes per frame | 1 (address) + 3 (symbols) + 10 (data) = **14** |

The third symbol byte adds CD-specific icons (Track, RDM, PGM, DISC). The two
extra data character positions mean the display can show wider text than the
8-digit variant without truncation or padding.

### MID (Multi Information Display)

The MID is the larger, dot-matrix instrument-cluster display found in some Astra G
and Zafira A models. It communicates on the **same 3-wire bus** and uses the
**same `0x4D` slave address and 10-byte frame format** as the 10-digit TID.

From the protocol perspective the MID and the 10-digit TID are therefore
**identical**; use `OPEL_MID_TYPE_TID_10` for both. The visual difference
(dot-matrix vs. segmented characters) is entirely internal to the display unit
and requires no driver changes.

### Summary

| Constant | Display | Address | Symbol bytes | Data bytes |
|---|---|---|---|---|
| `OPEL_MID_TYPE_TID_8` | Astra F, Corsa B, Tigra | `0x4A` | 2 | 8 |
| `OPEL_MID_TYPE_TID_10` | Astra G, Corsa C, MID | `0x4D` | 3 | 10 |
