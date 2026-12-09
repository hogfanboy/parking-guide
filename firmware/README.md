# Bring-up tests

One small sketch per test, as PlatformIO envs. Pins live in `include/pins.h`.

Flash: plug USB into the ESP32-C3 Zero, then from `firmware/`:

    pio run -e t1_hello -t upload
    pio device monitor

If upload fails, hold BOOT, tap RESET, release BOOT, and retry.

## t1_hello
Expect: serial prints a hello line, chip info, then a line every second.
The first LED pixel blinks red, green, blue (0.5 s on, 0.5 s off).
No blink? Check 5 V/GND on the strip and that data is on GPIO6.
