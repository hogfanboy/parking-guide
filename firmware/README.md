# Bring-up tests

Status: tests 1 to 7 passed on the real board. Still open: opener input with the LiftMaster connected,
and the PlatformIO envs (built with arduino-cli only).

One small sketch per test. Pins live in `include/pins.h`.

Without PlatformIO, use arduino-cli (esp32 core, Adafruit NeoPixel) from `firmware/`:

    .\flash.ps1 t2_buttons -Port COM8

The PlatformIO envs have not been build-tested; the tests below were built with arduino-cli.

Flash: plug USB into the ESP32-C3 Zero, then from `firmware/`:

    pio run -e t1_hello -t upload
    pio device monitor

If upload fails, hold BOOT, tap RESET, release BOOT, and retry.

## t1_hello
Expect: serial prints a hello line, chip info, then a line every second.
The onboard RGB LED (GPIO10) blinks red, green, blue (0.5 s on, 0.5 s off)
and the buzzer gives a short 2 kHz beep each time it lights.
No external LED strip is needed; the strip test (t4) will target the onboard RGB until a strip is available.
No beep? Check the buzzer is on GPIO7 (via its transistor) and is a passive type.
Result: passed.

## t2_buttons
Press A (GPIO4) and B (GPIO5): serial prints PRESS and RELEASE with the duration,
and LONG PRESS after 0.8 s. A beeps and lights green, B beeps higher and lights blue,
a long press turns red. Idle levels print every 5 s (1 = released).
Result: passed. A and B were swapped in `pins.h`; fixed and A re-checked.

## t3_buzzer
Sweeps 500 to 4500 Hz, then plays far, near, close and STOP beep patterns. Button A replays.
Result: passed (sweep and patterns heard).

## t4_rgb
Onboard RGB fades red, yellow, green, cyan, blue, magenta, white.
Result: passed (red, green, blue seen).

## t5_opener
Prints OPENER_IN (GPIO20). HIGH with nothing connected, LOW when the optocoupler is on.
Result: passed for idle (HIGH, no changes). Not tested with the opener.

## t6_i2cscan
Scans I2C (SDA GPIO3, SCL GPIO2), reads the sensor ID and checks LPN (GPIO1).
Result: passed. One device at 0x29, VL53L8CX (ID 0xF0, revision 0x0C), LPN works.

## t7_tof
Needs the "STM32duino VL53L8CX" library (2.1.0). Ranges 8x8 zones at 15 Hz, prints frame rate,
INT (GPIO0) rate, nearest distance and, every 5 s, the distance map.
Beeps faster as something gets closer than 600 mm.
Result: passed. 15 frames/s, 15 INT/s, 64/64 zones valid facing up, and the hand test beeps as expected. (With the sensor face down on the table it reads 5 to 10 mm.)

## t8_espnow
Broadcasts 10 packets a second on channel 1 and counts what it receives. Flash two boards to test range.
Result: one board sends with no failures. Receiving and range are NOT tested (needs a second ESP32).

## t9_logic
Runs scripted sensor frames through `include/guide.h` and the opener line decoder.
Result: 26 of 26 passed on the board (tilt-aware version).

# Main firmware (`app/`)

    .\flash.ps1 app -Port COM8

| Control | Does |
|---|---|
| Hold A 1 s (serial `e`) | Learn the empty bay after 10 s; saved in flash |
| Hold B 1 s (serial `t`) | Teach the stop spot after 10 s; saved in flash |
| Tap A (serial `s`) | Print state and the 8x8 distance map |
| Tap B (serial `m`) | Mute on/off |
| Serial `o` | Turn the grid 90 degrees until row 0 is the door end (the phone page shows this end at the bottom; its "Picture is upside down" button sends `o` twice) |
| Serial `+` / `-` | Tilt toward the door in 5 degree steps (set it to the real tilt, then teach the stop spot again) |

States: idle, approach, close, STOP, TOO FAR, parked. Sounds follow FSD section 7.
LED: green idle, blue guiding, yellow muted, white blink teaching, red blink = empty bay not learned.
The unit sends `include/packet.h` over ESP-NOW while guiding.

Checked on the board: starts after repeated resets, empty-bay calibration survives a reboot.
Not yet checked: a real car, the opener line.

Limits of this first version:
- The car's front edge is found from which zone sees it and that zone's angle (tilt-aware), so it moves in steps of one zone (about 4 to 10 in near a 30 degree tilt stop); first real-car tries repeated well (see the garage test below), but the +/- 2 in goal has not been tape measured.
- Not built yet: phone settings and bay name, Wi-Fi/OTA, left/right warning chirp, static-zone masks beyond the background.
- The sensor runs at 15 Hz all the time, over I2C at 400 kHz.
- Built with the "Minimal SPIFFS" partition scheme (1.9 MB app); the program fills about 70%.

## Garage test, 2026-12-09

Ceiling mount, 30 degree tilt toward the door, real car. 13 of 14 page tests passed.

- Three drive-ins ended "parked" within 3 mm of the taught spot, as read by the sensor (not tape measured).
- Guidance starts about 2.1 m (7 ft) before the stop spot, as the windshield enters the garage.
- Empty bay stays quiet, backing out is quiet, works with the door open in daylight. A person walking by blips.
- FAIL: the buzzer cannot be heard. A light is needed.

## Plan: light alert (not built yet)

1. WS2812B 5 V strip wired to the main unit (5 V, GND, data on GPIO6), placed where the driver sees it. Green approach, yellow close, red stop, flashing red too far.
2. Later, if the wire is a nuisance: a second ESP32 drives the strip and listens to the ESP-NOW packet the unit already sends (include/packet.h).
3. Stopgap with no new parts: a full-screen color view on the phone page.

## Phone test page (`../docs/index.html`)
https://hogfanboy.github.io/parking-guide/ in Chrome (Android or PC; not iPhone). Tap Connect, pick "Parking Guide 1".
Live 8x8 view, teach buttons, sound/LED tests, pass/fail test steps and a report to share.
Close the page on one device before connecting from another. The link has no password yet.
Checked: firmware starts with Bluetooth on, page layout with made-up data. Bluetooth confirmed in the garage test.
