# Oxygen Detector

A battery-powered O2 meter built on a Seeed XIAO ESP32-C3, used to verify that
beer kegs have been properly purged of oxygen with CO2. A low reading is the
goal: the buzzer chirps once the oxygen level drops below the target, signalling
that the purge worked.

## Hardware

| XIAO pin | GPIO | Role | Connects to |
|---|---|---|---|
| D0 / A0 | GPIO2 | Battery voltage sense (ADC) | Midpoint of the voltage divider (between R1 and R2) |
| D4 / SDA | GPIO6 | I2C data | OLED SDA *and* O2 sensor SDA (shared bus) |
| D5 / SCL | GPIO7 | I2C clock | OLED SCL *and* O2 sensor SCL (shared bus) |
| D10 | GPIO10 | Buzzer drive (active buzzer) | Buzzer + lead |
| 3V3 | — | 3.3 V regulated out | OLED VCC and O2 sensor VCC |
| GND | — | Ground (common) | OLED GND, O2 GND, buzzer −, divider R2 bottom, LiPo − |
| BAT + | — | Battery input + onboard charging | LiPo + |
| BAT − | — | Battery ground + charging | LiPo − (same net as GND) |

Components:

- **OLED** — SSD1306, 128x32, I2C address 0x3C
- **O2 sensor** — DFRobot Gravity SEN0322, I2C address 0x73 (`ADDRESS_3`)
- **Buzzer** — active (self-oscillating) buzzer driven straight off GPIO10, no transistor
- **Battery** — 1S LiPo through the underside BAT pads; the XIAO's onboard charger tops it up over USB-C

The OLED and O2 sensor share the single I2C bus on D4/D5 — different addresses,
so no conflict.

### Battery voltage divider (LiPo+ -> A0)

Two equal resistors halve the pack voltage so a full ~4.2 V LiPo stays inside
the 3.3 V ADC range; the firmware multiplies the reading back up by
`BATTERY_DIVIDER`. Use equal resistors, e.g. R1 = R2 = 100 kOhm (high values
keep the idle drain tiny). For unequal resistors, set
`BATTERY_DIVIDER = (R1 + R2) / R2` to match.

### Pin notes

- The buzzer must be on **D10**, not D6. D6/GPIO21 is UART0 TX, so the ROM boot
  log chirps the buzzer at every power-up.
- Unused: D1, D2, D3, D6, D7, D8, D9 and the 5V pad.

## Firmware

Built with [PlatformIO](https://platformio.org/) against the Arduino framework.

```
pio run                  # build
pio run --target upload  # build and flash
pio device monitor -b 115200
```

Behaviour: a battery-percentage splash for 3 s at boot (which doubles as O2
sensor warm-up), then a live O2 reading refreshed roughly once a second. When
the reading falls below `OXYGEN_ALARM_THRESHOLD` the buzzer sounds three short
beeps and repeats every 5 s while it stays below.

### Tuning

| Constant | Current | Meaning |
|---|---|---|
| `OXYGEN_ALARM_THRESHOLD` | `0.5f` | Beep below this O2 %. ~0.5% leaves roughly 350 ppb of packaging oxygen in a 19 L keg with 1 L headspace, and is about the lowest a cell calibrated at 20.9% can credibly resolve. |
| `OXYGEN_COLLECT_NUMBER` | `3` | Samples the library averages per read. Lower = jumpier but less lag (~3 s of filter delay here). |
| `ALARM_REPEAT_MS` | `5000` | Gap between repeat beeps while still below threshold. |

### Measurement caveats

- The sensor reads oxygen **partial pressure**, so gas must be vented to
  atmospheric before measuring — 1% O2 at 2 bar absolute reads as ~2%.
- The galvanic cell's own response time is ~15 s, so allow roughly half a minute
  after gas flow stops before trusting the number.
