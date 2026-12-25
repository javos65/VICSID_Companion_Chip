/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

// SID_Play.ino - Nano 33 BLE: plays converted .sid tunes over SPI on the MachXO4 Companion SID 6581.
// Port of mkr1000/SID_Play (only the pins, the SPI clock and the start-up message differ; "MKR" below
// means the host board). Wiring: see XO4Sid.h (D4 CS, 8 MHz SPI).
//
// Each tune is a register-write stream made by mkr1000\scripts\sid2loop.py
// (same format as the planned sidplayer loop RAM):
//   00-18 reg,val  write SID register | 80+n end of frame, wait n more frames
//   7E jump to loop offset            | 7F end of song
// The MKR runs the frame timer and sends every write with XO4Sid (SPI target 1, opcode 0x12).
// Sound only: the VIC is not touched, except $D03B AUDCTL for the Haas effect (through XO4Sid).
//
// Serial (115200) keys:  t next tune, n next song, p previous song, Enter/space replay,
//                        s stop, a play all songs of the tune, l list,
//                        h Haas effect on HDMI audio on/off (design 0x2C and later; 1 ms, right ear)
#include <SPI.h>
#include <XO4Sid.h>
#include "sr64_a.h"
#include "sr64_b.h"
#include "sr64_c.h"

struct Tune { const char *name, *author; const SidSong *songs; uint8_t count, start; };
static const Tune TUNES[] = {
  { SR64_A_NAME, SR64_A_AUTHOR, SR64_A_SONGS, SR64_A_COUNT, SR64_A_START },
  { SR64_B_NAME, SR64_B_AUTHOR, SR64_B_SONGS, SR64_B_COUNT, SR64_B_START },
  { SR64_C_NAME, SR64_C_AUTHOR, SR64_C_SONGS, SR64_C_COUNT, SR64_C_START },
};
static const uint8_t NTUNES = sizeof(TUNES) / sizeof(TUNES[0]);

XO4Sid snd(4, 8000000UL);          // CS D4, 8 MHz

static uint8_t  tune = 0;
static int8_t   cur = -1;          // song index in the current tune
static bool     playing = false, playAll = false;
static uint16_t pos;
static uint16_t waitFr;
static uint32_t periodUs, nextUs, startMs, endMs, frames, writes;

static const SidSong &song() { return TUNES[tune].songs[cur]; }

static void stopSound() { snd.reset(); playing = false; }

static void startSong(int8_t i) {
  uint8_t n = TUNES[tune].count;
  cur = (i + n) % n;
  snd.reset();
  pos = 0; waitFr = 0; frames = 0; writes = 0;
  periodUs = 100000000UL / song().hz_x100;
  nextUs = micros();
  startMs = millis();
  endMs = 0;
  playing = true;
  Serial.print(F("Playing ")); Serial.print(TUNES[tune].name);
  Serial.print(F(" song ")); Serial.print(song().number);
  Serial.print(F(" (")); Serial.print(song().len); Serial.print(F(" bytes, "));
  Serial.print(song().hz_x100 / 100.0f, 2); Serial.print(F(" Hz frames"));
  Serial.println(song().loop >= 0 ? F(", loops)") : F(")"));
}

// one frame of the stream
static void tick() {
  frames++;
  if (waitFr) { waitFr--; return; }
  const SidSong &s = song();
  for (;;) {
    if (pos >= s.len) { playing = false; break; }
    uint8_t b = s.data[pos++];
    if (b <= 0x18) { snd.write(b, s.data[pos++]); writes++; }
    else if (b >= 0x80) { waitFr = b & 0x7F; return; }
    else if (b == 0x7E && s.loop >= 0) {
      pos = s.loop;
      Serial.print(F("  loop at ")); Serial.print((millis() - startMs) / 1000.0f, 1); Serial.println(F(" s"));
      if (playAll) { playing = false; break; }    // play all: go to the next song after one pass
    }
    else { playing = false; break; }               // 0x7F end of song
  }
  Serial.print(F("  end: ")); Serial.print((millis() - startMs) / 1000.0f, 2);
  Serial.print(F(" s, ")); Serial.print(frames); Serial.print(F(" frames, "));
  Serial.print(writes); Serial.println(F(" SPI writes"));
  endMs = millis();
}

static void list() {
  const Tune &t = TUNES[tune];
  Serial.print(F("\nTune ")); Serial.print(tune + 1); Serial.print(F("/")); Serial.print(NTUNES);
  Serial.print(F(": ")); Serial.print(t.name); Serial.print(F(" / ")); Serial.println(t.author);
  for (uint8_t i = 0; i < t.count; i++) {
    Serial.print(F("  song ")); Serial.print(t.songs[i].number); Serial.print(F(": "));
    Serial.print(t.songs[i].len); Serial.println(t.songs[i].loop >= 0 ? F(" bytes, loops") : F(" bytes"));
  }
  Serial.println(F("Keys: t next tune, n next song, p previous, Enter/space replay, s stop, a play all, l list, h Haas"));
}

static bool haasOk = false;        // design has $D03B (0x2C and later)

static void haasToggle() {
  if (!haasOk) { Serial.println(F("Haas: needs design version 0x2C or later")); return; }
  snd.haasOn(!snd.haasIsOn());
  Serial.print(F("Haas ")); Serial.print(snd.haasIsOn() ? F("on, ") : F("off, "));
  Serial.print(snd.haasLeft() ? F("left") : F("right")); Serial.print(F(" ear delayed "));
  Serial.print(snd.haasSteps() / 6.0f, 2); Serial.println(F(" ms"));
}

static void selectTune(uint8_t t) {
  tune = t % NTUNES;
  playAll = false;
  list();
  startSong(TUNES[tune].start - 1);
}

void setup() {
  Serial.begin(115200);
  snd.begin();
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 2000) {}
  uint8_t v = snd.version();
  Serial.print(F("\nNano 33 BLE + XO4 Companion - SID_Play, design version 0x")); Serial.println(v, HEX);
  haasOk = (v >= sid::HAAS_VERSION);
  if (haasOk) snd.haas(false, sid::HAAS_DEFAULT, false);   // known state: off, 1 ms, right ear
  selectTune(0);
}

void loop() {
  if (playing && (int32_t)(micros() - nextUs) >= 0) {
    nextUs += periodUs;
    tick();
  }
  // after a song: keep the release for 0.5 s, then silence (speaker fade), then next in play-all
  if (!playing && cur >= 0 && endMs && millis() - endMs > 500) {
    if (playAll) {
      if (millis() - endMs > 1000) startSong(cur + 1);
    } else {
      snd.reset();
      endMs = 0;
    }
  }
  if (Serial.available()) {
    char c = Serial.read();
    switch (c) {
      case 't': selectTune(tune + 1); break;
      case 'n': playAll = false; startSong(cur + 1); break;
      case 'p': playAll = false; startSong(cur - 1); break;
      case '\r': case ' ': playAll = false; startSong(cur); break;
      case 's': playAll = false; endMs = 0; stopSound(); Serial.println(F("stopped")); break;
      case 'a': playAll = true; Serial.println(F("play all")); startSong(0); break;
      case 'l': list(); break;
      case 'h': haasToggle(); break;
    }
  }
}
