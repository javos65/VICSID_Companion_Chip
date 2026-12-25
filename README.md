# VICSID Companion Chip

Video and audio companion chip for Arduino (or any small MCUI), built on the Lattice MachXO4 Companion board (LFMXO4-110HC).
Creates a Video and audio extension streamed to an HDMI TV or Monitor, driven by a small (Arduino0 MCU.

## Purpose

The FPGA acts as a companion chip in the style of the Commodore VIC-II and SID. A small Arduino sends commands and data over SPI (12 MHz, DMA). The FPGA produces an HDMI picture with sound, extended for a modern monitor. A small game (RAMio) shows that the combination works for real applications.

![XO4 Companion board with Arduino MKR1000 and DVI adapter](images/XO4_MKR_DVI_picture.jpg)

*Companion board with the Arduino MKR on top and the DVI adapter connected to J7.*

## Block diagram (design 0x2B)

![Block diagram of the VICII design 0x2B](images/MKR_VIC_Diagram1.png)

Six custom IP blocks in a Lattice Propel SoC:

- **mkr_spi:** SPI gateway between the Arduino and the FPGA, with DMA and MKR reset.
- **VIC 2.0.0:** video controller with registers, colour tables, sprites and HDMI/audio output.
- **sid6581:** SID-compatible sound generator (3 voices, filter, PWM audio).
- **sidplayer:** loop player with 8 play slots.
- **cpu6510 and uart6526:** a 6510 CPU with a UART console; it shows the boot screen and releases the MKR reset.
- **Memory:** five standard dual-port RAM blocks hold the video memory.

## Start-up screen

![Start-up screen: XO4 COMPANION V2B, VICII 6569, SID 6581](images/Startup.jpg)

## Results

- **Video:** HDMI 720 x 480p at 59.94 Hz; 320 x 200 bitmap and text modes, 4 colour tables, 8 sprites with collisions, hardware and automatic scrolling.
- **Sound:** SID 6581 compatible sound (3 voices, filter) on the HDMI monitor and on a PWM pin to an amplified speaker; the loop player plays up to 8 stored effects without SPI traffic.
- **Host link:** SPI at 12 MHz with DMA reaches all video memory, registers and the sound blocks.
- **Implementation:** fits the LFMXO4-110HC (4665 of 4700 slices, 99 %; 46 of 48 memory blocks). Timing is met. The design is stored in flash and starts at power-up.

## Repository contents

- `Arduino/`: Arduino libraries (XO4Vic for video, XO4Sid for sound) and sketches for MKR1000, MKR1010 and Nano 33 BLE.
- `XO4_FPGA/`: custom IP, bitstream, the Propel project archive, the hardware specification and the rebuild prompt.
- `Hardware/`: board schematics and outline, pin mapping and reference guides.
- `scripts/`: PC scripts that create screens, sprites, fonts and sound sets (see `scripts/README.md`).
- `images/`: pictures used in this file.
- `VICII_Project_Summary.pdf`, `Arduino_XO4VicII_Library.pdf`, `VIC_SID_Companion_Story.pdf`: summary, library description and project story.

## Demo sketches

- **VIC_Text, VIC_Font:** text mode and font tests.
- **VIC_Graphics, VIC_Sprites:** bitmap mode and sprite tests.
- **SID_Play, SID_Loops:** tunes converted from .sid and MIDI files, and the loop player.
- **RAMio_Game:** a game with three levels, scrolling, sprites and sound effects.
- **VIC_Animation:** logo animation with sprites, bitmap images and sounds.

## Known points

- Logic use is nearly full (99 % of the slices); new hardware features need room.


## Licence

See the `LICENSE` file.
