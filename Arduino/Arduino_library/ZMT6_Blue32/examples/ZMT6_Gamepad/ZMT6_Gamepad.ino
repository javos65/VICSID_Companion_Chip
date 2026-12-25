/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

// ZMT6_Gamepad.ino - ZMT6_Blue32 example: ZM-T6 gamepad on the MKR WiFi 1010 (NINA with Bluepad32).
// Prints every button press / release by name and the sticks when they move.
// Serial keys (115200): b search  d disconnect  x forget paired gamepads  l / i info  ? help
#include <ZMT6Gamepad.h>

const uint8_t XO4_CS = 4;              // keep the XO4 deselected
ZMT6Gamepad pad;

static void help() { Serial.println(F("Keys: b search, d disconnect, x forget paired gamepads, l / i info, ? help")); }

void setup()
{
    pinMode(XO4_CS, OUTPUT);
    digitalWrite(XO4_CS, HIGH);
    Serial.begin(115200);
    uint32_t t0 = millis();
    while (!Serial && millis() - t0 < 2000) {}
    Serial.println(F("\nZMT6_Blue32 - ZM-T6 gamepad through Bluepad32 on NINA"));
    pad.setLog(&Serial);
    if (!pad.begin(true)) Serial.println(F("flash the Bluepad32 for NINA firmware first"));
    help();
}

void loop()
{
    static uint8_t lx = 128, ly = 128, rx = 128, ry = 128;
    pad.poll();
    if (pad.update()) {
        for (uint8_t i = 0; i < zmt6::NBUTTONS; i++) {
            zmt6::Button b = (zmt6::Button)i;
            if (pad.justPressed(b)) { Serial.print(ZMT6Gamepad::name(b)); Serial.println(F(" pressed")); }
            if (pad.justReleased(b)) { Serial.print(ZMT6Gamepad::name(b)); Serial.println(F(" released")); }
        }
        const zmt6::State &s = pad.state();
        if (abs(s.lx - lx) > 10 || abs(s.ly - ly) > 10 || abs(s.rx - rx) > 10 || abs(s.ry - ry) > 10) {
            char t[48];
            snprintf(t, sizeof t, "sticks L %3u %3u  R %3u %3u", s.lx, s.ly, s.rx, s.ry);
            Serial.println(t);
            lx = s.lx; ly = s.ly; rx = s.rx; ry = s.ry;
        }
    }
    while (Serial.available()) {
        switch ((char)Serial.read()) {
            case 'b': pad.search(); break;
            case 'd': pad.disconnect(); break;
            case 'x': pad.forget(); break;
            case 'l':
            case 'i': pad.printInfo(Serial); break;
            case '?': help(); break;
        }
    }
    delay(10);
}
