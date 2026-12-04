# Hardware / Matériel

Wemos D1 ESP8266 (Uno format), prototype shield, JSN-SR04T, 9 V DC jack supply, enclosure, original PLA mount.

| JSN-SR04T | Wemos D1 |
|---|---|
| VCC | 5 V (verify actual board and sensor version) |
| GND | GND |
| TRIG | D5 |
| ECHO | D6 via voltage divider |

```text
ECHO --- R1 ---+--- D6
               |
               R2
               |
GND -----------+--- GND
```
Suggested R1 = 1 kΩ, R2 = 2 kΩ: nominal 3.33 V for a 5 V input. Actual installed resistor values and sensor supply wiring have not been verified. Check voltage tolerances and board pin mapping before use. Verify trigger logic compatibility.

Original STL: 76 × 76 × 22 mm assuming millimetres, 428 triangles, watertight mesh (not proof of physical sealing). PLA, in service for three years without observed degradation. Print settings not recorded. See safety notes in main README.
