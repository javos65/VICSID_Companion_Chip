/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

// ZMT6Gamepad.cpp - ZMT6_Blue32 library: ZM-T6 gamepad through Bluepad32 on the NINA-W10 module.
#include "ZMT6Gamepad.h"
#include <string.h>

using namespace zmt6;

static const char *const NAMES[NBUTTONS] = {
    "A", "B", "X", "Y", "L1", "R1", "L2", "R2", "SELECT", "START", "HOME", "L3", "R3",
    "UP", "DOWN", "LEFT", "RIGHT"
};

ZMT6Gamepad *ZMT6Gamepad::_self = nullptr;
static bool manualOff = false;                // disconnect() called: no reconnect until search()

const char *ZMT6Gamepad::name(Button b) { return b < NBUTTONS ? NAMES[b] : "?"; }

void ZMT6Gamepad::say(const __FlashStringHelper *m) { if (_log) _log->println(m); }

Status ZMT6Gamepad::status() const
{
    if (_pad) return CONNECTED;
    return _searching ? SEARCHING : IDLE;
}

bool ZMT6Gamepad::begin(bool autoConnect)
{
    _self = this;
    _up32 = strstr(BP32.firmwareVersion(), "Bluepad32") != nullptr;
    if (!_up32) { say(F("gamepad: NINA does not run the Bluepad32 firmware")); return false; }
    BP32.setup(&ZMT6Gamepad::onConnect, &ZMT6Gamepad::onDisconnect);
    if (autoConnect) search();
    else setSearch(false);
    return true;
}

void ZMT6Gamepad::setSearch(bool on)
{
    BP32.enableNewBluetoothConnections(on);
    _searching = on;
    if (on) _searchStart = millis();
}

void ZMT6Gamepad::search(uint32_t ms)
{
    if (!_up32) return;
    manualOff = false;
    _searchMs = ms;
    if (_pad) return;                         // connected: nothing to search
    setSearch(true);
    say(F("gamepad: searching (new gamepad: pairing mode, X + HOME)"));
}

bool ZMT6Gamepad::connect()
{
    search();
    return connected();
}

void ZMT6Gamepad::disconnect()
{
    manualOff = true;
    if (_searching) setSearch(false);
    if (_pad) _pad->disconnect();             // onDisconnect follows in a later BP32.update()
}

void ZMT6Gamepad::forget()
{
    if (_up32) BP32.forgetBluetoothKeys();
    say(F("gamepad: paired gamepads forgotten"));
}

void ZMT6Gamepad::onConnect(ControllerPtr c)
{
    ZMT6Gamepad *g = _self;
    if (!g) return;
    if (g->_pad || (manualOff && !g->_searching)) { c->disconnect(); return; }   // one gamepad; none after disconnect()
    g->_pad = c;
    if (g->_searching) g->setSearch(false);
    g->say(F("gamepad: connected"));
}

void ZMT6Gamepad::onDisconnect(ControllerPtr c)
{
    ZMT6Gamepad *g = _self;
    if (!g || g->_pad != c) return;
    g->_pad = nullptr;
    // release everything that was held, so justReleased() sees it
    g->_edgeUp |= g->_st.buttons;
    g->_st = { 128, 128, 128, 128, 0, 0, 0xFF, 0 };
    g->_new = true;
    if (manualOff) { g->say(F("gamepad: disconnected")); return; }
    g->say(F("gamepad: connection lost"));
    g->_searchMs = SEARCH_MS;
    g->setSearch(true);                       // a paired ZM-T6 also reconnects by itself
}

static uint8_t axis8(int32_t v)               // -512..511 -> 0..255, 128 = centre
{
    v = (v + 512) >> 2;
    return v < 0 ? 0 : (v > 255 ? 255 : (uint8_t)v);
}

static uint8_t trig8(int32_t v)               // 0..1023 -> 0..255
{
    v >>= 2;
    return v < 0 ? 0 : (v > 255 ? 255 : (uint8_t)v);
}

void ZMT6Gamepad::decode()
{
    ControllerPtr c = _pad;
    if (!c->isConnected() || !c->isGamepad()) return;
    uint16_t bt = c->buttons();
    uint16_t misc = c->miscButtons();
    uint8_t dp = c->dpad();

    uint32_t b = bt & 0xFF;                   // A B X Y L1 R1 L2 R2 = Bluepad32 bits 0..7
    if (bt & Controller::BUTTON_THUMB_L) b |= 1UL << L3;
    if (bt & Controller::BUTTON_THUMB_R) b |= 1UL << R3;
    if (misc & Controller::MISC_BUTTON_BACK) b |= 1UL << SELECT;
    if (misc & Controller::MISC_BUTTON_HOME) b |= 1UL << START;
    if (misc & Controller::MISC_BUTTON_SYSTEM) b |= 1UL << HOME;
    if (dp & Controller::DPAD_UP) b |= 1UL << UP;
    if (dp & Controller::DPAD_DOWN) b |= 1UL << DOWN;
    if (dp & Controller::DPAD_LEFT) b |= 1UL << LEFT;
    if (dp & Controller::DPAD_RIGHT) b |= 1UL << RIGHT;

    // D-pad as hat value: 0 up, 1 up-right, 2 right ... 7 up-left, 0xFF released
    static const uint8_t HAT[16] = {      // index: bit0 up, bit1 down, bit2 right, bit3 left
        0xFF, 0, 4, 0xFF, 2, 1, 3, 0xFF, 6, 7, 5, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };

    State n = { axis8(c->axisX()), axis8(c->axisY()), axis8(c->axisRX()), axis8(c->axisRY()),
                trig8(c->brake()), trig8(c->throttle()), HAT[dp & 0x0F], b };
    uint32_t changed = n.buttons ^ _st.buttons;
    _edgeDown |= changed & n.buttons;
    _edgeUp |= changed & ~n.buttons;
    if (memcmp(&n, &_st, sizeof n) != 0) _new = true;
    _st = n;
}

void ZMT6Gamepad::poll()
{
    if (!_up32) return;
    BP32.update();                            // runs onConnect / onDisconnect
    if (_pad) decode();
    if (_searching && !_pad && millis() - _searchStart >= _searchMs) {
        setSearch(false);
        say(F("gamepad: not found (search again: pairing mode X + HOME, then search)"));
    }
}

bool ZMT6Gamepad::update()
{
    _down = _edgeDown;
    _upEdge = _edgeUp;
    _edgeDown = _edgeUp = 0;
    bool r = _new;
    _new = false;
    return r;
}

void ZMT6Gamepad::printInfo(Stream &s)
{
    char b[96];
    s.print(F("gamepad driver ZMT6_Blue32, NINA firmware: "));
    s.println(BP32.firmwareVersion());
    static const char *const ST[] = { "idle", "searching", "connected" };
    s.print(F("  status: "));
    s.println(ST[status()]);
    if (_pad) {
        ControllerProperties p = _pad->getProperties();
        snprintf(b, sizeof b, "  gamepad %02x:%02x:%02x:%02x:%02x:%02x  VID/PID %04x:%04x",
                 p.btaddr[0], p.btaddr[1], p.btaddr[2], p.btaddr[3], p.btaddr[4], p.btaddr[5],
                 p.vendor_id, p.product_id);
        s.println(b);
    }
    snprintf(b, sizeof b, "  sticks L %3u %3u  R %3u %3u  triggers %3u %3u  hat %02X",
             _st.lx, _st.ly, _st.rx, _st.ry, _st.l2, _st.r2, _st.hat);
    s.println(b);
    s.print(F("  buttons:"));
    bool any = false;
    for (uint8_t i = 0; i < NBUTTONS; i++)
        if (_st.buttons & (1UL << i)) { s.print(' '); s.print(NAMES[i]); any = true; }
    s.println(any ? "" : " none");
}

void ZMT6Gamepad::scanList(Stream &s, uint32_t ms)
{
    if (!_up32) { s.println(F("Bluepad32 firmware not running")); return; }
    if (_pad) { s.println(F("a gamepad is connected (Bluepad32 has no scan list)")); printInfo(s); return; }
    s.print(F("searching "));
    s.print(ms / 1000);
    s.println(F(" s (Bluepad32 has no scan list; put the gamepad in pairing mode, X + HOME) ..."));
    search(ms);
    while (status() == SEARCHING) poll();
    if (_pad) printInfo(s);
    else s.println(F("no gamepad connected"));
}
