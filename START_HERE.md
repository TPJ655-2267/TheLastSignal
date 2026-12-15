# The Last Signal · Game and IoT Test

Power-up starts Game with volume 30/30. Security is the red button on GPIO13. Release it between actions.

- Game or standby → Test and Test → fresh Game: hold 10 seconds. The LCD changes while still held. Release after the change.
- Game ↔ standby: hold for 5 to under 10 seconds and release. Standby releases the servo and clears the round. Wi-Fi remains on.
- Final confirmation: keep IR aligned and tap for under one second.
- Test starts locked. Tap Security to stop outputs. From locked Test, hold 2 to under 5 seconds and release to arm for 60 seconds, or use Enable outputs on the phone. B/C select and A runs a test. The three panel lights stay off in Test. RGB remains available.
- Switching modes ends the round and releases motion. Support the door and clear hands before switching.

## Operator walkthrough

Start on any channel. B and C can both be solved before A. Their LEDs stay lit while their inputs stay correct, except during loading when the LEDs display the magnets. Pressing a channel alone does not solve it. If you leave A before tuning finishes, squeeze again when returning. Only A can close the loaded bay.

1. With the bay empty, press and release Channel A. The encoder is ignored until the handle succeeds.
2. Release the handle, then squeeze for 0.4 seconds. The FSR should drop to 1800 or below. Release after it registers.
3. Tune to 100.0 MHz ±0.2 and hold for 1.5 seconds. Keep clear. The servo opens automatically.
4. Remove magnets until at least one Hall input reads 1 for 0.2 s after opening. A stuck 0 is ignored. Insert the tape. The three LEDs now follow the magnets. One ready sensor must change from 1 to 0 and stay LOW for 0.5 seconds. Check the tape is fully seated. Clear hands, then press A again to close. The loading hold expires after 30 seconds and returns to standby without a powered close.
5. Complete any remaining channels. Skip those already lit. Select B and leave the toggles ON, OFF, ON for 0.5 seconds (raw 010). Select C and leave a valid cable and the tape in place for 0.65 seconds. The LEDs now show saved signals. Changing switches, tape or cable can revoke a signal. Restore the setting on the affected channel.
6. Keep the tape, switches and cable in place. Face the IR emitter and receiver together continuously for one second. Once the RGB turns cyan, keep them aligned and tap Security (press and release in under one second). No preliminary interruption is required. A break cancels readiness. Realign for a second and tap again.
7. The chosen ending plays. Playback stops before the servo reopens after 0.5 seconds. Check that the bay is supported before removing the tape. The final open command lasts 0.8 seconds.

| Cable | Ending | Track |
|---|---|---|
| B1–B3 | Stable / happy | 0017 |
| B1–B4 | Distorted | 0018 |
| B2–B3 | Horror | 0019 |
| B2–B4 | Loop | 0020 |

All routes require the last alignment. The IR confirmation does not change the cable-selected ending. The only physical power control is the supply. Optional serial keys are 0 for standby, W for the IP, I to retry the MCP, K for display initialization, and + or - for audio.

## Wi-Fi monitor

Join LastSignal-TX04 with password CHANGE_ME_123. Stay connected without internet. Open http://192.168.4.1 and refresh if needed after changing modes. Game and standby are read-only. Test enables local controls for audio, RGB, servo, vibration, LCD reset and MCP retry. Anyone connected can operate Test. Keep the password private. Use STOP & LOCK or tap Security to stop. Wi-Fi loss does not stop outputs immediately.

## Power and first use

Extract the ZIP and open the folder containing platformio.ini in PlatformIO. Upload once over USB. Afterward both modes run without a computer.

Disconnect power for wiring. Keep 12 V at the REC30K-2405SZ input. Verify the 5 V output and polarity. If the ESP32 was powered only by your computer it still needs its own approved supply connection. Use the specific development board’s documented power input. Never connect 12 V to the ESP32, servo, speaker module or TFT. Use one ESP32 power source at a time. Unplug external ESP32 power before connecting computer USB. Connect the converter output return to the ESP32 and peripheral grounds. Keep logic signals at 3.3 V. Verify combined load capacity with servo and speaker in use. A 12 V 3 A adapter limits available power.

Test both angles without the linkage before attaching it. The default servo commands are 30° closed and 60° open. Confirm travel, clearance, door support and absence of binding. PWM release can allow a door to drop. There is no door position or obstruction sensor. Keep hands clear during movement. The red button provides software standby only. Disconnect the power supply to isolate power. Sound starts at 30/30. Keep the speaker away from ears.

## Stripboard mapping · V9.1

This project uses the confirmed 28-pin DIP mapping. Code indices are MCP23017 indices. The labels B1 through B4 are front-panel names, not MCP port numbers.

| Socket or lamp | Port | Physical pin | Code index | Connection |
|---|---|---|---|---|
| A (B1) | GPB4 | 5 | 12 | Output through 1 kΩ |
| B (B2) | GPA7 | 28 | 7 | Output through 1 kΩ |
| 1 (B3) | GPB6 | 7 | 14 | Input with pull-up |
| 2 (B4) | GPB5 | 6 | 13 | Input with pull-up |
| LED 1 | GPB1 | 2 | 9 | 330 Ω |
| LED 2 | GPB2 | 3 | 10 | 330 Ω |
| LED 3 | GPB3 | 4 | 11 | 330 Ω |

Each LED defaults to MCP output → 330 Ω → LED anode, with cathode to GND. If wired from 3.3 V through its own resistor and LED into the MCP pin, set PANEL_ACTIVE_HIGH to false in include/Pins.h. These three LEDs are independent of the RGB LED.


Only connect a passive patch lead from B1 or B2 to B3 or B4. The two 1 kΩ resistors are required. Never connect a power source or instrument to these sockets.

## Inputs on LCD and serial

| Input | Pin | Check |
|---|---|---|
| Encoder | 36 / 39 | External pull-ups. Rotate both ways and check ENC changes |
| FSR | 34 | Squeeze and release. Look for a repeatable ADC change |
| IR | 25 | Block and clear. Record both raw states |
| Red button | 13 | Released 1, pressed 0 |
| MCP23017 | SDA 16, SCL 17 | 3.3 V pull-ups. MCP OK means a register read succeeded |
| Cassette | GPA0, GPA1, GPIO4 | One stable 1 to 0 transition |

| Toggles 1 to 3 | GPA2, GPA3, GPA4 | Flip each. SW 123 normally reads 0 when closed |
| Channels A B C | GPA5, GPA6, GPB0 | Hold one at a time. Matching bit goes to 0 |

A question mark means missing MCP data. A steady bit alone cannot confirm wiring.
Hold controls for one second to see them on the monitor. Hall and encoder inputs
require the pull-ups in the stripboard design. GPIO35/36/39 have no internal pull-ups.

## Output connections

| Part | Pins |
|---|---|
| Adafruit ILI9341 | CS 5, DC 19, MOSI 21, CLK 18. Software SPI, auto reset. IM1–3 closed, IM0 open |
| DFPlayer | TX to GPIO22, RX from GPIO23 via 1k. Speaker across SPK1 and SPK2 |
| Common-anode RGB | Common to 3.3 V. Red 32, green 26, blue 27. Separate 330 ohm per channel |
| Servo | Signal 33. Unloaded 30 and 60 degree commands. PWM released after about 800 ms |
| Vibration | GPIO14 to external driver. About 300 ms per pulse |


## Check IR polarity before playing

This project uses one emitter facing one receiver (GPIO25), independent of the door. The dashboard shows the raw level beside the alignment state. Block the beam and check for “Blocked”. Align it and check for “Aligned”. The default IR_BROKEN_LEVEL in include/Pins.h is LOW. If the labels are reversed change that value to HIGH in both projects. If the raw reading never changes, check the receiver, pull-up, wiring and alignment. Verify both readings before playing. A stuck aligned input could allow confirmation.

## Audio

Use the original /MP3/0001.mp3 through /MP3/0020.mp3 files. The ending uses the DFPlayer track-finished event with a timeout based on the supplied recordings. Update endingMs in include/Mission.h if replacing those four tracks. The code stops playback. There is no cassette reel motor control.
