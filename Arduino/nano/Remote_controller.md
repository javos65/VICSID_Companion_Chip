# ZM-T6 remote control with the Nano 33 BLE

Report, 2026-12-23. Status: the ZM-T6 is found over BLE (BLE_Scan), and BLE_Remote connects to it and receives its reports without pairing. The ZMT6Gamepad driver (nano/BLE_Gamepad) connects by itself; all 16 buttons that the gamepad sends are confirmed with its learn mode (HOME sends nothing).

## 1. Summary

- **What the ZM-T6 is.** It is a wireless gamepad with a built-in phone holder, not a TV-type remote. It connects to Android, iOS, PCs and consoles, over Bluetooth and over USB.
- **Main risk.** The Nano 33 BLE can only talk to Bluetooth **Low Energy** devices. Its radio (nRF52840) has no classic Bluetooth (BR/EDR).
  - Many low-cost gamepads use classic Bluetooth HID in their Android mode.
  - The sources found do not say whether any ZM-T6 mode uses BLE. They state only "Bluetooth 4.0", and both classic and BLE fit that.
- **First step.** Find out whether the ZM-T6 advertises as a BLE HID device ("HID over GATT", service UUID `0x1812`) in any of its modes. Section 4 describes a scan test for this. If no mode advertises `0x1812`, the Nano 33 BLE cannot use the ZM-T6 directly.
- **If it does advertise `0x1812`:** the Nano can connect as BLE **central** with the ArduinoBLE library and receive the button reports as notifications. The flow has been shown by others on similar Arduino boards, but not on the Nano 33 BLE (see section 5).

## 1a. Test result 2026-12-23: the ZM-T6 uses BLE

BLE_Scan on the Nano 33 BLE, with the ZM-T6 in pairing mode:

```
 1  03:2b:43:43:24:38  rssi  -44  mfr 3831/32B   name "ZM-T6"  uuids: 1812   <<< HID 1812

real test : 
 --  address            rssi  mfr ID/len  name / advertised services
 1  03:2b:43:43:24:38  rssi  -44  mfr 3831/32B   name "ZM-T6"  uuids: 1812   <<< HID 1812
 2  df:4f:ca:3e:8b:61  rssi  -58  mfr 055D/9B    name "LHB-C515FF69"  uuids: -
 3  d5:44:0d:4d:07:1a  rssi  -64  mfr 055D/9B    name "LHB-D2371F75"  uuids: -
 4  fc:f6:c1:38:09:0a  rssi  -66  mfr 05A7/19B   name "S35 090A LE"  uuids: fe07
 5  30:eb:49:0f:fd:ab  rssi  -73  mfr 0006/29B   name "-"  uuids: -
 6  11:13:01:5c:89:e7  rssi  -47  mfr 0006/29B   name "-"  uuids: -
 7  07:45:27:52:f8:8a  rssi  -80  mfr 8EC8/32B   name "-"  uuids: -
 8  53:8d:a2:17:3c:17  rssi  -80  mfr 0075/26B   name "-"  uuids: -
```

- The ZM-T6 advertises as a **BLE HID device**: name "ZM-T6", service `0x1812`, with 32 bytes of manufacturer data.
- So the Nano 33 BLE can connect to it as central (step C).
- **Address:** `03:2b:43:43:24:38`. The first byte `0x03` has its two top bits at `00`, which marks a "non-resolvable private" random address. It may change with each pairing or power-on, so the sketch should find the gamepad by its name "ZM-T6" or by service `1812`, not by its address.
- **Other devices in the scan:** `11:13:01:5c:89:e7` has company ID `0006` (Microsoft), so it is a Windows PC nearby, not the gamepad.

## 1b. Test result 2026-12-23: BLE_Remote connects and receives reports (X + HOME mode)

- **Connection:** the connection works **without pairing or bonding**. Discovering the services took 1.5 s, and all 6 subscriptions were accepted.
- **Device information:** manufacturer "ShanWan BM-769", firmware "1.00.00:1.00.00", PnP ID `01 49 19 02 04 00 00`, HID information `11 01 00 01`. The appearance is 0x03C3, which is the Bluetooth code for a gamepad. Protocol mode is `01` (report protocol).
- **Report map (`2a4b`):** readable, but it returned no value. It needs a long (blob) read, which the sketch does not do yet.
- **Services:** `1800`, `1801`, `180a`, `1812` (HID), and the vendor services `ffff`, `91680001-…` and `95990001-…`.
  - HID report ID 3 is an input of 2 bytes, probably consumer control. It sent no report in this test.
  - HID report ID 4 is an input of 10 bytes and carries the gamepad state.
  - The vendor services sent no notifications.

- **Reconnect:** after a power cycle of the gamepad (HOME only, no X + HOME), it advertises again, and `s` connects at once. No pairing mode is needed after the first time. The Nano stores nothing, because no bond is made.

### Report ID 4 (10 bytes), first reading

These are the first readings. Which physical button is which bit is **not yet confirmed**.

| Byte | At rest | Meaning (from the test) |
|---|---|---|
| 0 | `80` | Left stick X: `00` left … `80` centre … `FF` right |
| 1 | `80` | Left stick Y: `00` up … `80` centre … `FF` down |
| 2 | `80` | Right stick X: `00` … `FF` |
| 3 | `80` | Right stick Y: `00` … `FF` |
| 4 | `FF` | Never changed. Probably the hat switch (D-pad), with `FF` = released. It is not yet clear whether the D-pad was pressed or whether it is mapped onto the left stick. |
| 5 | `00` | Button bits: `01` and `02` were seen |
| 6 | `00` | Button bits: `01`, `02` and `20` were seen. Bits `01` and `02` come with the analog bytes 8 and 7 (the triggers L2 and R2). |
| 7 | `00` | Analog trigger (`00` … `FF`), with bit 6.1 |
| 8 | `00` | Analog trigger (`00` … `FF`), with bit 6.0 |
| 9 | `00` | Never changed |

## 1c. Driver ZMT6Gamepad (nano/BLE_Gamepad), 2026-12-23

`nano/BLE_Gamepad` contains the driver `ZMT6Gamepad.h` / `.cpp` and a test sketch. It builds for the Nano 33 BLE: 330 KB flash, 70 KB RAM. It is not tested on the board yet.

- **Auto connect.** At `begin()` and after a lost connection, the driver searches for up to 30 s (name "ZM-T6" or service `1812`) and connects as soon as it finds the gamepad.
- **Optional pairing mode.** If the gamepad is not found, `search()` starts a new search, for example after X + HOME. `connect()` forces a connect to the gamepad seen last. No BLE bonding is done; the ZM-T6 does not need it.
- **Keys.** The key set is the same as on the TERIOS T6 (stated by the user). The driver decodes 17 named buttons: A B X Y L1 R1 L2 R2 SELECT START HOME L3 R3 UP DOWN LEFT RIGHT. It also gives the two sticks and the two analog triggers.
  - API: `pressed()`, `justPressed()`, `justReleased()`, `state()`.
  - The default mapping table is the usual Android HID gamepad layout. It matches the bits seen so far (6.0 and 6.1 = L2 and R2 with analog values, 6.5 = L3), but the rest is unconfirmed.
- **Test sketch keys (115200):**

| Key | Action |
|---|---|
| `s` | Search |
| `c` | Connect (forced) |
| `d` | Disconnect |
| `r` | Raw report on / off |
| `m` | Learn mode: asks for each button in turn and prints a mapping table to paste into `ZMT6Gamepad.cpp` (`k` skips a button, `q` stops) |
| `p` | Print the mapping table in use |

### Learn mode result, 2026-12-23 (mode X + HOME)

| Button | Report place | | Button | Report place |
|---|---|---|---|---|
| A | byte 5 bit 0 (`0x01`) | | L2 | byte 6 bit 0 (`0x01`), analog in byte 8 |
| B | byte 5 bit 1 (`0x02`) | | R2 | byte 6 bit 1 (`0x02`), analog in byte 7 |
| X | byte 5 bit 3 (`0x08`) | | SELECT | byte 6 bit 2 (`0x04`) |
| Y | byte 5 bit 4 (`0x10`) | | START | byte 6 bit 3 (`0x08`) |
| L1 | byte 5 bit 6 (`0x40`) | | D-pad | hat in byte 4: 0 = up, clockwise to 7; `FF` = released |
| R1 | byte 5 bit 7 (`0x80`) | | HOME | sends no report (the gamepad uses it for power / mode); not mapped |
| | | | L3, R3 | byte 6 bit 5 (`0x20`) and bit 6 (`0x40`), confirmed in a second learn run |

All confirmed places are equal to the default table in `ZMT6Gamepad.cpp`, so that table stays.

Final test with the driver, 2026-12-23:
- All 16 buttons were shown by name. A diagonal gave `UP` + `RIGHT`, and both sticks moved over the full range 0-255.
- **L2 and R2 send only `00` or `FF`** in this mode, with no values in between. On this gamepad they work as digital buttons.

## 2. What was found online about the ZM-T6

| Item | Finding | Source |
|---|---|---|
| Product type | Multiplatform gamepad with phone holder; Bluetooth and USB modes | Scribd manual description [1] |
| Brand | Sold under the "Terios" name (resale listings name it "TERIOS ZM-T6") | OfferUp listing [2] |
| Supply | Label "DC5V 500mA", "30 mA" (taken from a listing title; not verified) | eBay listing title [3] |
| Bluetooth version | "Bluetooth 4.0" | Terios T6 manual [4] |
| BLE or classic | Not stated | none |

The full ZM-T6 manual was not readable online; only the description on Scribd could be read. The pairing details below come from the manual of the **Terios T6**, which appears to be the same or a close model. Check them against the printed manual or the labels on the gamepad.

### Pairing modes (Terios T6 manual [4])

| Combination (hold 2 s, until the LED flashes) | Mode |
|---|---|
| A + HOME | Android "V3" mode (for the button-mapping app) |
| X + HOME | Android standard mode |
| others (B + HOME, Y + HOME, iOS mode) | In the manual's mode table, which is an image and was not read |

X + HOME is the mode USED


- **LED:** flashes during pairing, stays on when connected, and shows charging status (off when full).
- **Device name:** appears as "TERIOS T6" or similar on the host.
- **Not stated in the manual:** low-battery indication, auto-off time, and reconnect behaviour.
- **Buttons:** 2 analog sticks, D-pad, A/B/X/Y, L1/R1, L2/R2 (analog), SELECT/BACK, START/MENU, HOME (power on/off and mode change).
- **Charging:** micro-USB.

Other gamepads of this kind often use BLE in their iOS mode and classic HID in their Android mode. This is a general pattern, **not** confirmed for the ZM-T6. Test every mode (section 4).

## 3. What the Nano 33 BLE can do

- **Radio:** nRF52840, Bluetooth 5 Low Energy only.
- **Library:** ArduinoBLE, which supports the central role since v1.1.0. Version 2.1.1 was installed on 2026-12-23, together with its dependency Arduino_SpiNINA 0.0.2. Version 2.1.1 has a `BLE.setPairable()` call; whether it works for a central on the Nano 33 BLE is not tested.
- **Role:** the Nano is the **central** (like a phone) and the ZM-T6 is the **peripheral**.
- **Profile:** the gamepad must offer the HID service `0x1812` with these characteristics:

| UUID | Name | Use |
|---|---|---|
| `0x2A4D` | Report | Button/stick data, by notification (one per report type) |
| `0x2A4B` | Report Map | Describes the bytes of each report |
| `0x2A4A` | HID Information | Read only |
| `0x2A4C` | HID Control Point | Write |
| `0x2A4E` | Protocol Mode | `0x01` = report protocol |
| `0x2A22` | Boot Keyboard Input | Notify, optional |
| `0x180F` / `0x2A19` | Battery service / level | Read and notify |

- **Security, an open point.** The HID-over-GATT standard asks for an encrypted (paired) link.
  - The ArduinoBLE example that worked with a BLE TV remote [5] makes no pairing calls, and the remote still sent its notifications.
  - Whether the ZM-T6 sends reports without encryption is unknown.
  - If it insists on pairing, the ArduinoBLE pairing support on the Nano 33 BLE must be checked first, or the Mbed Cordio BLE API used instead.

## 4. How to pair: test procedure

### Step A: find out whether the ZM-T6 uses BLE (no Nano needed)

1. Install Nordic's free "nRF Connect for Mobile" app on a phone. Do not pair the gamepad with the phone.
2. Put the ZM-T6 in a pairing mode (for example X + HOME; the LED flashes fast).
3. Scan in nRF Connect.
   - If the gamepad appears with service `0x1812` (Human Interface Device), that mode uses BLE.
   - If it does not appear at all, that mode is classic Bluetooth.
4. Repeat for every mode: A + HOME, X + HOME, B + HOME, Y + HOME, and the iOS mode. Note which modes show `0x1812` and the advertised name.

### Step B: scan with the Nano (sketch `nano/BLE_Scan`)

1. Upload `nano/BLE_Scan` and open COM36 at 115200 baud.
2. The sketch prints every new device once: address, RSSI, name, manufacturer data length and advertised service UUIDs. HID devices are marked `<<< HID 1812`. Every 30 s it lists the HID devices seen so far.
3. Keys:
   - `l`: list all devices
   - `h`: list HID devices only
   - `c`: clear the table
   - `a`: switch the live output between all devices and HID devices only
4. Put the ZM-T6 in each pairing mode in turn. Check whether any mode is listed with `1812`.

### Step C: connect and explore (sketch `nano/BLE_Remote`)

`nano/BLE_Remote` was written on 2026-12-23. It builds for the Nano 33 BLE: 331 KB flash, 71 KB RAM. It is not tested yet.

Serial keys (115200):

| Key | Action |
|---|---|
| `s` | Search for "ZM-T6" (or service `1812`) for up to 15 s, connect, discover the attributes, list all services and characteristics with their values and HID report IDs, and subscribe to every characteristic that can notify |
| `d` | Disconnect |
| `i` | List the services and characteristics again |
| `a` | Print all reports, or only the reports that changed (default: changed only) |

Each report is printed as `#n S<service> <uuid> id <report ID>  <len> B: <hex bytes>`.

Put the ZM-T6 in pairing mode (X + HOME) before pressing `s`. The sketch does no pairing or bonding. If the gamepad refuses to send reports without it, that will show as missing reports or failed reads.

The sketch follows the "ArduinoBLE HID explorer" [5]:

```cpp
BLE.begin();
BLE.scan(false);                                  // or BLE.scanForUuid("1812")
BLEDevice p = BLE.available();                    // repeat until a device with "1812" is found
BLE.stopScan();
if (p.connect() && p.discoverAttributes()) {      // discovery took about 3 s on other boards [5]
    // for every characteristic with UUID 2A4D: if (c.canSubscribe()) c.subscribe();
    // read 2A4B (report map) once and print it in hex
}
while (p.connected()) {
    // for every subscribed 2A4D: if (c.valueUpdated()) { n = c.readValue(buf, sizeof buf); print hex }
}
```

1. Press each button and move each stick; note the report bytes.
2. Writing these down gives the mapping table (button to bit, stick to byte).
3. Reports from cheap HID devices do not always match their report map. On one remote, a consumer-control report was 3 bytes where 2 were expected, and some `subscribe()` calls reported failure yet still delivered data [5]. Always check the real report lengths.

### Reconnect

On a BLE TV remote tested with ArduinoBLE, the remote had to be put back into pairing mode after every disconnect [5]. The ZM-T6 may behave the same way. If it does, press the mode combination again after each Nano reset.

## 5. How to use it with the VIC / SID sketches

Once the reports are known:

- **No work inside BLE callbacks.** If `setEventHandler()` is used, the handler only copies the report into a fixed `uint8_t` buffer and sets a `volatile bool`. All decoding, SPI to the XO4, and `Serial.print` happen in `loop()`. This is the rule agreed for the Mbed core.
- **No `String`.** Use fixed buffers and `snprintf` only.
- **Polling first.** The simplest start is `BLE.poll()` plus `valueUpdated()` in `loop()`, as in step C. Then there is no callback at all.
- **Possible uses:**
  - D-pad and stick move the walking-figure sprite (VIC_Sprites) instead of serial keys.
  - Buttons trigger the 8 SID loop effects (SID_Loops).
  - START restarts VIC_Animation.
- **Timing.** BLE and SPI both run in `loop()`. Keep the frame code short so `BLE.poll()` runs at least once per frame (16.7 ms at 60 Hz).
- **Resources.** Measured with BLE_Scan: the Mbed BLE stack plus ArduinoBLE 2.1.1 takes about 327 KB of flash (33 %) and 79 KB of RAM (30 %). This is much more than first estimated. Added to a sketch of at most 200 KB (SID_Play), it still fits in the 983 KB of flash.

## 6. Open points

1. Confirm the model and read the printed manual: the mode table, auto-off, and the iOS mode combination.
2. Step A: does any mode advertise BLE service `0x1812`? This decides whether the plan can work.
3. ~~Approval to install the ArduinoBLE library.~~ Done: ArduinoBLE 2.1.1 is installed.
4. Does the ZM-T6 send reports without pairing or encryption?
5. Measure the report format per button.

## Sources

1. Scribd, "Manual Gamepad ZM-T6" (description only): https://www.scribd.com/document/953373685/Manual-Gamepad-ZM-T6
2. OfferUp, "TERIOS ZM-T6 Android wireless controller": https://offerup.com/item/detail/39b08a8d-ef4f-37df-be19-d456afdbd983
3. eBay, "Wireless USB/Bluetooth Controller Zm T6 DC5V 500mA" (title only; the page refuses automated reads): https://www.ebay.com/itm/355360736736
4. manuals.plus, "TERIOS T6 Wireless Mobile Gaming Controller User Manual": https://manuals.plus/asin/B0813ZXZBM
5. ArduinoBLE HID explorer (BLE TV remote and joystick with ArduinoBLE central): https://github.com/controllercustom/BLE_HID_exp and the forum thread https://forum.arduino.cc/t/arduinoble-and-talking-to-hid-devices/1148903
6. Arduino, "Connecting Nano 33 BLE devices over Bluetooth": https://docs.arduino.cc/tutorials/nano-33-ble-sense/ble-device-to-device
