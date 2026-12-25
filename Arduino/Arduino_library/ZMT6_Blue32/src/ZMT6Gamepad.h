/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

// ZMT6Gamepad.h - ZMT6_Blue32 library: driver for the ZM-T6 Bluetooth gamepad on boards with a
// NINA-W10 module (MKR WiFi 1010, Nano 33 IoT) that runs the Bluepad32 for NINA firmware (tested:
// 4.0.3; 4.2.0 pairs but reports no gamepad with host library 1.3.5).
//
// Same API and button names as the ZMT6Gamepad_nRF52840 library (Nano 33 BLE, ArduinoBLE), so a
// sketch such as RAMio_Game uses `#include <ZMT6Gamepad.h>` and `ZMT6Gamepad pad;` unchanged.
//
// Bluepad32 on the NINA module does the Bluetooth connection and the HID decoding itself; this
// driver reads the decoded gamepad over SPI (library "Bluepad32 for NINA-W10 boards") and maps it
// onto zmt6::State and the 17 zmt6 buttons:
//   A B X Y L1 R1 L2 R2      Bluepad32 buttons() bits 0..7
//   L3 R3                    buttons() bits 8, 9 (thumb L / R)
//   HOME SELECT START        miscButtons() SYSTEM, BACK, HOME
//   UP DOWN LEFT RIGHT       dpad()
//   sticks                   axisX/Y/RX/RY (-512..511) -> 0..255, 128 = centre
//   triggers l2, r2          brake / throttle (0..1023) -> 0..255
//
// Searching = Bluepad32 discovery mode (new gamepads may pair; pairing mode on the ZM-T6: X + HOME).
// A gamepad that paired before reconnects by itself, also while not searching. There is no list of
// seen devices (Bluepad32 has no scan API): scanList() searches and reports what connects.
// WiFi and ArduinoBLE do not work with the Bluepad32 firmware.
#pragma once
#include <Arduino.h>
#include <Bluepad32.h>

namespace zmt6 {

enum Button : uint8_t {
    A, B, X, Y, L1, R1, L2, R2, SELECT, START, HOME, L3, R3, UP, DOWN, LEFT, RIGHT, NBUTTONS
};

enum Status : uint8_t { IDLE, SEARCHING, CONNECTED };

struct State {
    uint8_t lx, ly, rx, ry;        // sticks, 0..255, 128 = centre
    uint8_t l2, r2;                // analog triggers 0..255
    uint8_t hat;                   // D-pad as hat value 0..7 (0 = up, clockwise), 0xFF = released
    uint32_t buttons;              // bit n = Button n pressed
};

} // namespace zmt6

class ZMT6Gamepad {
public:
    static const uint32_t SEARCH_MS = 30000;

    bool begin(bool autoConnect = true);       // BP32.setup(); with autoConnect: first search
    void poll();                               // call every loop()

    void search(uint32_t ms = SEARCH_MS);      // discovery mode for ms; a gamepad that pairs connects
    bool connect();                            // no forced connect in Bluepad32: same as search()
    void disconnect();                         // drops the gamepad, stops searching

    zmt6::Status status() const;
    bool connected() const { return _pad != nullptr; }
    bool bleUp() const { return _up32; }       // the Bluepad32 firmware answered at begin()

    // true when the gamepad state changed since the last call; then justPressed / justReleased give
    // the button edges of all polls in between (none is lost)
    bool update();
    const zmt6::State &state() const { return _st; }
    bool pressed(zmt6::Button b) const { return _st.buttons & (1UL << b); }
    bool justPressed(zmt6::Button b) const { return _down & (1UL << b); }
    bool justReleased(zmt6::Button b) const { return _upEdge & (1UL << b); }
    static const char *name(zmt6::Button b);

    void setLog(Stream *s) { _log = s; }       // status messages (search, connect, lost), or NULL
    void forget();                             // forget all paired gamepads (Bluepad32 keys)

    // diagnostics (blocking, for a debug console)
    void printInfo(Stream &s);                 // firmware, status, address, VID/PID, sticks, buttons
    void scanList(Stream &s, uint32_t ms = 5000);   // search ms and report whether a gamepad connects

private:
    static void onConnect(ControllerPtr c);
    static void onDisconnect(ControllerPtr c);
    static ZMT6Gamepad *_self;
    void say(const __FlashStringHelper *m);
    void decode();
    void setSearch(bool on);

    bool _up32 = false;
    ControllerPtr _pad = nullptr;
    bool _searching = false;
    uint32_t _searchStart = 0, _searchMs = SEARCH_MS;
    zmt6::State _st = { 128, 128, 128, 128, 0, 0, 0xFF, 0 };
    uint32_t _edgeDown = 0, _edgeUp = 0;       // collected since the last update()
    uint32_t _down = 0, _upEdge = 0;           // edges returned by the last update()
    bool _new = false;
    bool _event = false;                       // connect / disconnect seen in a callback
    Stream *_log = nullptr;
};
