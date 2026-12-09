# Bring-up tests

One small sketch per test, as PlatformIO envs. Pins live in `include/pins.h`.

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
