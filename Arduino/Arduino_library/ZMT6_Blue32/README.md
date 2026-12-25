# ZMT6_Blue32 Arduino library

Driver for the ZM-T6 gamepad on boards with a NINA-W10 module (MKR WiFi 1010, Nano 33 IoT).
The NINA module runs the **Bluepad32 for NINA** firmware (tested: 4.0.3) instead of the Arduino NINA
firmware; Bluepad32 does the Bluetooth connection and HID decoding, this library reads the result
over SPI through the "Bluepad32 for NINA-W10 boards" library. Details are in `src/ZMT6Gamepad.h`.

Same API and button names as `ZMT6Gamepad_nRF52840` (Nano 33 BLE): sketches keep
`#include <ZMT6Gamepad.h>` and `ZMT6Gamepad pad;`. The Arduino IDE / CLI picks the right library by
board architecture (samd here, mbed_nano for the nRF52840 one).

Flash the NINA firmware (board in the USB port, no terminal open):

    arduino-fwuploader firmware flash -b arduino:samd:mkrwifi1010 -a COMx -i bluepad32-nina-full-v4.0.3.bin

Back to the Arduino firmware (WiFi / ArduinoBLE): `arduino-fwuploader firmware flash -b arduino:samd:mkrwifi1010 -a COMx -m NINA@3.0.2`.

Example: File > Examples > ZMT6_Blue32 > ZMT6_Gamepad. Install and update with
`Arduino_library\install_libraries.ps1`.
