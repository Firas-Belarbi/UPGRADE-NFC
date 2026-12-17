# Engineering record

## Voltages and current

These values are recorded observations from the construction process, not calibrated instrument specifications or newly repeated tests.

| Point | Voltage |
|---|---:|
| USB/VIN | 4.97 V |
| ESP32 rail (initial) | 3.27 V |
| ESP32 rail (after repair, PC USB) | 3.30 V |
| TFT supply | 3.24 V |
| PN532 supply (after reseating contact) | 3.24 V |
| Joystick supply | 3.25 V |

The PN532 had lower, variable readings earlier, including 1.89–2.40 V. The later reading recovered to 3.24 V. This is consistent with a supply or probe-contact problem but does not establish its exact cause.

The following external 3.3 V measurements were made before the additional LED and exclude the ESP32. Power is calculated using a nominal 3.3 V rail.

| State | Current (mA) | Power (mW) |
|---|---:|---:|
| Startup | 40–50 | 132–165 |
| Main menu | 50 | 165 |
| Joystick movement | 30–50 | 99–165 |
| Polling | 90–100 | 297–330 |
| Reading test card | 130–140 | 429–462 |
| Writing test card | 100–110 | 330–363 |

P = V × I

Separate USB input observation: approximately 0.10 A on 10 A / 20 A meter ranges. Using 4.97 V from a separate voltage measurement:

P ≈ 4.97 × 0.10 = 0.497 W

E for one hour at constant assumed power ≈ 0.497 Wh.

The coarse display resolution, non-simultaneous measurements, differing operating modes and uncertain transients mean these numbers cannot be combined to infer regulator efficiency or maximum current. No battery life or protection-fuse rating was established experimentally.

## LED calculations

Nominal resistor: 180 Ω; measured: 178.5 Ω.

Deviation = (178.5 − 180) / 180 × 100% = −0.833%.

Assume white LED forward voltage Vf = 3.00 V at the relevant current (not independently measured).

I = (3.30 − 3.00) / 178.5 = 1.681 mA.

P_LED = Vf × I = 5.042 mW.

P_R = I² × R = 0.504 mW.

P_total ≈ 5.546 mW.

Recorded LTspice model: I = 1.7183 mA, Vf = 2.9933 V, P_LED = 5.1433 mW, P_R = 0.5270 mW. Current differs from the assumed hand calculation by approximately 2.24%; this is comparison between two models, not experimental validation of LED characteristics.

## Design and troubleshooting

| Issue | Resolution or observation |
|---|---|
| ESP32 occupied available breadboard rows | Extended connections with jumpers routed below the board, then transferred to perfboard. |
| USB connector/driver and upload | Used micro-USB data cable, CP2102 driver and Arduino IDE. |
| PN532 detection intermittently failed | Rechecked SPI mode, supply and contacts; detection eventually succeeded. |
| Joystick drift and screen updates | Applied input thresholds and UI state handling. |
| Rail continuity after soldering | Disconnected and tested branches; observed a transient beep rather than a sustained short. Measured 875 Ω and 568 Ω in opposite directions; shorted probes read about 2 Ω. A transient beep is consistent with capacitor charging but not proof of a specific fault. |
| Unstable USB power bank | PC USB provided stable 3.3 V; final device was later shown powered by an external bank. Root cause not fully established. |
| USB input current measurement | Measured in series with the VBUS wire of a spare cable. Coarse meter range limits accuracy. |
| SMD component availability | Recovered a white LED and resistor from an LED strip. The initial unprotected LED overheated; final indicator uses a series resistor. |
| Enclosure fit | CAD adapted around the soldered board with front joystick/display and side NFC antenna; printed panels dry-fitted. |
| Simulation software | Used KiCad for an editable wiring schematic and LTspice for separate equivalent circuit models. |

The final build does not include a separate fuse, SD reader, or external voltage regulator. These were considered, not installed.
