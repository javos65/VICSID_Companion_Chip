/*********************************************
 * 2026 - by Jay Fox
 * Created with Claude MCP for Lattice XO4 and Arduino MKR
 * resources : https://github.com/javos65/XO4_Companion_Archive
 ********************************************/

// NINA_Version.ino - MKR WiFi 1010: reads the firmware version of the NINA-W102 module over its SPI
// link (command 0x37 GET_FW_VERSION, as WiFiNINA does) and prints it once a second.
// ArduinoBLE needs NINA firmware 3.0.0 or higher. The XO4 is not used.
// Library: Arduino_SpiNINA (low-level NINA SPI driver, already installed).
#include <Arduino_SpiNINA.h>

const uint8_t GET_FW_VERSION_CMD = 0x37;

static bool readVersion(char *buf, uint8_t size)
{
    uint8_t len = 0;
    memset(buf, 0, size);
    WAIT_FOR_SLAVE_SELECT();
    SpiDrv::sendCmd(GET_FW_VERSION_CMD, 0);
    SpiDrv::spiSlaveDeselect();
    SpiDrv::waitForSlaveReady();
    SpiDrv::spiSlaveSelect();
    bool ok = SpiDrv::waitResponseCmd(GET_FW_VERSION_CMD, 1, (uint8_t *)buf, &len);
    SpiDrv::spiSlaveDeselect();
    if (len >= size) len = size - 1;
    buf[len] = 0;
    return ok && len > 0;
}

void setup()
{
    Serial.begin(115200);
    uint32_t t = millis();
    while (!Serial && millis() - t < 3000) {}
    SpiDrv::begin();                              // resets the NINA module and starts its SPI link
    delay(500);
}

void loop()
{
    char v[16];
    if (readVersion(v, sizeof(v))) {
        Serial.print(F("NINA firmware "));
        Serial.print(v);
        Serial.println(v[0] >= '3' ? F("  (OK for ArduinoBLE)") : F("  (too old: ArduinoBLE needs 3.0.0 or higher)"));
    } else {
        Serial.println(F("no answer from the NINA module"));
    }
    delay(1000);
}
