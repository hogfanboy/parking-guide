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
