/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

// BLE_Gamepad.ino - MKR WiFi 1010 (BLE through the NINA-W102 module), copy of nano/BLE_Gamepad: demo and test of the ZMT6Gamepad driver (ZM-T6 gamepad over BLE,
// mode Android standard / HID gamepad = X + HOME; key set as on the TERIOS T6).
//  - connects by itself when the gamepad is found (at start-up and after a lost connection,
//    30 s search); s searches again (e.g. after X + HOME pairing mode), c forces a connect
//  - prints every button press / release by name and the sticks and triggers when they move
//  - learn mode (m): asks for every button in turn, finds its place in the report and prints a
//    mapping table for ZMT6Gamepad.cpp; the learned table is used at once (until reset)
// The XO4 is not used: D4 (its chip select) is only held high; the hand wiring can stay connected.
//
// Serial keys (115200):
//   s search   c connect (forced)   d disconnect   r raw report on / off
//   b BLE scan 10 s (all devices, kept in a list)   l list again   x clear the list
//   m learn mode (k = skip a button that the gamepad does not have, q = stop)   p print map   ? help
#include <WiFiNINA.h>                       // NINA module library (WiFi side; installed 2026-12-24)
#include "ZMT6Gamepad.h"                   // local NINA test copy of the driver

using namespace zmt6;

const uint8_t XO4_CS = 4;              // keep the XO4 deselected
const uint8_t STICK_STEP = 8;          // print sticks / triggers when they moved this much

static ZMT6Gamepad pad;
static bool showRaw = false;
static State shown;
static bool haveShown = false;

// ------------------------------------------------------------------ learn mode
static bool learning = false;
static uint8_t learnIdx = 0;
static bool waitRelease = false;
static uint8_t rest[10];               // report at rest, taken when learn mode starts
static Map learned[NBUTTONS];

static void promptLearn()
{
    char b[64];
    snprintf(b, sizeof b, "learn %2u/%u: press %s  (k = skip, q = stop)",
             learnIdx + 1, NBUTTONS, ZMT6Gamepad::name((Button)learnIdx));
    Serial.println(b);
}

static void printMap(const Map *m)
{
    static const char *const kind[] = { "NONE", "BIT", "HAT", "AXIS_LO", "AXIS_HI" };
    Serial.println(F("\nconst Map DEFAULT_MAP[NBUTTONS] = {"));
    char b[64];
    for (uint8_t i = 0; i < NBUTTONS; i++) {
        snprintf(b, sizeof b, "    { %-7s, %u, 0x%02X },   // %s", kind[m[i].kind < 5 ? m[i].kind : 0],
                 m[i].byte, m[i].mask, ZMT6Gamepad::name((Button)i));
        Serial.println(b);
    }
    Serial.println(F("};"));
}

static void startLearn()
{
    if (!pad.connected()) { Serial.println(F("not connected")); return; }
    const State &s = pad.state();
    if (s.rawLen < 9) { Serial.println(F("no report yet: move a stick once, then m")); return; }
    memcpy(rest, s.raw, sizeof rest);
    learning = true;
    learnIdx = 0;
    waitRelease = false;
    Serial.println(F("\nlearn mode: hands off the sticks; press each button once when asked"));
    promptLearn();
}

static void nextLearn()
{
    if (++learnIdx < NBUTTONS) { promptLearn(); return; }
    learning = false;
    Serial.println(F("learn mode done - table (now in use; paste into ZMT6Gamepad.cpp to keep it):"));
    printMap(learned);
    pad.setMap(learned);
}

static bool atRest(const uint8_t *v)
{
    for (uint8_t i = 0; i < 4; i++) if (v[i] < 0x50 || v[i] > 0xB0) return false;
    return v[4] == rest[4] && v[5] == rest[5] && v[6] == rest[6];
}

// one report in learn mode: find what the asked button changed
static void learnReport(const State &s)
{
    const uint8_t *v = s.raw;
    if (waitRelease) {
        if (atRest(v)) { waitRelease = false; nextLearn(); }
        return;
    }
    Map m = { NONE, 0, 0 };
    for (uint8_t i = 5; i <= 6 && m.kind == NONE; i++) {        // 1. a new button bit
        uint8_t nb = v[i] & ~rest[i];
        if (nb) { m.kind = BIT; m.byte = i; m.mask = nb & (uint8_t)(-nb); }   // lowest new bit
    }
    if (m.kind == NONE && v[4] != rest[4] && v[4] < 8) {          // 2. the hat switch
        uint8_t h = v[4];
        m.kind = HAT; m.byte = 4;
        m.mask = (uint8_t)((1u << h) | (1u << ((h + 1) & 7)) | (1u << ((h + 7) & 7)));
    }
    for (uint8_t i = 0; i < 4 && m.kind == NONE; i++) {           // 3. a stick at its end
        if (v[i] < 0x20) { m.kind = AXIS_LO; m.byte = i; m.mask = 0x40; }
        else if (v[i] > 0xE0) { m.kind = AXIS_HI; m.byte = i; m.mask = 0xC0; }
    }
    if (m.kind == NONE) return;
    learned[learnIdx] = m;
    char b[64];
    snprintf(b, sizeof b, "  %s: kind %u byte %u mask 0x%02X - release it",
             ZMT6Gamepad::name((Button)learnIdx), m.kind, m.byte, m.mask);
    Serial.println(b);
    waitRelease = true;
}

// ------------------------------------------------------------------ normal display
static bool moved(uint8_t a, uint8_t b) { return (a > b ? a - b : b - a) >= STICK_STEP; }

static void showState(const State &s)
{
    char b[96];
    for (uint8_t i = 0; i < NBUTTONS; i++) {
        if (pad.justPressed((Button)i))  { snprintf(b, sizeof b, "%s pressed", ZMT6Gamepad::name((Button)i)); Serial.println(b); }
        if (pad.justReleased((Button)i)) { snprintf(b, sizeof b, "%s released", ZMT6Gamepad::name((Button)i)); Serial.println(b); }
    }
    bool mv = !haveShown || moved(s.lx, shown.lx) || moved(s.ly, shown.ly) || moved(s.rx, shown.rx)
           || moved(s.ry, shown.ry) || moved(s.l2, shown.l2) || moved(s.r2, shown.r2);
    if (mv) {
        snprintf(b, sizeof b, "  LX %3u LY %3u  RX %3u RY %3u  L2 %3u R2 %3u",
                 s.lx, s.ly, s.rx, s.ry, s.l2, s.r2);
        Serial.println(b);
        shown = s;
        haveShown = true;
    }
    if (showRaw) {
        Serial.print(F("  raw "));
        for (uint8_t i = 0; i < s.rawLen; i++) { snprintf(b, sizeof b, "%02X ", s.raw[i]); Serial.print(b); }
        Serial.println();
    }
}

static void help()
{
    Serial.println(F("Keys: s search, c connect, d disconnect, b scan 10 s, l list, x clear list,"));
    Serial.println(F("      r raw on/off, m learn mode, p print map, ? help"));
}

void setup()
{
    pinMode(XO4_CS, OUTPUT);
    digitalWrite(XO4_CS, HIGH);
    Serial.begin(115200);
    uint32_t t0 = millis();
    while (!Serial && millis() - t0 < 2000) {}
    Serial.println(F("\nMKR WiFi 1010 - BLE_Gamepad: ZM-T6 driver test"));
    pad.setLog(&Serial);
    while (!pad.begin(true)) {
        Serial.println(F("BLE.begin() failed, retry in 1 s"));
        delay(1000);
    }
    help();
}

void loop()
{
    pad.poll();
    if (pad.update()) {
        if (learning) learnReport(pad.state());
        else showState(pad.state());
    }
    if (learning && !pad.connected()) { learning = false; Serial.println(F("learn mode stopped (not connected)")); }

    while (Serial.available()) {
        char c = (char)Serial.read();
        if (learning) {
            if (c == 'k') { learned[learnIdx] = { NONE, 0, 0 }; waitRelease = false; nextLearn(); }
            else if (c == 'q') { learning = false; Serial.println(F("learn mode stopped")); }
            continue;
        }
        switch (c) {
            case 's': if (pad.connected()) Serial.println(F("connected (d = disconnect first)")); else pad.search(); break;
            case 'c': pad.connect(); break;
            case 'd': pad.disconnect(); break;
            case 'b': pad.scanList(Serial, 10000); break;
            case 'l': pad.printScan(Serial); break;
            case 'x': pad.clearScan(); Serial.println(F("scan list cleared")); break;
            case 'r': showRaw = !showRaw; Serial.println(showRaw ? F("raw on") : F("raw off")); break;
            case 'm': startLearn(); break;
            case 'p': printMap(pad.map()); break;
            case '?': help(); break;
        }
    }
}
