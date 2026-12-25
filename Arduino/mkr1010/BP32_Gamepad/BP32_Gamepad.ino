/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

// BP32_Gamepad.ino - MKR WiFi 1010: ZM-T6 gamepad through Bluepad32 on the NINA-W102 module.
// The NINA module runs the Bluepad32 for NINA firmware (4.0.3 / 4.2.0) instead of the Arduino NINA
// firmware: it does the Bluetooth connection and HID decoding itself, the SAMD21 reads the result over
// the same SPI link (library "Bluepad32 for NINA-W10 boards", Bluepad32.h). WiFi and ArduinoBLE do not
// work with this firmware; back to the Arduino firmware: arduino-fwuploader ... -m NINA@3.0.2.
// New gamepad: pairing mode (ZM-T6: X + HOME). Prints only when something changes.
// Serial keys (115200): b scan on  s scan off  l list  x/f clear paired gamepads  i info  ? help
#include <Bluepad32.h>

const uint8_t XO4_CS = 4;              // keep the XO4 deselected
const int STICK_STEP = 40;             // print sticks when they moved this much (range -511..512)

static ControllerPtr pads[BP32_MAX_CONTROLLERS];

struct Shown { uint8_t dpad; uint16_t buttons, misc; int32_t lx, ly, rx, ry, brake, throttle; };
static Shown shown[BP32_MAX_CONTROLLERS];

static void onConnected(ControllerPtr c)
{
    for (int i = 0; i < BP32_MAX_CONTROLLERS; i++) {
        if (pads[i]) continue;
        pads[i] = c;
        memset(&shown[i], 0, sizeof(Shown));
        ControllerProperties p = c->getProperties();
        char b[112];
        snprintf(b, sizeof b, "connected, slot %d: %02x:%02x:%02x:%02x:%02x:%02x  VID/PID %04x:%04x",
                 i, p.btaddr[0], p.btaddr[1], p.btaddr[2], p.btaddr[3], p.btaddr[4], p.btaddr[5],
                 p.vendor_id, p.product_id);
        Serial.println(b);
        return;
    }
    Serial.println(F("connected, but no free slot"));
}

static void onDisconnected(ControllerPtr c)
{
    for (int i = 0; i < BP32_MAX_CONTROLLERS; i++)
        if (pads[i] == c) { pads[i] = nullptr; Serial.print(F("disconnected, slot ")); Serial.println(i); return; }
}

static bool moved(int32_t a, int32_t b) { return (a > b ? a - b : b - a) >= STICK_STEP; }

static void showPad(int i, ControllerPtr c)
{
    Shown n = { c->dpad(), c->buttons(), c->miscButtons(), c->axisX(), c->axisY(), c->axisRX(), c->axisRY(),
                c->brake(), c->throttle() };
    Shown &o = shown[i];
    bool change = n.dpad != o.dpad || n.buttons != o.buttons || n.misc != o.misc || moved(n.lx, o.lx) || moved(n.ly, o.ly)
               || moved(n.rx, o.rx) || moved(n.ry, o.ry) || moved(n.brake, o.brake) || moved(n.throttle, o.throttle);
    if (!change) return;
    char b[128];
    snprintf(b, sizeof b, "%d: dpad %02x  buttons %04x  misc %02x  L %4ld %4ld  R %4ld %4ld  brake %4ld  throttle %4ld",
             i, n.dpad, n.buttons, n.misc, (long)n.lx, (long)n.ly, (long)n.rx, (long)n.ry, (long)n.brake, (long)n.throttle);
    Serial.println(b);
    o = n;
}

static void info()
{
    Serial.print(F("NINA firmware: "));
    Serial.println(BP32.firmwareVersion());
    const uint8_t *a = BP32.localBdAddress();
    char b[40];
    snprintf(b, sizeof b, "NINA BD address: %02x:%02x:%02x:%02x:%02x:%02x", a[0], a[1], a[2], a[3], a[4], a[5]);
    Serial.println(b);
}

// Bluepad32 has no scan-result API: "scan" = discovery mode on (new gamepads may pair), "list" = the
// gamepads connected now, "clear" = forget the stored pairing keys.
static void scanOn(bool on)
{
    BP32.enableNewBluetoothConnections(on);
    Serial.println(on ? F("scan on: discovery mode, new gamepads can pair (pairing mode, ZM-T6 X + HOME)")
                      : F("scan off: only paired gamepads can connect"));
}

static void list()
{
    int n = 0;
    for (int i = 0; i < BP32_MAX_CONTROLLERS; i++) {
        if (!pads[i] || !pads[i]->isConnected()) continue;
        ControllerProperties p = pads[i]->getProperties();
        char b[96];
        snprintf(b, sizeof b, "  slot %d: %02x:%02x:%02x:%02x:%02x:%02x  VID/PID %04x:%04x  %s", i,
                 p.btaddr[0], p.btaddr[1], p.btaddr[2], p.btaddr[3], p.btaddr[4], p.btaddr[5],
                 p.vendor_id, p.product_id, pads[i]->isGamepad() ? "gamepad" : "other");
        Serial.println(b);
        n++;
    }
    Serial.print(n);
    Serial.println(F(" gamepad(s) connected"));
}

static void help()
{
    Serial.println(F("Keys: b scan on, s scan off, l list, x clear (forget paired gamepads), i info, ? help"));
}

void setup()
{
    pinMode(XO4_CS, OUTPUT);
    digitalWrite(XO4_CS, HIGH);
    Serial.begin(115200);
    uint32_t t0 = millis();
    while (!Serial && millis() - t0 < 2000) {}
    Serial.println(F("\nMKR WiFi 1010 - BP32_Gamepad: Bluepad32 on NINA"));
    info();
    BP32.setup(&onConnected, &onDisconnected);
    scanOn(true);                      // do not rely on the firmware default
    Serial.println(F("waiting for a gamepad (new one: pairing mode, ZM-T6 X + HOME)"));
    help();
}

void loop()
{
    BP32.update();
    for (int i = 0; i < BP32_MAX_CONTROLLERS; i++)
        if (pads[i] && pads[i]->isConnected() && pads[i]->isGamepad()) showPad(i, pads[i]);

    while (Serial.available()) {
        switch ((char)Serial.read()) {
            case 'b': scanOn(true); break;
            case 's': scanOn(false); break;
            case 'l': list(); break;
            case 'x':
            case 'f': BP32.forgetBluetoothKeys(); Serial.println(F("paired gamepads forgotten")); break;
            case 'i': info(); break;
            case '?': help(); break;
        }
    }
    delay(20);
}
