# Games for the VICSID Companion Chip

Games built for the VICSID Companion Chip (MachXO4 Companion board) and run on Arduino microcontrollers. The Arduino runs the game logic and sends video and sound commands to the FPGA over SPI; the picture and sound come out over HDMI.

The sketches in this folder are for the Arduino MKR WiFi 1010 (`MKR1010\`) and use the XO4Vic and XO4Sid libraries from the `Arduino` folder. Both games can be played with a ZM-T6 Bluetooth gamepad or with keys over the serial port.

## RAM-IO

<img src="game_images/Ramio_game.jpg" alt="Super RAM-IO title screen" width="500">

A platform game in the style of the classic 8-bit platformers. It was built during the testing of the companion chip and uses all of its features:

- **Video:** scrolling bitmap background (seamless hardware scroll) and sprites for the player, the enemies and the obstacles, with separate colour tables.
- **Sound:** SID loops for the sound effects and a tune, with audio over HDMI.
- **Game:** three levels of rising difficulty, a fly bar, score, help page and game-over screen.
- **Sketch:** `MKR1010\RAMio_Game\RAMio_Game.ino`

## Angel Arrows

<img src="game_images/Angel%20Arrows.jpg" alt="Angel Arrows title screen" width="500">

A Christmas game: an angel flies over a snowy world and shoots love arrows at grumpy snowmen, storm clouds and frost imps. Every hit turns a grump happy; fill the peace meter to reach the next level.

- **Built by Claude Code in 30 minutes.**
- **Levels:** Snowy Village and The North Pole, then a "Merry Christmas" end screen.
- **Features used:** scrolling bitmap pictures, 8 sprites with their own colour tables, a text overlay (score and falling snow), palette fades and colour cycling, SID loops for the effects and a three-voice "Jingle Bells" arrangement.
- **Sketch:** `MKR1010\AngelArrows\AngelArrows.ino`

## Controls

- **Gamepad (ZM-T6):** stick or D-pad to move or fly, B to jump or fire, Y to pause.
- **Serial terminal (115200):** keys as described in the header of each sketch.

## Folder contents

- `MKR1010\RAMio_Game`: the RAM-IO sketch with its graphics and sound data.
- `MKR1010\AngelArrows`: the Angel Arrows sketch with its graphics and sound data.
- `game_images`: the pictures used in this file.

