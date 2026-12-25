/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

// BLE_Scan.ino - MKR WiFi 1010 (BLE through the NINA-W102 module), copy of nano/BLE_Scan: scan for Bluetooth Low Energy devices on command and mark the HID
// ones (service 0x1812, "HID over GATT"), to find out whether the ZM-T6 gamepad uses BLE in any of
// its modes. Step B of nano/Remote_controller.md. The XO4 is not used: D4 (its chip select) is
// only held high so the XO4 SPI stays idle; the hand wiring can stay connected.
//
// Library: ArduinoBLE (2.1.1). Mbed rules: no String kept (ArduinoBLE returns String; it is copied
// at once into fixed char arrays), no BLE callbacks (BLE.available() is polled in loop()),
// no PWM, fixed table of MAX_DEV devices.
//
// Serial keys (115200):
//   s  scan: SCAN_MS (10 s) of listening, then the list of the devices heard in that scan
//   c  clear the list
//   l  list again: only the devices heard in the last scan (live ones)
// Nothing is scanned or printed between the commands.
// To find the gamepad: s with the gamepad off, then s with the gamepad in pairing mode, compare.
#include <ArduinoBLE.h>

const uint8_t XO4_CS = 4;              // keep the XO4 deselected
const uint8_t MAX_DEV = 48;
const uint8_t MAX_UUID = 4;
const uint32_t SCAN_MS = 10000;

struct Dev {
    char addr[18];                     // "aa:bb:cc:dd:ee:ff"
    char name[24];
    char uuid[MAX_UUID][37];           // advertised service UUIDs (16-bit ones as "1812")
    uint8_t nUuid;
    int8_t rssi;
    uint8_t mfrLen;                    // manufacturer data length
    uint16_t mfrId;                    // company ID (first 2 bytes, little endian), 0xFFFF = none
    bool hid;
};
static Dev dev[MAX_DEV];
static uint8_t nDev = 0;
static bool scanning = false;
static uint32_t nAdv = 0;              // advertising reports received in the last scan (diagnostic)
static uint32_t scanStartMs = 0;

static void copyStr(char *dst, size_t n, const String &s)
{
    strncpy(dst, s.c_str(), n - 1);
    dst[n - 1] = 0;
}

static int findDev(const char *addr)
{
    for (uint8_t i = 0; i < nDev; i++)
        if (!strcmp(dev[i].addr, addr)) return i;
    return -1;
}

static void printDev(uint8_t n, const Dev &d)
{
    char b[112];
    char mfr[12] = "-";
    if (d.mfrLen) snprintf(mfr, sizeof mfr, "%04X/%uB", d.mfrId, d.mfrLen);
    snprintf(b, sizeof b, "%2u  %s  rssi %4d  mfr %-9s  name \"%s\"  uuids:",
             n, d.addr, d.rssi, mfr, d.name[0] ? d.name : "-");
    Serial.print(b);
    if (!d.nUuid) Serial.print(F(" -"));
    for (uint8_t k = 0; k < d.nUuid; k++) { Serial.print(' '); Serial.print(d.uuid[k]); }
    if (d.hid) Serial.print(F("   <<< HID 1812"));
    Serial.println();
}

static void list()
{
    if (!nDev) { Serial.println(F("list is empty (s = scan)")); return; }
    uint8_t hid = 0;
    Serial.println(F("\n--  address            rssi  mfr ID/len  name / advertised services"));
    for (uint8_t i = 0; i < nDev; i++) {
        printDev(i + 1, dev[i]);
        if (dev[i].hid) hid++;
    }
    char b[64];
    snprintf(b, sizeof b, "-- %u devices, %u HID (1812) --", nDev, hid);
    Serial.println(b);
}

static void help()
{
    Serial.println(F("Keys: s scan 10 s, c clear list, l list again"));
}

static void startScan()
{
    nDev = 0;                          // the list shows only what is heard in this scan
    nAdv = 0;
    // with duplicates: names and UUIDs that come later are caught. MKR WiFi 1010 (NINA over HCI):
    // the result is checked, a scan that does not start is retried once after a stopScan().
    int ok = BLE.scan(true);
    if (!ok) {
        Serial.println(F("BLE.scan() failed - stopScan() and retry"));
        BLE.stopScan();
        delay(50);
        ok = BLE.scan(true);
    }
    Serial.print(F("\nscanning 10 s ... (BLE.scan() = "));
    Serial.print(ok);
    Serial.println(')');
    scanning = ok;
    scanStartMs = millis();
}

static void takeResult()
{
    BLEDevice p = BLE.available();
    if (!p) return;
    nAdv++;
    char addr[18];
    copyStr(addr, sizeof addr, p.address());
    int i = findDev(addr);
    if (i < 0) {
        if (nDev >= MAX_DEV) return;
        i = nDev++;
        memset(&dev[i], 0, sizeof(Dev));
        strcpy(dev[i].addr, addr);
        dev[i].mfrId = 0xFFFF;
    }
    Dev &d = dev[i];
    d.rssi = (int8_t)p.rssi();
    if (p.hasLocalName() && !d.name[0]) copyStr(d.name, sizeof d.name, p.localName());
    int nu = p.advertisedServiceUuidCount();
    for (int k = 0; k < nu && d.nUuid < MAX_UUID; k++) {
        char u[37];
        copyStr(u, sizeof u, p.advertisedServiceUuid(k));
        bool known = false;
        for (uint8_t j = 0; j < d.nUuid; j++) if (!strcmp(d.uuid[j], u)) known = true;
        if (known) continue;
        strcpy(d.uuid[d.nUuid++], u);
        if (!strcmp(u, "1812") || !strncmp(u, "00001812-", 9)) d.hid = true;
    }
    if (!d.mfrLen) {
        uint8_t m[32];
        int ml = p.manufacturerData(m, sizeof m);
        if (ml > 0) {
            d.mfrLen = (uint8_t)ml;
            if (ml >= 2) d.mfrId = (uint16_t)(m[0] | (m[1] << 8));
        }
    }
}

void setup()
{
    pinMode(XO4_CS, OUTPUT);
    digitalWrite(XO4_CS, HIGH);
    Serial.begin(115200);
    uint32_t t0 = millis();
    while (!Serial && millis() - t0 < 2000) {}
    Serial.println(F("\nMKR WiFi 1010 - BLE_Scan: BLE scan on command, HID (1812) marked"));
    while (!BLE.begin()) {
        Serial.println(F("BLE.begin() failed, retry in 1 s"));
        delay(1000);
    }
    help();
}

void loop()
{
    if (scanning) {
        takeResult();
        if (millis() - scanStartMs >= SCAN_MS) {
            BLE.stopScan();
            scanning = false;
            Serial.print(F("scan done: "));
            Serial.print(nAdv);
            Serial.println(F(" advertising reports"));
            list();
        }
    }

    while (Serial.available()) {
        char c = (char)Serial.read();
        switch (c) {
            case 's': startScan(); break;
            case 'c': if (scanning) { BLE.stopScan(); scanning = false; }
                      nDev = 0; Serial.println(F("list cleared")); break;
            case 'l': list(); break;
            case '?': help(); break;
        }
    }
}
