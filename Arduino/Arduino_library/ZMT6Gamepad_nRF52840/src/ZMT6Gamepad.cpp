/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

// ZMT6Gamepad.cpp - see ZMT6Gamepad.h
#include "ZMT6Gamepad.h"

using namespace zmt6;

namespace zmt6 {
// Usual Android HID gamepad layout (bytes 5 and 6: A B C X Y Z L1 R1 / L2 R2 SELECT START HOME
// L3 R3), D-pad on the hat switch in byte 4.
// Confirmed with the learn mode on 2026-12-23 (mode X + HOME): A B X Y L1 R1 L2 R2 SELECT START
// and the 4 D-pad directions; L3 and R3 confirmed in a second run. HOME sends no report
// (tested): not mapped. All 16 buttons the gamepad sends are confirmed.
// Bit 6.5 was seen earlier while the left stick moved (probably L3).
const Map DEFAULT_MAP[NBUTTONS] = {
    { BIT, 5, 0x01 },   // A
    { BIT, 5, 0x02 },   // B
    { BIT, 5, 0x08 },   // X
    { BIT, 5, 0x10 },   // Y
    { BIT, 5, 0x40 },   // L1
    { BIT, 5, 0x80 },   // R1
    { BIT, 6, 0x01 },   // L2 (digital part; analog in byte 8)
    { BIT, 6, 0x02 },   // R2 (digital part; analog in byte 7)
    { BIT, 6, 0x04 },   // SELECT
    { BIT, 6, 0x08 },   // START
    { NONE, 0, 0x00 },  // HOME: not sent over BLE (the gamepad uses it for power / mode)
    { BIT, 6, 0x20 },   // L3
    { BIT, 6, 0x40 },   // R3
    { HAT, 4, 0x83 },   // UP:    hat 7, 0, 1
    { HAT, 4, 0x38 },   // DOWN:  hat 3, 4, 5
    { HAT, 4, 0xE0 },   // LEFT:  hat 5, 6, 7
    { HAT, 4, 0x0E },   // RIGHT: hat 1, 2, 3
};
}

static const char *const NAMES[NBUTTONS] = {
    "A", "B", "X", "Y", "L1", "R1", "L2", "R2", "SELECT", "START", "HOME", "L3", "R3",
    "UP", "DOWN", "LEFT", "RIGHT"
};

static const uint8_t REPORT_ID = 4;

static void copyStr(char *dst, size_t n, const String &s)
{
    strncpy(dst, s.c_str(), n - 1);
    dst[n - 1] = 0;
}

const char *ZMT6Gamepad::name(Button b) { return b < NBUTTONS ? NAMES[b] : "?"; }

void ZMT6Gamepad::say(const __FlashStringHelper *m) { if (_log) _log->println(m); }

bool ZMT6Gamepad::begin(bool autoConnect)
{
    if (!startStack()) return false;
    if (autoConnect) search();
    return true;
}

// BLE.begin(), up to STACK_TRIES times with longer pauses (BLE.end() between, which also cleans up
// a half-started stack). Sets _bleUp.
bool ZMT6Gamepad::startStack()
{
    for (uint8_t i = 0; i < STACK_TRIES; i++) {
        if (BLE.begin()) {
            _bleUp = true;
            if (i) say(F("ZM-T6: BLE stack running again"));
            return true;
        }
        say(F("ZM-T6: BLE.begin() failed, trying again"));
        BLE.end();
        delay(100 * (i + 1));                  // 100, 200, 300 ms
    }
    _bleUp = false;
    say(F("ZM-T6: BLE stack not running (tried again at the next search)"));
    return false;
}

// a stopped stack is started again, at most once per STACK_RETRY_MS: a failing BLE.begin() can take
// long, and the game loop must not stall on it every search
bool ZMT6Gamepad::stackUp()
{
    if (_bleUp) return true;
    if (_stackTry && millis() - _stackTry < STACK_RETRY_MS) return false;
    _stackTry = millis() | 1;
    return startStack();
}

// starts a scan with duplicates; a scan that does not start: the stack is restarted once
bool ZMT6Gamepad::startScan()
{
    if (!stackUp()) return false;
    if (BLE.scan(true)) return true;
    say(F("ZM-T6: scan did not start"));
    resetStack();
    return _bleUp && BLE.scan(true);
}

void ZMT6Gamepad::search(uint32_t ms)
{
    if (_status == CONNECTED) return;
    if (_status == SEARCHING) BLE.stopScan();
    _status = IDLE;
    if (!startScan()) { say(F("ZM-T6: no search, BLE not running")); return; }
    _status = SEARCHING;
    _searchStart = millis();
    _searchMs = ms;
    say(F("ZM-T6: searching"));
}

bool ZMT6Gamepad::connect()
{
    if (_status == CONNECTED) return true;
    if (_status == SEARCHING) { BLE.stopScan(); _status = IDLE; }
    if (!_haveFound) { search(); return false; }
    return doConnect(_found);
}

void ZMT6Gamepad::disconnect()
{
    if (_status == SEARCHING) { BLE.stopScan(); _status = IDLE; return; }
    if (_status != CONNECTED) return;
    _manualDisconnect = true;
    _pad.disconnect();
}

// GAP Appearance from the advertisement + scan response (AD type 0x19, 16 bit little endian);
// -1 when the device does not send it. (BLEDevice::appearance() reads it over GATT: connected only.)
int ZMT6Gamepad::advAppearance(BLEDevice &p)
{
    uint8_t d[62];
    int n = p.advertisementData(d, sizeof d);
    for (int i = 0; i < n;) {
        uint8_t len = d[i];
        if (!len || i + len >= n) break;         // end, or a cut-off structure (bytes i .. i+len)
        if (d[i + 1] == 0x19 && len >= 3) return d[i + 2] | (d[i + 3] << 8);
        i += len + 1;
    }
    return -1;
}

static bool hasHid(BLEDevice &p)
{
    for (int k = 0; k < p.advertisedServiceUuidCount(); k++) {
        char u[37];
        copyStr(u, sizeof u, p.advertisedServiceUuid(k));
        if (!strcmp(u, "1812")) return true;
    }
    return false;
}

// a gamepad (user 2026-12-23): HID service 0x1812 and GAP Appearance 0x03C3 (joystick, sent by the
// ZM-T6) or 0x03C4 (gamepad). The name is not checked. Keyboards (0x03C1), mice (0x03C2) and HID
// devices without an Appearance are not taken.
bool ZMT6Gamepad::isPad(BLEDevice &p)
{
    if (!hasHid(p)) return false;
    int a = advAppearance(p);
    return a == APPEARANCE_JOYSTICK || a == APPEARANCE_GAMEPAD;
}

// the HID report characteristic with report ID 4 (report reference descriptor 2908: ID, type)
bool ZMT6Gamepad::findReport()
{
    BLEService hid = _pad.service("1812");
    if (!hid) return false;
    for (int c = 0; c < hid.characteristicCount(); c++) {
        BLECharacteristic ch = hid.characteristic(c);
        char u[37];
        copyStr(u, sizeof u, ch.uuid());
        if (strcmp(u, "2a4d") || !ch.canSubscribe()) continue;
        BLEDescriptor ref = ch.descriptor("2908");
        if (ref && ref.read() && ref.valueLength() >= 2 && ref.value()[0] == REPORT_ID) {
            _report = ch;
            return true;
        }
    }
    return false;
}

// restart the BLE stack: clears what ArduinoBLE kept of an old or half-made link (a re-connect to
// the same gamepad failed without it). All device / characteristic objects are invalid afterwards.
void ZMT6Gamepad::resetStack()
{
    say(F("ZM-T6: BLE stack reset"));
    _report = BLECharacteristic();
    _pad = BLEDevice();
    _found = BLEDevice();
    _haveFound = false;
    BLE.end();
    _bleUp = false;
    _status = IDLE;
    delay(100);
    startStack();                      // retried; when it still fails, the next search tries again
}

bool ZMT6Gamepad::doConnect(BLEDevice &p)
{
    say(F("ZM-T6: found, connecting"));
    _status = IDLE;
    if (!p.connect()) { say(F("ZM-T6: connect failed")); resetStack(); return false; }
    if (!p.discoverAttributes()) {
        say(F("ZM-T6: attribute discovery failed"));
        p.disconnect();
        resetStack();
        return false;
    }
    _pad = p;
    if (!findReport()) {
        say(F("ZM-T6: HID report ID 4 not found"));
        _pad.disconnect();
        resetStack();
        return false;
    }
    _report.subscribe();               // may report a failure on some HID devices, yet notify
    _manualDisconnect = false;
    _status = CONNECTED;
    say(F("ZM-T6: connected"));
    return true;
}

static bool hit(const Map &m, const uint8_t *v, int n)
{
    if (m.kind == NONE || m.byte >= n) return false;
    uint8_t x = v[m.byte];
    switch (m.kind) {
        case BIT:     return x & m.mask;
        case HAT:     return x < 8 && (m.mask & (1u << x));
        case AXIS_LO: return x < m.mask;
        case AXIS_HI: return x > m.mask;
    }
    return false;
}

void ZMT6Gamepad::decode(const uint8_t *v, int n)
{
    if (n < 9) return;
    _st.rawLen = n > (int)sizeof _st.raw ? sizeof _st.raw : n;
    memcpy(_st.raw, v, _st.rawLen);
    _st.lx = v[0]; _st.ly = v[1]; _st.rx = v[2]; _st.ry = v[3]; _st.hat = v[4];
    _st.l2 = v[8]; _st.r2 = v[7];
    uint32_t b = 0;
    for (uint8_t i = 0; i < NBUTTONS; i++)
        if (hit(_map[i], v, n)) b |= 1UL << i;
    _edgeDown |= b & ~_st.buttons;
    _edgeUp |= ~b & _st.buttons;
    _st.buttons = b;
    _new = true;
}

bool ZMT6Gamepad::update()
{
    _down = _edgeDown; _up = _edgeUp;
    _edgeDown = _edgeUp = 0;
    bool r = _new;
    _new = false;
    return r;
}

void ZMT6Gamepad::printInfo(Stream &s)
{
    static const char *const ST[] = { "idle (not connected)", "searching", "connected" };
    char b[96];
    snprintf(b, sizeof b, "gamepad: %s, BLE stack %s", ST[_status < 3 ? _status : 0],
             _bleUp ? "running" : "NOT running");
    s.println(b);
    BLEDevice *d = _status == CONNECTED ? &_pad : (_haveFound ? &_found : nullptr);
    if (d) {
        char a[24], n[24];
        copyStr(a, sizeof a, d->address());
        if (d->hasLocalName()) copyStr(n, sizeof n, d->localName()); else strcpy(n, "-");
        snprintf(b, sizeof b, "  %s: address %s, name %s, RSSI %d dBm",
                 _status == CONNECTED ? "connected to" : "seen last", a, n, d->rssi());
        s.println(b);
    }
    if (_status != CONNECTED) return;
    snprintf(b, sizeof b, "  LX %3u LY %3u  RX %3u RY %3u  L2 %3u R2 %3u  hat %02X",
             _st.lx, _st.ly, _st.rx, _st.ry, _st.l2, _st.r2, _st.hat);
    s.println(b);
    s.print(F("  pressed:"));
    bool any = false;
    for (uint8_t i = 0; i < NBUTTONS; i++)
        if (_st.buttons & (1UL << i)) { s.print(' '); s.print(NAMES[i]); any = true; }
    s.println(any ? "" : " none");
    s.print(F("  raw report:"));
    for (uint8_t i = 0; i < _st.rawLen; i++) { snprintf(b, sizeof b, " %02X", _st.raw[i]); s.print(b); }
    s.println(_st.rawLen ? "" : " none yet");
}

void ZMT6Gamepad::scanList(Stream &s, uint32_t ms)
{
    if (_status == SEARCHING) { BLE.stopScan(); _status = IDLE; }
    static char seen[24][18];                  // addresses already listed
    uint8_t n = 0;
    char b[128];
    snprintf(b, sizeof b, "BLE scan %lu s ... (HID = service 1812, app = GAP Appearance, 03C3 joystick / 03C4 gamepad)", (unsigned long)(ms / 1000));
    s.println(b);
    if (!startScan()) { s.println(F("BLE scan: BLE stack not running, no scan")); return; }
    uint32_t t0 = millis();
    while (millis() - t0 < ms) {
        BLE.poll();
        BLEDevice p = BLE.available();
        if (!p) continue;
        char a[18];
        copyStr(a, sizeof a, p.address());
        bool dup = false;
        for (uint8_t i = 0; i < n && !dup; i++) dup = !strcmp(seen[i], a);
        if (dup) continue;
        if (n < 24) strcpy(seen[n++], a);
        char nm[24];
        if (p.hasLocalName()) copyStr(nm, sizeof nm, p.localName()); else strcpy(nm, "-");
        char ap[10];
        int app = advAppearance(p);
        if (app < 0) strcpy(ap, "app -   "); else snprintf(ap, sizeof ap, "app %04X", app);
        snprintf(b, sizeof b, "  %s  %4d dBm  %-20s %s %s%s", a, p.rssi(), nm, hasHid(p) ? "HID" : "-  ", ap,
                 isPad(p) ? "  <- gamepad" : "");
        s.println(b);
    }
    BLE.stopScan();
    snprintf(b, sizeof b, "BLE scan done: %u device(s)", n);
    s.println(b);
}

void ZMT6Gamepad::poll()
{
    if (!_bleUp) return;               // stack not running: the next search() starts it again
    BLE.poll();
    switch (_status) {
        case IDLE:
            break;

        case SEARCHING: {
            BLEDevice p = BLE.available();
            if (p && isPad(p)) {
                BLE.stopScan();
                _found = p;
                _haveFound = true;
                if (!doConnect(p)) say(F("ZM-T6: not connected (connect() = try again, search() = search)"));
            } else if (millis() - _searchStart >= _searchMs) {
                BLE.stopScan();
                _status = IDLE;
                say(F("ZM-T6: not found (gamepad on? new gamepad: X + HOME pairing mode, then search)"));
            }
            break;
        }

        case CONNECTED:
            if (!_pad.connected()) {
                _status = IDLE;
                uint32_t held = _st.buttons;   // release all buttons
                _st.buttons = 0;
                _edgeUp |= held;
                _new = true;
                say(F("ZM-T6: connection lost"));
                resetStack();                  // also after disconnect(): a later connect starts clean
                if (_manualDisconnect) _manualDisconnect = false;
                else search();                 // search again by itself
                break;
            }
            if (_report.valueUpdated()) decode(_report.value(), _report.valueLength());
            break;
    }
}
