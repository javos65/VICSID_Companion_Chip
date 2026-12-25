/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

// BLE_Remote.ino - MKR WiFi 1010 (BLE through the NINA-W102 module), copy of nano/BLE_Remote: connect to the ZM-T6 gamepad over BLE (HID over GATT, service
// 0x1812) as central, list its services and characteristics, subscribe to everything that can
// notify and print the raw report bytes for every button / stick change.
// Step C of nano/Remote_controller.md: the output gives the byte layout of the reports.
// The XO4 is not used: D4 (its chip select) is only held high; the hand wiring can stay connected.
//
// Library: ArduinoBLE (2.1.1). No pairing / bonding: the sketch tries plain GATT access first
// (as the ArduinoBLE HID explorer does). Mbed rules: no String kept (ArduinoBLE Strings are copied
// at once into fixed char arrays), no BLE callbacks (valueUpdated() is polled in loop()), no PWM,
// fixed tables.
//
// Serial keys (115200):
//   s  search the ZM-T6 (name "ZM-T6" or service 1812, up to 15 s) and connect
//   d  disconnect
//   i  print the services / characteristics again (when connected)
//   a  print all reports / only reports that changed (default: changed only)
// Put the gamepad in pairing mode (LED flashes fast) before s.
#include <ArduinoBLE.h>

const uint8_t XO4_CS = 4;              // keep the XO4 deselected
const char *TARGET_NAME = "ZM-T6";
const uint32_t SEARCH_MS = 15000;
const uint8_t MAX_SUB = 16;            // subscribed characteristics
const uint8_t MAX_REP = 24;            // bytes kept per report for the "changed" compare

static BLEDevice pad;
static bool connected = false;
static bool printAll = false;

struct Sub {
    BLECharacteristic ch;
    char uuid[37];
    uint8_t svc;                       // service number in the list
    uint8_t refId, refType;            // HID report reference (descriptor 2908), 0 = none
    uint8_t last[MAX_REP];
    uint8_t lastLen;
    uint32_t count;
};
static Sub sub[MAX_SUB];
static uint8_t nSub = 0;

static void copyStr(char *dst, size_t n, const String &s)
{
    strncpy(dst, s.c_str(), n - 1);
    dst[n - 1] = 0;
}

static void printHex(const uint8_t *p, int n)
{
    char b[4];
    for (int i = 0; i < n; i++) {
        snprintf(b, sizeof b, "%02X ", p[i]);
        Serial.print(b);
    }
}

// a few printable characters of a value (names, versions)
static void printAscii(const uint8_t *p, int n)
{
    bool txt = n > 0;
    for (int i = 0; i < n; i++) if (p[i] < 0x20 || p[i] > 0x7E) { txt = false; break; }
    if (!txt) return;
    Serial.print(F(" \""));
    for (int i = 0; i < n; i++) Serial.print((char)p[i]);
    Serial.print('"');
}

static const __FlashStringHelper *uuidName(const char *u)
{
    if (!strcmp(u, "1800")) return F("Generic Access");
    if (!strcmp(u, "1801")) return F("Generic Attribute");
    if (!strcmp(u, "180a")) return F("Device Information");
    if (!strcmp(u, "180f")) return F("Battery");
    if (!strcmp(u, "1812")) return F("HID");
    if (!strcmp(u, "2a00")) return F("Device Name");
    if (!strcmp(u, "2a01")) return F("Appearance");
    if (!strcmp(u, "2a19")) return F("Battery Level");
    if (!strcmp(u, "2a22")) return F("Boot Keyboard Input");
    if (!strcmp(u, "2a32")) return F("Boot Keyboard Output");
    if (!strcmp(u, "2a33")) return F("Boot Mouse Input");
    if (!strcmp(u, "2a4a")) return F("HID Information");
    if (!strcmp(u, "2a4b")) return F("Report Map");
    if (!strcmp(u, "2a4c")) return F("HID Control Point");
    if (!strcmp(u, "2a4d")) return F("Report");
    if (!strcmp(u, "2a4e")) return F("Protocol Mode");
    if (!strcmp(u, "2a50")) return F("PnP ID");
    if (!strcmp(u, "2a29")) return F("Manufacturer Name");
    if (!strcmp(u, "2a24")) return F("Model Number");
    if (!strcmp(u, "2a26")) return F("Firmware Revision");
    return F("");
}

static void printProps(uint8_t p)
{
    char b[24];
    snprintf(b, sizeof b, "[%s%s%s%s%s]",
             (p & BLERead) ? "R" : "", (p & BLEWrite) ? "W" : "", (p & BLEWriteWithoutResponse) ? "w" : "",
             (p & BLENotify) ? "N" : "", (p & BLEIndicate) ? "I" : "");
    Serial.print(b);
}

// list everything; with doSubscribe, subscribe to every characteristic that can notify
static void explore(bool doSubscribe)
{
    char b[80];
    char dn[32];
    copyStr(dn, sizeof dn, pad.deviceName());
    snprintf(b, sizeof b, "\ndevice name \"%s\", appearance 0x%04X, %d services",
             dn, (unsigned)pad.appearance(), pad.serviceCount());
    Serial.println(b);
    if (doSubscribe) nSub = 0;

    for (int s = 0; s < pad.serviceCount(); s++) {
        BLEService svc = pad.service(s);
        char su[37];
        copyStr(su, sizeof su, svc.uuid());
        snprintf(b, sizeof b, "S%d  %s  ", s + 1, su);
        Serial.print(b); Serial.println(uuidName(su));

        for (int c = 0; c < svc.characteristicCount(); c++) {
            BLECharacteristic ch = svc.characteristic(c);
            char cu[37];
            copyStr(cu, sizeof cu, ch.uuid());
            snprintf(b, sizeof b, "    %s ", cu);
            Serial.print(b);
            printProps(ch.properties());
            Serial.print(' '); Serial.print(uuidName(cu));

            uint8_t refId = 0, refType = 0;
            BLEDescriptor ref = ch.descriptor("2908");          // HID report reference: ID, type
            if (ref && ref.read() && ref.valueLength() >= 2) {
                refId = ref.value()[0]; refType = ref.value()[1];
                snprintf(b, sizeof b, "  report ID %u type %u (%s)", refId, refType,
                         refType == 1 ? "input" : refType == 2 ? "output" : refType == 3 ? "feature" : "?");
                Serial.print(b);
            }
            if (ch.canRead() && ch.read()) {
                int n = ch.valueLength();
                snprintf(b, sizeof b, "\n        value %d B: ", n);
                Serial.print(b);
                printHex(ch.value(), n > 64 ? 64 : n);
                if (n > 64) Serial.print(F("..."));
                printAscii(ch.value(), n > 30 ? 0 : n);
            }
            if (doSubscribe && ch.canSubscribe() && nSub < MAX_SUB) {
                bool ok = ch.subscribe();
                Sub &u = sub[nSub];
                u.ch = ch;
                strcpy(u.uuid, cu);
                u.svc = (uint8_t)(s + 1);
                u.refId = refId; u.refType = refType;
                u.lastLen = 0; u.count = 0;
                snprintf(b, sizeof b, "\n        -> subscribe #%u %s", nSub + 1, ok ? "ok" : "FAILED (kept, may still notify)");
                Serial.print(b);
                nSub++;
            }
            Serial.println();
        }
    }
    snprintf(b, sizeof b, "%u characteristics subscribed. Press buttons / move sticks.", nSub);
    Serial.println(b);
}

static bool search()
{
    Serial.println(F("\nsearching ZM-T6 (15 s) - gamepad in pairing mode?"));
    BLE.scan(true);
    uint32_t t0 = millis();
    while (millis() - t0 < SEARCH_MS) {
        BLEDevice p = BLE.available();
        if (!p) continue;
        bool hit = false;
        if (p.hasLocalName()) {
            char n[24];
            copyStr(n, sizeof n, p.localName());
            if (!strcmp(n, TARGET_NAME)) hit = true;
        }
        for (int k = 0; !hit && k < p.advertisedServiceUuidCount(); k++) {
            char u[37];
            copyStr(u, sizeof u, p.advertisedServiceUuid(k));
            if (!strcmp(u, "1812")) hit = true;
        }
        if (!hit) continue;
        BLE.stopScan();
        char a[18], b[64];
        copyStr(a, sizeof a, p.address());
        snprintf(b, sizeof b, "found %s rssi %d, connecting ...", a, p.rssi());
        Serial.println(b);
        if (!p.connect()) { Serial.println(F("connect FAILED")); return false; }
        Serial.println(F("connected, discovering attributes ..."));
        uint32_t t1 = millis();
        if (!p.discoverAttributes()) {
            Serial.println(F("discover attributes FAILED, disconnect"));
            p.disconnect();
            return false;
        }
        snprintf(b, sizeof b, "discovery took %lu ms", (unsigned long)(millis() - t1));
        Serial.println(b);
        pad = p;
        return true;
    }
    BLE.stopScan();
    Serial.println(F("ZM-T6 not found"));
    return false;
}

static void showReport(uint8_t i)
{
    Sub &u = sub[i];
    int n = u.ch.valueLength();
    const uint8_t *v = u.ch.value();
    u.count++;
    int keep = n > MAX_REP ? MAX_REP : n;
    bool same = (n == u.lastLen) && !memcmp(v, u.last, keep);
    memcpy(u.last, v, keep);
    u.lastLen = (uint8_t)n;
    if (same && !printAll) return;
    char b[48];
    snprintf(b, sizeof b, "#%u S%u %s id %u  %2d B: ", i + 1, u.svc, u.uuid, u.refId, n);
    Serial.print(b);
    printHex(v, n);
    Serial.println();
}

static void help()
{
    Serial.println(F("Keys: s search + connect, d disconnect, i info, a all / changed reports"));
}

void setup()
{
    pinMode(XO4_CS, OUTPUT);
    digitalWrite(XO4_CS, HIGH);
    Serial.begin(115200);
    uint32_t t0 = millis();
    while (!Serial && millis() - t0 < 2000) {}
    Serial.println(F("\nMKR WiFi 1010 - BLE_Remote: ZM-T6 gamepad over BLE HID, raw reports"));
    while (!BLE.begin()) {
        Serial.println(F("BLE.begin() failed, retry in 1 s"));
        delay(1000);
    }
    help();
}

void loop()
{
    BLE.poll();
    if (connected) {
        if (!pad.connected()) {
            connected = false;
            nSub = 0;
            Serial.println(F("\ndisconnected (s = search again; the gamepad may need pairing mode again)"));
        } else {
            for (uint8_t i = 0; i < nSub; i++)
                if (sub[i].ch.valueUpdated()) showReport(i);
        }
    }

    while (Serial.available()) {
        char c = (char)Serial.read();
        switch (c) {
            case 's':
                if (connected) { Serial.println(F("already connected (d = disconnect)")); break; }
                if (search()) { connected = true; explore(true); }
                break;
            case 'd':
                if (connected) { pad.disconnect(); }
                else Serial.println(F("not connected"));
                break;
            case 'i':
                if (connected) explore(false); else Serial.println(F("not connected"));
                break;
            case 'a':
                printAll = !printAll;
                Serial.println(printAll ? F("printing all reports") : F("printing changed reports only"));
                break;
            case '?': help(); break;
        }
    }
}
