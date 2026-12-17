# Hardware and wiring

The schematic describes the **module interconnects**, not an internal ESP32, PN532 or TFT circuit. Open `UPGRADE.kicad_sch` in KiCad Schematic Editor. The SVG preview uses the same GPIO assignments with English captions.

| Net | ESP32 GPIO / rail | Destination | Wire color plan |
|---|---|---|---|
| V3V3 | 3V3 | TFT VCC, PN532 VCC, joystick VCC | Red |
| GND | GND | All modules | Black |
| SPI_SCK | 18 | TFT SCK, PN532 SCK | Yellow |
| SPI_MOSI | 23 | TFT SDA, PN532 MOSI | Green |
| SPI_MISO | 19 | PN532 MISO | Blue |
| TFT_CS | 26 | TFT CS | Purple |
| TFT_DC | 25 | TFT DC | Orange |
| TFT_RST | 33 | TFT RES | White |
| NFC_CS | 27 | PN532 SS | Purple |
| JOY_X | 34 | Joystick VRx | Brown |
| JOY_Y | 35 | Joystick VRy | Gray |
| JOY_SW | 32 | Joystick SW | Pink |

Colors indicate the original wiring plan; actual wires may differ. GPIO34/35 are input-only. GPIO32 uses an internal pull-up. The SPI chip-select pins idle high. Supply the joystick module at 3.3 V, including modules with a +5V silkscreen, to protect the analog inputs. Use the exact module's datasheet for pin identification. Do not connect 5 V to its GPIO signals.

5 V USB powers the development board and its onboard regulator. The external module rail is 3.3 V. A white SMD LED and measured 178.5 Ω series resistor form a passive power indicator across this rail; it indicates supply presence, not NFC readiness. Backlight pin wiring was unconfirmed. No SD module, separate regulator, or added protection fuse was installed in the final device. Disconnect power before soldering or changing wires.

The KiCad source was opened/exported successfully in a current schematic CLI during packaging. This verifies parsing, not ERC compliance, PCB layout or physical electrical safety.
