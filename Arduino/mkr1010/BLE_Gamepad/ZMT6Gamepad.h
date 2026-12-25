/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

// ZMT6Gamepad.h - ZMT6Gamepad_nRF52840 library (needs ArduinoBLE; made for the Nano 33 BLE, nRF52840): driver for the ZM-T6 Bluetooth gamepad (ShanWan BM-769) in its
// BLE "Android standard / HID gamepad" mode (X + HOME), using ArduinoBLE as central.
//
//  - auto connect: at begin() and after a lost connection it searches SEARCH_MS (30 s) for the
//    gamepad (HID service 0x1812 and GAP Appearance 0x03C3 joystick or 0x03C4 gamepad; the ZM-T6
//    sends 0x03C3; no keyboards / mice) and connects as soon as it is found
//  - optional pairing: when the gamepad is not found (new gamepad, or it has to be put into
//    pairing mode X + HOME), search() starts a new search; connect() forces a connect to the
//    gamepad seen last. No BLE bonding is done or needed: the ZM-T6 sends its reports without it.
//  - all keys: HID report ID 4 (10 bytes) is decoded into sticks, analog triggers and 17 named
//    buttons (A B X Y L1 R1 L2 R2 SELECT START HOME L3 R3 and the 4 D-pad directions) through a
//    mapping table. The default table is the usual Android HID gamepad layout and matches the
//    bits seen so far; check it with the learn mode of BLE_Gamepad.ino and set a corrected table
//    with setMap() if needed.
//
// Report ID 4: 0 LX, 1 LY, 2 RX, 3 RY (00..FF, 80 = centre), 4 hat (D-pad, FF = released),
//              5 and 6 button bits, 7 and 8 analog triggers, 9 unused.
//
// Mbed rules: no String kept, no BLE callbacks (poll() polls), fixed buffers, no PWM.
// poll() does not block, except connect + attribute discovery: about 1.5 s once per connection.
// After a lost connection and after a failed connect the BLE stack is restarted (BLE.end() +
// BLE.begin(), 2026-12-23): ArduinoBLE kept state of the old link and a re-connect then failed.
// On the Nano 33 BLE BLE.begin() after BLE.end() sometimes fails; then the radio stays off and every
// scan sees 0 devices. So BLE.begin() is retried (STACK_TRIES, longer pauses), the driver knows
// whether the stack runs (bleUp()), and every search / scan first starts a stopped stack again and
// checks that the scan really started (a scan that does not start: one more stack restart).
#pragma once
#include <Arduino.h>
#include <ArduinoBLE.h>

namespace zmt6 {

enum Button : uint8_t {
    A, B, X, Y, L1, R1, L2, R2, SELECT, START, HOME, L3, R3, UP, DOWN, LEFT, RIGHT, NBUTTONS
};

enum Status : uint8_t { IDLE, SEARCHING, CONNECTED };

// how one button is found in the report
enum Kind : uint8_t {
    NONE,      // button not mapped
    BIT,       // report[byte] & mask
    HAT,       // report[byte] is a hat switch 0..7 (0 = up, clockwise); mask = direction bits:
               // bit n set = pressed when the hat value is n
    AXIS_LO,   // report[byte] <  mask (D-pad on a stick: LEFT / UP)
    AXIS_HI    // report[byte] >  mask (D-pad on a stick: RIGHT / DOWN)
};

struct Map { uint8_t kind, byte, mask; };

struct State {
    uint8_t lx, ly, rx, ry;        // sticks, 0..255, 128 = centre
    uint8_t l2, r2;                // analog triggers 0..255
    uint8_t hat;                   // D-pad hat value (0xFF / 0x0F = released)
    uint32_t buttons;              // bit n = Button n pressed
    uint8_t raw[10];
    uint8_t rawLen;
};

extern const Map DEFAULT_MAP[NBUTTONS];

} // namespace zmt6

class ZMT6Gamepad {
public:
    static const uint32_t SEARCH_MS = 30000;

    bool begin(bool autoConnect = true);       // BLE.begin(); with autoConnect: first search
    void poll();                               // call every loop()

    void search(uint32_t ms = SEARCH_MS);      // search (again); connects when found
    bool connect();                            // forced connect to the gamepad seen last
    void disconnect();                         // no automatic reconnect after this

    zmt6::Status status() const { return _status; }
    bool connected() const { return _status == zmt6::CONNECTED; }
    bool bleUp() const { return _bleUp; }      // the BLE stack runs (BLE.begin() succeeded)

    // true when reports came in since the last call; then justPressed / justReleased give the
    // button edges of all those reports (none is lost when several came in between)
    bool update();
    const zmt6::State &state() const { return _st; }
    bool pressed(zmt6::Button b) const { return _st.buttons & (1UL << b); }
    bool justPressed(zmt6::Button b) const { return _down & (1UL << b); }
    bool justReleased(zmt6::Button b) const { return _up & (1UL << b); }
    static const char *name(zmt6::Button b);

    void setMap(const zmt6::Map *m) { _map = m; }
    const zmt6::Map *map() const { return _map; }
    void setLog(Stream *s) { _log = s; }       // status messages (search, connect, lost), or NULL

    // diagnostics (blocking, for a debug console)
    void printInfo(Stream &s);                 // status, address, name, RSSI, sticks, buttons, raw report
    void scanList(Stream &s, uint32_t ms = 5000);   // list all BLE devices seen in ms (stops a search;
                                               // a connected gamepad stays connected); kept in a list
    void printScan(Stream &s);                 // the list of the last scanList() again
    void clearScan() { _nSeen = 0; }           // empty that list

private:
    struct Seen { char addr[18]; char name[21]; int8_t rssi; int16_t app; bool hid, pad; };
    static const uint8_t MAX_SEEN = 24;
    Seen _seen[MAX_SEEN];
    uint8_t _nSeen = 0;
    static void printSeen(Stream &s, const Seen &d);
    void say(const __FlashStringHelper *m);
    void step(const __FlashStringHelper *m, uint32_t t0);   // connect step with time since t0
    bool isPad(BLEDevice &p);
    static int advAppearance(BLEDevice &p);    // GAP Appearance from the advertisement, -1 = none
    static const int APPEARANCE_JOYSTICK = 0x03C3;   // the ZM-T6 sends this one
    static const int APPEARANCE_GAMEPAD = 0x03C4;
    bool doConnect(BLEDevice &p);
    bool findReport();
    void decode(const uint8_t *v, int n);
    void resetStack();                         // BLE.end() + BLE.begin(): after a lost or failed connection
    bool startStack();                         // BLE.begin(), retried STACK_TRIES times; sets _bleUp
    bool stackUp();                            // the stack runs, or is started again now
    bool startScan();                          // BLE.scan(true) on a running stack (one restart if it fails)
    static const uint8_t STACK_TRIES = 4;
    static const uint32_t STACK_RETRY_MS = 30000;   // a stopped stack: next start try after this
    bool _bleUp = false;
    bool _scanned = false;                     // NINA: a scan was started since the last BLE.begin()
    uint32_t _stackTry = 0;                    // millis() of the last start try from stackUp (0: none)

    zmt6::Status _status = zmt6::IDLE;
    BLEDevice _pad, _found;
    bool _haveFound = false;
    BLECharacteristic _report;
    bool _manualDisconnect = false;
    uint32_t _searchStart = 0, _searchMs = SEARCH_MS;
    const zmt6::Map *_map = zmt6::DEFAULT_MAP;
    zmt6::State _st = { 128, 128, 128, 128, 0, 0, 0xFF, 0, { 0 }, 0 };
    uint32_t _edgeDown = 0, _edgeUp = 0;       // collected since the last update()
    uint32_t _down = 0, _up = 0;               // edges returned by the last update()
    bool _new = false;
    Stream *_log = nullptr;
};
