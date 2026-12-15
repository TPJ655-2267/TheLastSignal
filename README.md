# The Last Signal

**TPJ655 · Dennis Truong & Dipiya**

A player tunes a physical radio, loads a magnetic cassette and connects a patch cable to recover one of four recorded endings. An ESP32 runs the game and hosts a local operator dashboard.

## Play without hardware

[Download the standalone simulator](https://github.com/TPJ655-2267/TheLastSignal/raw/refs/heads/main/docs/index.html) and open the saved HTML file in a browser. All 20 recordings are embedded. Lower your device volume before starting.

- **Play game** lets you try the controls yourself. Start with any channel.
- **Auto demo** walks through a selected ending.
- **Service test** simulates inputs and outputs. It does not operate the physical radio.

The V9.4 simulator models the puzzle. The combined firmware also includes physical mode switching and updated Hall sensor detection.

## Run the physical radio

1. Open the repository root in VS Code with PlatformIO. Check the [wiring and operator guide](START_HERE.md) before connecting power. The guide includes puzzle solutions.
2. Set a private Wi-Fi password locally in the WiFi.softAP call in src/main.cpp. Replace the public placeholder before use. Keep the private value out of commits.
3. Copy the 20 numbered files from [MP3](MP3/) to the DFPlayer microSD card under /MP3/. Keep their filenames unchanged. [Track list](MP3/Track_List.csv)
4. Build and upload the esp32dev target. The radio starts in Game. Audio starts at maximum volume.
5. Connect to LastSignal-TX04 and open [the local dashboard](http://192.168.4.1). It monitors gameplay and provides hardware controls in Test.

| Security button | Action |
| --- | --- |
| Hold 10 seconds | Switch Game and Test, resetting the round |
| Hold 5 to under 10 seconds and release in Game or standby | Toggle standby |
| Tap after one second of IR alignment | Confirm ending |
| Tap in Test | Stop and lock outputs |

## Source

- [Main firmware](src/main.cpp)
- [Hardware, puzzle logic and embedded dashboard pages](include/)
- [PlatformIO configuration](platformio.ini)
- [Offline HTML](docs/index.html)

Check servo travel with the linkage disconnected before moving the door. Sensor polarity and mechanical calibration depend on the assembled unit.
