# Bring-up tests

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
Result: presses and long press work. A and B were swapped in `pins.h`; fixed (not yet re-checked).

## t3_buzzer
Sweeps 500 to 4500 Hz, then plays far, near, close and STOP beep patterns. Button A replays.
Result: runs; sound not yet judged by ear.

## t4_rgb
Onboard RGB fades red, yellow, green, cyan, blue, magenta, white.
Result: runs; colors not yet checked by eye.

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
Result: 15 frames/s and 15 INT/s. Distances read only 5 to 10 mm, so check for the protective
film or anything covering the sensor; hand test still to do.
