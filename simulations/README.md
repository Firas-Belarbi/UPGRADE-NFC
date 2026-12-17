# LTspice simulations

Open each `.cir` netlist using LTspice and run it. For LED.cir, view the SPICE error log for the named .meas outputs. Results are preserved from the recorded student run, not re-simulated during publication packaging.

| File | Model | Assumptions / limitations |
|---|---|---|
| LED.cir | DC sweep of series resistor and white diode | Measured resistor 178.5 Ω. Diode model illustrative; real LED I–V curve unknown. |
| Joystick.cir | X/Y voltage dividers | Two ideal 10 kΩ potentiometers assumed. X moves from 0 to 100% over 11 steps; Y centered. Actual resistance unmeasured. |
| Power.cir | 3.3 V equivalent current load | Seven current values informed by external-rail measurements. No prediction of actual device consumption; ESP32 and added LED excluded. |

### Recorded LED simulation

| Quantity | Value at 3.3 V |
|---|---:|
| Current | 1.7183 mA |
| Diode voltage | 2.9933 V |
| Diode power | 5.1433 mW |
| Resistor power | 0.5270 mW |

Recorded output: [LED_results.txt](LED_results.txt). See [engineering calculations](../docs/ENGINEERING.md) for comparison with the approximate hand calculation.
