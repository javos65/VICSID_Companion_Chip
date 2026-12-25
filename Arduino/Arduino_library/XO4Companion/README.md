# XO4Companion Arduino library

Drivers for the MachXO4 Companion chip, design **V2C (0x2C)**:

| Header | Class | What |
|---|---|---|
| `XO4Vic.h` | `XO4Vic` | VIC video controller: text layer and terminal, bitmap, hires, sprites, colour tables, scrolling |
| `XO4Sid.h` | `XO4Sid` | SID 6581 sound, SIDLoops effect player, HDMI audio Haas effect |
| `XO4Companion.h` | | both of the above |

`vic::DRIVER_VERSION` and `sid::DRIVER_VERSION` are 0x2C; compare them with `version()`.

## Boards

Any Arduino with a hardware SPI port (`architectures=*`). Made on the Nano 33 BLE, also tested on the
MKR1000. Faster paths: SERCOM1 direct on the MKR1000, block transfers on Mbed cores; all other cores
use `SPI.transfer()`. 3.3 V logic only.

## Wiring

Default SPI (SCK, COPI, CIPO) to the XO4 MKR socket (J22-4, J22-3, J22-5), chip select (default D4,
J23-13), READY (default D5, J23-14), GND. Pins and clock are constructor arguments:

```cpp
XO4Vic vicChip(4, 5);            // CS, READY, clock XO4_SPI_HZ
XO4Sid sndChip(4, 8000000UL);    // CS, clock
```

`XO4_SPI_HZ` is 12 MHz on SAMD boards and 8 MHz elsewhere; `#define` it before the include to change it.

## Install and update

The sources live here, in `Arduino_library\XO4Companion`. After a change: raise `version` in
`library.properties` and run `Arduino_library\install_libraries.ps1`. It packs `dist\XO4Companion-<version>.zip`
and installs it in the arduino-cli sketchbook `libraries` folder (the old copy goes to the Recycle Bin).

Example: File > Examples > XO4Companion > HelloXO4.
