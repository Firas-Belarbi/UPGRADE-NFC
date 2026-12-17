# UPGRADE NFC

**A handheld ESP32-based NFC learning and prototyping device.**

UPGRADE NFC is a student-built electronics project that combines a PN532 reader, a color TFT display, a joystick-controlled interface, persistent flash storage, and a custom 3D-printed enclosure. The project explores embedded systems, SPI communication, NFC data formats, circuit measurements, and mechanical design using affordable, individually purchased modules.

![Finished UPGRADE NFC prototype on a workbench](photos/finished-device-privacy-edit.png)

*Finished prototype with external USB power bank. Original project photograph, AI-assisted privacy removal and clarity enhancement; not a CAD render or a new hardware design.*

## Features

| Mode | Function |
| --- | --- |
| SCAN | Identify supported 13.56 MHz tags and inspect available information. |
| COPY | Read accessible information and save a record in ESP32 flash. |
| WRITE | Write a text or URL NDEF message to a compatible, blank laboratory tag. |
| STORAGE | Browse up to six persistent records and select the active source. |
| CLONE | Transfer supported NDEF content from a registered laboratory source to a compatible blank tag. Does not duplicate UID, keys or RF identity. |
| EMULATE | Experimental Type 4 NDEF target mode for laboratory demonstrations. Reader compatibility is not guaranteed. |
| VERIFY | Compare NDEF content with the selected stored source. |
| ERASE | Remove NDEF content from eligible registered test tags; retain card identity. |

The interface uses a purple-on-dark visual theme, with the directional joystick for navigation. The final version stores records internally using ESP32 Preferences/NVS; a microSD card is not required.

**Scope:** This is an educational NFC data tool, not a universal credential duplicator. Protected memory may be unreadable; a detected UID does not establish access to card data. Never test writes on payment, campus, transport, identity or building-access cards. Use blank tags you own and have permission to modify.

## Hardware

| Component | Specification |
| --- | --- |
| Microcontroller | ESP32-WROOM-32, 30-pin development board, micro-USB |
| NFC reader | PN532 V3, SPI interface, 13.56 MHz |
| Display | ST7735S TFT, 1.8 inch, 128 × 160 pixels |
| Input | Two-axis analog joystick with push button |
| Circuit board | 90 × 70 mm perforated board |
| Indicator | Salvaged white SMD LED and nominal 180 Ω resistor (178.5 Ω measured) |
| Power | 5 V USB input / external power bank; onboard 3.3 V rail |
| Enclosure | Custom printed panel assembly; editable OpenSCAD source |

Separate display and joystick modules were chosen instead of a more expensive ESP32 board with an integrated touchscreen. The reader stands vertically at the right-hand wall of the case.

![Assembled modules on the perfboard](photos/assembled-front.jpg)

## Wiring

The TFT and PN532 share one SPI bus with separate chip-select pins. The joystick uses two ADC inputs and an active-low button.

| ESP32 | Peripheral | Signal |
| --- | --- | --- |
| 3V3 | PN532, TFT, joystick | Supply |
| GND | All modules | Common ground |
| GPIO18 | PN532 SCK, TFT SCK | SPI clock |
| GPIO23 | PN532 MOSI, TFT SDA | SPI data out |
| GPIO19 | PN532 MISO | SPI data in |
| GPIO27 | PN532 SS | NFC chip select |
| GPIO26 | TFT CS | Display chip select |
| GPIO25 | TFT DC | Data/command |
| GPIO33 | TFT RES | Reset |
| GPIO34 | Joystick VRx | ADC X |
| GPIO35 | Joystick VRy | ADC Y |
| GPIO32 | Joystick SW | Button |

Supply the joystick at 3.3 V so its analog outputs remain compatible with the ESP32. The tested PN532 board uses SPI mode (switch 1 OFF, switch 2 ON); verify the setting for the exact module revision. The display backlight pin was not independently confirmed, so it remains undocumented rather than guessed.

[Full wiring and electrical notes](hardware/README.md) · [Editable KiCad schematic](hardware/UPGRADE.kicad_sch)

![Module-level electrical schematic](hardware/UPGRADE_schematic.svg)

## Firmware setup

1. Install [Arduino IDE](https://www.arduino.cc/en/software) and the ESP32 board package from Espressif.
2. In Library Manager, install **Adafruit PN532**, **Adafruit GFX Library**, **Adafruit ST7735 and ST7789 Library**, and **Adafruit BusIO**. SPI and Preferences are part of the ESP32 Arduino core.
3. Open [UPGRADE_NFC_Purple.ino](firmware/UPGRADE_NFC_Purple/UPGRADE_NFC_Purple.ino) from its matching sketch directory.
4. Select **ESP32 Dev Module**, select the board's actual serial port, verify, then upload.
5. Open Serial Monitor at **115200 baud**, with Newline selected.

The original prototype used ESP32 Arduino core 4.0.0 and PN532 1.3.4, ST7735/ST7789 1.12.0, GFX 2.0.0 and BusIO 1.17.4. The public sketch is a minimally sanitized copy of the final purple firmware; it has not been freshly compiled or tested on the physical device after sanitization.

### Laboratory demonstration

Use two compatible blank laboratory tags. From the menu, choose WRITE and use the default demo URL or a short text message. Read the first tag back, select its stored record, use CLONE to transfer its NDEF content to the second tag, and use VERIFY to compare the payload. An independent compatible NFC reader or phone is recommended for confirming the written text or URL. Test EMULATE separately with a compatible reader; do not infer RF identity emulation from a status message.

For custom content, send a line such as `TEXT:Hello from UPGRADE NFC` or `URL:https://example.com/` via Serial Monitor, then select WRITE → SERIAL DRAFT. The payload limit is 78 UTF-8 bytes. Up/down browses, right selects, and left goes back in most screens; pressing the joystick confirms and holding it cancels where supported.

[Detailed test checklist and limitations](docs/TESTING.md)

## Electrical validation

| Measurement | Observed result |
| --- | ---: |
| USB/VIN input | 4.97 V |
| ESP32 3.3 V rail, after repair, USB power | 3.30 V |
| TFT supply | 3.24 V |
| PN532 supply, after contact correction | 3.24 V |
| Joystick supply | 3.25 V |
| External rail current, menu | 50 mA |
| External rail current, NFC search | 90–100 mA |
| External rail current, test-tag read | 130–140 mA |
| External rail current, test-tag write | 100–110 mA |
| Separate approximate USB input reading | 0.10 A |

The external rail measurements exclude the ESP32 and predate the added LED. The USB reading was taken separately in another state and is not a peak-current rating. At the measured 4.97 V and approximate 0.10 A, illustrative input power is 0.497 W.

Three LTspice models document the LED indicator, joystick voltage divider, and equivalent external load. They are idealized circuit models, not a simulation of NFC communication or the ESP32 firmware.

[Measurement details and calculations](docs/ENGINEERING.md) · [LTspice files and results](simulations/README.md)

## 3D-printed case

The original adjustable enclosure has nominal dimensions of **98 × 78 × 84 mm**, with 2.4 mm walls, a display opening, joystick opening, USB access, LED hole and internal PCB supports. Fit depends on the actual purchased modules and soldering height.

- [Combined printable STL](enclosure/UPGRADE_All_Parts.stl)
- [Individual printable parts](enclosure/parts/)
- [OpenSCAD source](enclosure/case.scad)
- [Printing and assembly notes](enclosure/README.md)

The combined model contains all the parts laid out for printing, not an assembled enclosure. Use the individual models if the print bed is too small.

## Repository layout

```text
firmware/       Arduino firmware (final purple interface)
hardware/       KiCad schematic, SVG and wiring documentation
simulations/    LTspice netlists and LED results
enclosure/      Printable STL parts and parametric CAD
photos/         Selected project photos
docs/           Measurements, test checklist, publication review
LICENSES/       Verified upstream license text
```

## Build process

The project began on a breadboard and was transferred to soldered perfboard after space and contact problems. Debugging included SPI communication, USB serial setup, joystick noise, rail continuity and current measurement. A salvaged SMD LED and resistor were added when suitable surface-mount parts could not be sourced locally. The final enclosure was printed and fitted around the already-soldered assembly.

| Reader-side layout | Soldered underside |
| --- | --- |
| ![Reader module at the side](photos/reader-side.jpg) | ![Hand-wired perfboard underside](photos/solder-side.jpg) |

![Interior of the powered prototype](photos/inside-case-privacy-edit.png)

*AI-assisted privacy edit of the open case. See the original card-free build photos for exact component details.*

[More project photographs](photos/README.md)

## Acknowledgements and sources

- [Dr. Maker – YouTube project video](https://www.youtube.com/watch?v=bRvRiqjZzBU&t=487s) — original project inspiration.
- [Bruce firmware community](https://github.com/BruceDevices/firmware) — software research and reference during development; upstream firmware is AGPL-3.0.
- [Adafruit PN532](https://github.com/adafruit/Adafruit-PN532), [GFX](https://github.com/adafruit/Adafruit-GFX-Library), [ST7735/ST7789](https://github.com/adafruit/Adafruit-ST7735-Library), and [BusIO](https://github.com/adafruit/Adafruit_BusIO) — library dependencies.
- [Espressif ESP32 Arduino core](https://github.com/espressif/arduino-esp32), [NXP PN532](https://www.nxp.com/products/rfid-nfc/nfc-hf/near-field-communication-controllers/nfc-integrated-solutions/near-field-communication-nfc-controller:PN532), [KiCad](https://www.kicad.org/), [LTspice](https://www.analog.com/en/resources/design-tools-and-calculators/ltspice-simulator.html), and [OpenSCAD](https://openscad.org/) — technical resources and tools.
- The project name and futuristic visual concept are inspired by Upgrade from *Ben 10*. No franchise artwork or character assets are distributed.
- AI assistance was used for firmware adaptation, interface design, documentation and selected photo redaction.

Project by [Firas Belarbi](https://github.com/Firas-Belarbi).

## License and publication status

The source is provided for the repository owner's review before release. Bruce's upstream license is AGPL-3.0; a copy is in [LICENSES](LICENSES/AGPL-3.0.txt). This is not a blanket license grant for the project's own photographs, CAD or documentation. The recommended firmware release license is AGPL-3.0 if Bruce-derived code is retained; the owner must confirm provenance, required notices and release terms before making the repository public. The external libraries are not bundled and retain their own licenses.

See [publication and license review](docs/PUBLICATION_REVIEW.md).
