# ZMT6Gamepad_nRF52840 Arduino library

BLE central driver for the ZM-T6 gamepad in its "Android standard / HID gamepad" mode (X + HOME).
Made for the Arduino Nano 33 BLE (Nordic nRF52840) and needs ArduinoBLE. Details are in
`src/ZMT6Gamepad.h`. Example: File > Examples > ZMT6Gamepad_nRF52840 > BLE_Gamepad (learn mode for the key map).

The header and class keep the name `ZMT6Gamepad`, so sketches use `#include <ZMT6Gamepad.h>` and
`ZMT6Gamepad pad;` as before.

It is a library of its own, not part of XO4Companion, so sketches without the gamepad never pull in
ArduinoBLE. Install and update it with `Arduino_library\install_libraries.ps1`, like XO4Companion.
