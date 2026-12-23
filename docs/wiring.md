# Wiring

Pin numbers are ESP32 GPIO numbers, taken from the [firmware](../firmware/MedGuard/MedGuard.ino).

## Drawers

| Drawer | Button | Red light | Green light |
| :---: | :---: | :---: | :---: |
| 1 | 34 | 16 | 17 |
| 2 | 35 | 18 | 19 |
| 3 | 36 | 23 | 26 |
| 4 | 39 | 32 | 33 |

- **Buttons:** pressed by a closed drawer, connecting the pin to ground. Each needs its own 10 kΩ resistor to 3.3 V, because these four pins have none built in.
- **Lights:** common anode, so a pin turns its light on by going low. Use a resistor on each colour.

## Screen, keypad and buzzer

| Part | Connection |
| :--- | :--- |
| Screen | SDA 21, SCL 22, address `0x3C` |
| Keypad rows | 13, 14, 27, 4 |
| Keypad columns | 5, 2, 15 |
| Buzzer | 25 |

The last two keypad columns are swapped to match the keypad in this build. If `2` and `3` come out the wrong way round on yours, use `5, 15, 2` in the firmware.
