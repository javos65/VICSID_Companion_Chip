/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

// HelloXO4 - XO4Companion library example: finds the MachXO4 Companion chip, checks the design
// version against the driver (V2C = 0x2C), writes a text screen and plays a short SID tone.
// Wiring: default SPI port, chip select D4, READY D5 (change the constructors for other pins).
#include <XO4Companion.h>

XO4Vic vicChip(4, 5);      // CS, READY; SPI clock XO4_SPI_HZ (12 MHz SAMD, 8 MHz others)
XO4Sid sndChip(4);         // same CS and SPI bus (SPI target 1)

void setup()
{
    Serial.begin(115200);
    if (!vicChip.begin()) { Serial.println("XO4 Companion not found"); while (true) {} }
    sndChip.begin();
    uint8_t v = vicChip.version();
    Serial.print("design 0x"); Serial.print(v, HEX);
    Serial.println(v == vic::DRIVER_VERSION ? " (matches the driver)" : " (driver is for 0x2C)");

    vicChip.setMode(XO4Vic::TEXT);            // the sketch sets everything itself
    vicChip.setBorder(vic::LIGHT_BLUE);
    vicChip.setBackground(vic::BLUE);
    vicChip.clear(vic::LIGHT_BLUE);
    vicChip.printAt(10, 10, "HELLO XO4 COMPANION", vic::WHITE);
    vicChip.setCursor(0, 12);
    vicChip.setTextColour(vic::LIGHT_BLUE);
    vicChip.print("DESIGN VERSION 0x");
    vicChip.println(v, HEX);

    sndChip.reset();
    sndChip.volume(15);
    sndChip.voice(0, sid::freq(440.0f), 0, 0x09, 0x00);   // A4, attack 0, decay 9
    sndChip.control(0, sid::TRIANGLE | sid::GATE);
    delay(300);
    sndChip.control(0, sid::TRIANGLE);
}

void loop() {}
