# Main board Rev B: pre-fabrication checks (2026-10-18)

What was checked before ordering, what it found, what was fixed, and what only a built board can show. Nothing here replaces building and testing the first boards (see "Bring-up" at the end).

## Result

- **Ready to order as a 5-board prototype run.** The fabrication files are in [../fab](../fab): Gerbers zip, JLC BOM and placement file.
- **Four problems were found and fixed** in this round and the one before:
  1. The display's flex was too short to reach J5. J5 moved 3 mm toward the top edge.
  2. The load switch's slew-rate capacitor C8 went to ground; the TPS22917 datasheet wants it on VIN.
  3. The battery link needed redesigning for the battery board's new I²C interface, with isolation so a switched-off battery board can't take down the sensor bus.
  4. The JLC placement file used KiCad's raw rotations. JLC reads bottom-side rotations mirrored and uses its own footprints, so 21 parts would have been placed turned 180° (or 90° for D1) and six off-centre by up to 2.7 mm. A reversed D1 or regulator would have shorted the 5 V supply. The placement file is now computed by fitting JLC's footprint onto the board pads (below).
- Board checks: ERC 0, DRC 0 errors / 0 warnings / 0 unconnected / 0 schematic mismatches.

## Checks and results

### Rules and connectivity

| Check | Result |
|---|---|
| ERC, all severities | 0 |
| DRC with schematic parity, refilled zones | 0 errors, 0 warnings, 0 unconnected, 0 parity issues |
| JLCPCB 2-layer limits | smallest track 0.15 mm and gap 0.15 mm (JLC 0.127); vias 0.6/0.3 mm; copper-to-edge 0.3 mm; CO₂ slots 1.0 mm wide (JLC minimum for non-plated slots); USB-C plated slots 0.6 × 1.4/1.8 mm |
| Solder mask | every via covered on both sides; matters under the display's metal back |

### Datasheet checks per part

| Part | Checked | Result |
|---|---|---|
| ESP32-C3-MINI-1 (U1) | pin map vs Espressif's table; footprint vs the module 3D model and the datasheet's recommended land pattern | 61 pads match to 0.00 mm (48 × 0.4 × 0.8, 4 × 0.7, 9 × 1.45 ground pads; one ground pad reduced to 0.8 mm for a via). EN: 10 kΩ + 1 µF. GPIO2/8/9 strap pull-ups. Antenna keepout copper-free on both layers |
| TFT, JMD2.4TFT-10P (J5) | pin functions; flex contact side and pin-1 side through the fold; flex length | Pins 1–10 match. Contacts face away from the board after the fold, so top-contact is right; pin 1 lands on J5 pin 1. Flex 19.8 mm, now reaches with 1–2 mm slack. VCC 3.19 V (max 3.3); backlight about 60 mA (80 mA typical) |
| SY8089A1 bucks (U5, U6) | pinout, divider, L/C table | EN-GND-LX-IN-FB matches. 3.19 V and 3.33 V. 2.2 µH + 22 µF is a listed combination. Optional feed-forward capacitor omitted |
| TPS22917 load switch (U4) | pinout, CT, ON, QOD | Pinout matches. **C8 moved from CT-GND to CT-VIN as the datasheet requires** (about 4 ms turn-on at 5 V). ON 1–5.5 V via SW4. QOD through R16 |
| TPS7A2033 LDO (U7) | pinout, capacitors | IN-GND-EN-NC-OUT; EN tied to IN; 1 µF in, 100 nF + 10 µF out |
| SCD4x (U8, CO₂ option) | supply, VDD/VDDH, decoupling, I²C levels | Own LDO as Sensirion recommends; VDD and VDDH joined on the island; 205 mA peak within U7's 300 mA; no decoupling capacitor required; VIH 0.65 × VDD is met by the 3.19 V pull-ups |
| SEN5x (J3) | pinout | 1 VDD 5 V, 2 GND, 3 SDA, 4 SCL, 5 SEL to GND (I²C), 6 NC |
| SEN6x (J4) | pinout, connector | Pins 1–4 VDD 3.3 V, GND, SDA, SCL. The sensor's connector is a 6-pin ACES; pins 5 and 6 are duplicates of GND and VDD. Needs a cable with the ACES plug at the sensor and a 4-pin GH at J4 |
| USB-C (J1), USBLC6 (D1) | pinout, footprint vs maker drawing | CC 5.1 kΩ each, D+/D- joined, 22 Ω series, ESD on VBUS. The shell stands about 1 mm past the board edge, as the drawing intends |
| BSS138 link switch (Q2, Q3) | orientation, simulation | Source on the J2 side so the body diode blocks; see below |
| BOM vs LCSC | each line's package vs its footprint, stock | All packages match. ESP32-C3-MINI-1-H4X stock was inconsistent (0 or 1302 depending on the LCSC page); fallback ESP32-C3-MINI-1-N4 (C2838502), same footprint |

### Simulation (ngspice)

| Circuit | Result | Requirement |
|---|---|---|
| ESP32 EN delay (R1/C1) | 14.4 ms to 0.75 × VDD | well above 50 µs |
| I²C rise, 4.7 kΩ, about 150 pF | 0.5 µs | under 1 µs at 100 kHz (the firmware's speed); too slow for 400 kHz |
| Battery link closed, battery board on | lows 0.11 V passed both ways, highs 3.19/3.30 V | below 0.3 × VDD |
| Battery link open, battery board on | sensor bus unaffected | — |
| Battery link open, battery board off | sensor bus stays at 3.19 V | isolated |
| Battery link closed, battery board off | sensor bus pulled to 1.62 V | the case the firmware avoids by opening the link |

The buck regulators can't be simulated (Silergy publishes no model), and there's no board-level simulator for the ESP32, the sensors and the display together; those are covered by the datasheet checks.

### 3D and mechanical

- The whole board was exported to STEP and every pair of 3D models was tested for intersecting volume. Nothing intersects (one 0.003 mm³ contact between the display and U1 is numerical noise).
- Parts past the board edge, all intended: the SW4 actuator by 1.0 mm (right edge), the USB-C shell by 1.1 mm (bottom edge), and the display flex loop by about 1.5 mm in the model (top edge; allow 3 mm).

### Fabrication files

Gerbers and drill files from `../../scripts/main_revb_fab.py`. Every layer was rendered and inspected:
- copper pours intact, with the antenna keepout and the island's copper-free strip clear;
- solder mask opens pads only;
- silkscreen correct.

Drill: 312 vias at 0.3 mm, 4 header holes at 1.0 mm, 4 USB-C plated slots (written as routed slots), and 2 non-plated holes at 0.85 mm for SW4.

### Assembly placement (JLC)

JLC places its own EasyEDA footprint for each LCSC part, at the placement file's centre and rotation, and reads bottom-side rotations as seen from below (mirror of KiCad's; the convention used by kicad-jlcpcb-tools and KiBot). The EasyEDA footprints were downloaded for all 32 LCSC parts and compared with the KiCad footprints:

- Resistors, capacitors, inductors, J1, J3–J5, SW4: same pads; only the bottom-side mirroring applied.
- Q1–Q3, U4–U7: EasyEDA's SOT-23 footprints are turned 180°. D1: turned 90°.
- Origins differ: U1 2.70 mm, J2 1.27 mm, J5 0.40 mm, J3/J4/SW4 0.25 mm.
- SW1–SW3: same pads, numbered 1–4 instead of 1,1,2,2.

`main_revb_fab.py` now fits each part's EasyEDA pads onto its real board pads and writes the rotation and centre that land every numbered pad on its own pad: all 55 parts within 0.4 mm (the 0.4 mm is Q2/Q3's longer KiCad pads), most under 0.1 mm. The result, part by part, is in [../fab/placement-check.txt](../fab/placement-check.txt). The script stops if a part fits worse than 0.5 mm.

### Power budget (5 V input, one PM sensor)

| Load | Average | Peak |
|---|---|---|
| ESP32 + display logic (3.2 V buck) | about 70 mA | about 270 mA (radio transmit) |
| Backlight | 60 mA | 60 mA |
| SEN5x (5 V) or SEN6x (3.3 V buck) | about 70–80 mA | about 110 mA |
| SCD4x (LDO) | 15 mA | 205 mA |
| **Total** | **about 220 mA** | **about 650 mA if every peak coincided** |

This is within a USB 2.0 port's 500 mA on average and well within the battery board's output. The parts rated for it: load switch 2 A, bucks 2 A, LDO 300 mA, USB-C 3 A, 0.6 mm power tracks.

## Still open: only a built board can show these

1. **Display flex:** how much slack the real flex has, the loop past the top edge, and the image orientation (`DISPLAY_ROTATION` in the firmware).
2. **Wi-Fi/BLE range** with the battery board and 18650 cell behind the antenna.
3. **USB-C:** the maker's drawing is for 0.6 mm boards; check the shell legs' soldering and retention on 1.6 mm. Also check USB enumeration directly and through the battery board.
4. **Battery link:** that it reads the battery board, and that a switched-off battery board no longer upsets the sensors.
5. **Backlight brightness** with R28 = 33 Ω.
6. **CO₂ temperature offset** with Wi-Fi, the display and the PM sensor running.
7. **JLC placement preview:** the placement file is computed (see "Assembly placement"), but JLC's own preview is the final word. Before paying, check in it that each polarised part's pin-1 mark sits on the pin-1 pad: U1, U4–U7, Q1–Q3, D1 (pin 1 is the pad nearest R7), D2 (cathode bar at the end nearer R33/R34), J1, J5. If the preview disagrees with the file, the preview is what gets built: fix it there, and tell me so the script can be corrected.

## Bring-up of the first boards

Do these in order, and stop at the first surprise.

1. **No power yet.**
   - Measure +5V_SYS, +5V_SW, +3V2, +3V3_PM and +3V3_CO2 to GND: none should be a short (expect kΩ or more after the capacitors charge).
   - Check the display flex reaches J5 and latches.
2. **Power, switch off.**
   - Use a USB power meter, or a bench supply at 5 V limited to 200 mA, into J1.
   - Current should be near zero, and +5V_SW should be 0 V.
3. **Switch on, no sensors, no display.**
   - Expect +3.19 V (TP6) and +3.33 V on J4 pin 1. If the CO₂ supply is fitted, also +3.3 V at C16.
   - Expect under 100 mA input current, and no parts warm to the touch.
4. **USB.** The computer should see a USB serial port. Flash the firmware with `pio run -t upload`. The log should show the sensor scan.
5. **Display.** Switch off, connect the panel, switch on. Check the image orientation and colours, and the brightness steps on the gear.
6. **Sensors.** Fit one PM sensor (check the cable pin 1 with a meter first). If you fit an SCD4x, hand-solder it. The log should name each sensor and show readings.
7. **Battery board.**
   - Connect the USB-C link and the J2–J9 jumper.
   - The log should show "Battery board connected" and the % should appear.
   - Then unplug the battery board's USB-C, power the main board from a computer with the jumper still attached, and check the sensor readings continue.
