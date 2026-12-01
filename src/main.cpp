/*
   Segway Battery Diagnostics
   by Martin Bogomolni <martinbogo@gmail.com>

   This code is originally copyright 2019, and under the MIT License

   Permission is hereby granted, free of charge, to any person obtaining a copy
   of this software and associated documentation files (the "Software"), to deal
   in the Software without restriction, including without limitation the rights
   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
   copies of the Software, and to permit persons to whom the Software is
   furnished to do so, subject to the following conditions:

   The above copyright notice and this permission notice shall be included in all
   copies or substantial portions of the Software.

   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
   SOFTWARE.
*/

#define VERSION "1.129"

#include <Arduino.h>
#include <Wire.h>
#include <I2C_SoftReset.h>
#include "config.h"

#define HEARTBEAT_LED 13

#if defined(SPI_OLED_DISPLAY)
// Pin 13 is SPI SCLK; undefine heartbeat LED to prevent bus corruption
#undef HEARTBEAT_LED
#endif


#ifdef I2C_LCD_DISPLAY
#include "i2c_lcd.h"
#endif

#ifdef SPI_OLED_DISPLAY
#include "spi_oled.h"
#endif

#ifdef SPI_TFT_DISPLAY
#include "spi_tft.h"
#endif

#ifdef SERIAL_SHELL
#include "serial_shell.h"
#endif

typedef struct {
    unsigned char chk;
    unsigned char msb;
    unsigned char lsb;
    unsigned char sum;
} PACKET;

typedef struct {
    unsigned int chk: 8;
    unsigned int temp: 12;
} TEMP_SENSOR;

typedef struct {
    unsigned int chk: 8;
    unsigned int voltage: 10;
} CGROUP;

typedef struct {
    unsigned char chk: 8;
    unsigned char msb: 8;
    unsigned char lsb: 8;
} DEFPACKET;

char serialnumber[13];
char revision[3];

/*
   Currently known registers

   0x17 0xD7 hold the temperature sensor info in 4 reads
   0x56 0x96 are used for battery group voltage in 23 reads
   0xC6 has the battery revision and serial number in 37 reads
   0x1D has the battery State of Charge as one byte LSB
   0xD4 has the battery amperage drain/charge as signed 16 bits ( divide by 0.128 )

   Currently unidentified registers

   0x6
   0xC 0xCC is unknown but may contain battery status information

*/

unsigned long DisplayRenderMillis = 0;
unsigned long menuMillis = 0;
unsigned long blinkMillis = 0;
unsigned long ledFlashMillis = 0;
const unsigned long ledFlashInterval = 5000;
const unsigned long DisplayRenderInterval = 1000;
const unsigned long DisplayBlinkInterval = 5000;
const unsigned long menuInterval = 200;

TEMP_SENSOR tempsensor[TSENSORS];
CGROUP cgroup[CELLGROUPS];

void autoBatteryDiagnostics();

void displayBootI2CStatus();

void recoverI2CBus();

void resetBatteryData();

static int preResetSda = -1;
static int preResetScl = -1;
static int postResetSda = -1;
static int postResetScl = -1;
#ifdef BMS_WAKEUP_PIN
static bool wakeupActive = true;
#endif

void setup() {
#ifdef BMS_WAKEUP_PIN
    pinMode(BMS_WAKEUP_PIN, OUTPUT);
    digitalWrite(BMS_WAKEUP_PIN, BMS_WAKEUP_ACTIVE_HIGH ? HIGH : LOW);
    wakeupActive = true;
#endif

    // Sample raw SDA/SCL levels before any I2C reset or Wire initialization
    pinMode(SDA, INPUT_PULLUP);
    pinMode(SCL, INPUT_PULLUP);
    delayMicroseconds(10);
    preResetSda = digitalRead(SDA);
    preResetScl = digitalRead(SCL);

    // Reset any stuck I2C slave before initializing the hardware TWI peripheral
    I2CSoftReset(SDA, SCL); // Mega 2560: SDA = pin 20, SCL = pin 21
    pinMode(SDA, INPUT_PULLUP);
    pinMode(SCL, INPUT_PULLUP);
    delayMicroseconds(10);
    postResetSda = digitalRead(SDA);
    postResetScl = digitalRead(SCL);

    // By using the Wire library, the internal pullup resistors are automatically engaged
    Wire.begin(); // join i2c bus (address optional for master)
    Wire.setClock(100000); // Segway BMS requires standard 100kHz I2C
    Wire.setWireTimeout(25000, true); // Prevent Wire calls from hanging on a stuck bus
#ifdef HEARTBEAT_LED
    pinMode(HEARTBEAT_LED,OUTPUT);
#endif

#ifdef SPI_OLED_DISPLAY
    initDisplay();
#endif

#ifdef I2C_LCD_DISPLAY
    initDisplay();
#endif

#ifdef SPI_TFT_DISPLAY
    initDisplay();
#endif

#ifdef SERIAL_SHELL
    Serial.begin(57600); // start serial for output
    unsigned long startWait = millis();
    while (!Serial && (millis() - startWait < 1000));
    delay(100);
    introMessage();
    delay(100);
    showMenu();
#endif

    displayBootI2CStatus();
    delay(2500);
    DisplayRenderMillis = millis();
}

void loop() {
    // timing loop
    unsigned long currentMillis = millis();

#ifdef HEARTBEAT_LED
    if (currentMillis - ledFlashMillis > ledFlashInterval) {
        ledFlashMillis = currentMillis;
        digitalWrite(HEARTBEAT_LED, HIGH);
        delay(10);
        digitalWrite(HEARTBEAT_LED, LOW);
        delay(50);
        digitalWrite(HEARTBEAT_LED, HIGH);
        delay(10);
        digitalWrite(HEARTBEAT_LED, LOW);
    }
#endif

#ifdef SERIAL_SHELL
    if (currentMillis - menuMillis > menuInterval) {
        menuMillis = currentMillis;
        doMenuInput();
    }
#endif

#if defined(SPI_OLED_DISPLAY) || defined(SPI_TFT_DISPLAY) || defined(I2C_LCD_DISPLAY)
    if (currentMillis - DisplayRenderMillis > DisplayRenderInterval) {
        DisplayRenderMillis = currentMillis;
        autoBatteryDiagnostics();
    }
#endif

    if (currentMillis - blinkMillis > DisplayBlinkInterval) {
        blinkMillis = currentMillis;
    }
}

void recoverI2CBus() {
    Wire.end();
    I2CSoftReset(SDA, SCL); // Mega 2560: SDA = pin 20, SCL = pin 21
    pinMode(SDA, INPUT_PULLUP);
    pinMode(SCL, INPUT_PULLUP);
    delayMicroseconds(10);
    Wire.begin();
    Wire.setClock(100000);
    Wire.setWireTimeout(25000, true);
    Wire.clearWireTimeoutFlag();
}

void resetBatteryData() {
    memset(serialnumber, 0, sizeof(serialnumber));
    memset(revision, 0, sizeof(revision));
    memset(tempsensor, 0, sizeof(tempsensor));
    memset(cgroup, 0, sizeof(cgroup));
#ifdef SPI_TFT_DISPLAY
    resetBatteryGrid();
#endif
}

int readPacket(int regval, PACKET &packet, bool verbose = true) {
    memset(&packet, 0, sizeof(packet));
    Wire.clearWireTimeoutFlag();
    Wire.beginTransmission(TYPE);
    Wire.write(regval);
    int result = Wire.endTransmission();
    bool timedOut = Wire.getWireTimeoutFlag();
    if (timedOut) {
        Wire.clearWireTimeoutFlag();
        if (result == 0) {
            result = 5;
        }
    }
    if (result) {
#ifdef SERIAL_SHELL
        if (verbose) {
            Serial.print("I2C ERR: [");
            Serial.print(result, DEC);
            Serial.print("] ");

            switch (result) {
                case 1:
                    Serial.println(F("LONG")); // data too long to fit in xmit buffer
                    break;
                case 2:
                    Serial.println(F("ADDR")); // NACK on transmit of address
                    break;
                case 3:
                    Serial.println(F("DATA")); // NACK on transmit of data
                    break;
                case 4:
                    Serial.println(F("OTHER")); // Other unknown error
                    break;
                case 5:
                    Serial.println(F("TIMEOUT")); // Wire timeout (bus hung/held low)
                    break;
                default:
                    Serial.println(F("UNKNOWN"));
                    break;
            }
        }
#endif
        packet.sum = 0xff;
        packet.msb = 0x0;
        packet.lsb = 0x0;
        packet.chk = 0x0;
        return -1;
    }

    Wire.clearWireTimeoutFlag();
    uint8_t received = Wire.requestFrom((uint8_t) TYPE, (uint8_t) 3);
    timedOut = Wire.getWireTimeoutFlag();
    if (timedOut) {
        Wire.clearWireTimeoutFlag();
    }
    if (timedOut || received != 3) {
#ifdef SERIAL_SHELL
        if (verbose) {
            if (timedOut) {
                Serial.println(F("I2C ERR: [5] TIMEOUT"));
            } else {
                Serial.println(F("I2C ERR: [READ]"));
            }
        }
#endif
        packet.sum = 0xff;
        packet.msb = 0x0;
        packet.lsb = 0x0;
        packet.chk = 0x0;
        return -1;
    }

    packet.chk = Wire.read();
    packet.msb = Wire.read();
    packet.lsb = Wire.read();
    packet.sum = (regval + packet.chk + packet.msb + packet.lsb + 1) % 64;

    return 0;
}

int pollSerialNumber(bool verbose) {
    PACKET packet[37]; // We need to read 37 packets from register 198/0xC6
    PACKET temppacket; // To put the packet in the right place, in the right order
    char serial[16];
    char rev[4];
    int result;

    memset(serial, 0, sizeof(serial));
    memset(rev, 0, sizeof(rev));

    for (int itor = 0; itor < 37; itor++) {
        result = readPacket(0xC6, temppacket, verbose);
        if (result != 0) {
            return 1;
        }
        if (temppacket.sum == 0xff && temppacket.chk == 0x0 && temppacket.msb == 0x0 && temppacket.lsb == 0x0) {
            return 1;
        }
        if (temppacket.sum != 0) {
            return 1;
        }
        if (temppacket.msb < 37) {
            memcpy(&packet[temppacket.msb], &temppacket, sizeof(temppacket));
        } else {
            return 1;
        }
    }

    for (int itor = 0; itor < 12; itor++) {
        serial[itor] = packet[itor + 21].lsb;
    }

    for (int itor = 0; itor < 2; itor++) {
        rev[itor] = packet[itor + 12].lsb;
    }

    memset(serialnumber, 0, sizeof(serialnumber));
    memset(revision, 0, sizeof(revision));
    memcpy(serialnumber, serial, 12);
    memcpy(revision, rev, 2);

#ifdef SERIAL_SHELL
    if (verbose) {
        Serial.print(F("Serial Number: "));
        Serial.print(serialnumber);
        Serial.print(F(" Rev:"));
        Serial.println(revision);
    }
#endif

    return 0;
}

int readSerialNumber() {
    return pollSerialNumber(true);
}

void pollTemps(bool verbose) {
    PACKET temppacket;
    int result;
    for (int i = 0; i < TSENSORS; i++) {
        result = readPacket(0x17, temppacket, verbose); // 0x17 contains temperature data
        if (result != 0) {
            return;
        }
        if (temppacket.sum == 0xff) {
#ifdef SERIAL_SHELL
            if (verbose) {
                Serial.println(F("I2C ERR"));
            }
#endif
            return;
        }
        if (temppacket.sum != 0) {
#ifdef SERIAL_SHELL
            if (verbose) {
                Serial.println(F("CRC ERR"));
            }
#endif
            return;
        }
        int16_t rawTemp = word(temppacket.msb, temppacket.lsb) & 0xFFF;
        if (rawTemp & 0x800) {
            rawTemp |= 0xF000; // Sign extend 12-bit two's complement
        }
        tempsensor[i].temp = word(temppacket.msb, temppacket.lsb) & 0xFFF; // mask off 12 bits ADC
        float ctemp = (float) rawTemp * 0.0625; // Sensor -256C to +256C scaled by 4096
#ifdef SERIAL_SHELL
        if (verbose) {
            Serial.print(ctemp);
            Serial.println(F(" °C"));
        }
#endif
    }

    memset(&temppacket, 0, sizeof(temppacket));
    result = readPacket(0x55, temppacket, verbose); // 85/0x55 149/0x95 contains pack average temp
    if (result != 0) {
        return;
    }
    if (temppacket.sum == 0xff) {
#ifdef SERIAL_SHELL
        if (verbose) {
            Serial.println(F("I2C ERR"));
        }
#endif
        return;
    }
    if (temppacket.sum != 0) {
#ifdef SERIAL_SHELL
        if (verbose) {
            Serial.println(F("CRC ERR"));
        }
#endif
        return;
    }
    int16_t rawAvg = word(temppacket.msb, temppacket.lsb) & 0xFFF;
    if (rawAvg & 0x800) {
        rawAvg |= 0xF000; // Sign extend 12-bit two's complement
    }
    float atemp = (float) rawAvg * 0.0625; // Sensor -256C to +256C scaled by 4096
#ifdef SERIAL_SHELL
    if (verbose) {
        Serial.print(atemp);
        Serial.println(F(" °C Pack"));
    }
#endif
}

void readTemps(void) {
    pollTemps(true);
}

void pollVoltages(bool verbose) {
    PACKET temppacket;
    int number;
    float packvoltage = 0;
    int result;

    for (int itor = 0; itor < CELLGROUPS; itor++) {
        result = readPacket(0x56, temppacket, verbose);
        // Both 0x56 and 0x96 registers hold the battery voltages, mirrored registers!
        if (result != 0) {
            return;
        }
        if (temppacket.sum == 0xff && temppacket.chk == 0x0 && temppacket.msb == 0x0 && temppacket.lsb == 0x0) {
#ifdef SERIAL_SHELL
            if (verbose) {
                Serial.println(F("I2C ERR"));
            }
#endif
            return;
        }
        if (temppacket.sum != 0) {
#ifdef SERIAL_SHELL
            if (verbose) {
                Serial.println(F("CRC ERR"));
            }
#endif
            return;
        }
        number = word(temppacket.msb, temppacket.lsb) >> 11; // top 5 bits are cell group
        if (number < CELLGROUPS) {
            cgroup[number].chk = temppacket.chk;
            cgroup[number].voltage = word(temppacket.msb, temppacket.lsb) & 0x3FF; // 10 bits of ADC
        }
    }

    for (int itor = 0; itor < CELLGROUPS; itor++) {
        float cellvoltage = (cgroup[itor].voltage * 7.8201) / 1000;
#ifdef SPI_TFT_DISPLAY
        setBatteryGridValue(itor, cellvoltage, cgroup[itor].voltage < 1023);
#endif
#ifdef SERIAL_SHELL
        if (verbose) {
            Serial.print(F(" Cell group "));
            Serial.print(itor);
            Serial.print(F(" voltage is "));
            if (cgroup[itor].voltage < 1023) {
                Serial.println(cellvoltage);
            } else {
                Serial.println(F("ERR"));
            }
        }
#endif
        if (cgroup[itor].voltage < 1023) {
            packvoltage = packvoltage + cellvoltage;
        }
    }

#ifdef SERIAL_SHELL
    if (verbose) {
        Serial.print(F("Pack voltage: "));
        Serial.print((float) packvoltage);
        Serial.println(F(" V"));
    }
#endif
}

void readVoltages(void) {
    pollVoltages(true);
}

float pollStateOfCharge(bool verbose) {
    PACKET temppacket;
    int result;
    int number;
    float stateofcharge;

    memset(&temppacket, 0, sizeof(temppacket));

    result = readPacket(0x1D, temppacket, verbose);
    if (result != 0) {
        return 0.0;
    }
    if (temppacket.sum == 0xff && temppacket.chk == 0x0 && temppacket.msb == 0x0 && temppacket.lsb == 0x0) {
#ifdef SERIAL_SHELL
        if (verbose) {
            Serial.println(F("I2C ERR"));
        }
#endif
        return 0.0;
    }
    if (temppacket.sum != 0) {
#ifdef SERIAL_SHELL
        if (verbose) {
            Serial.println(F("CRC ERR"));
        }
#endif
        return 0.0;
    }

    number = word(temppacket.msb, temppacket.lsb) & 0xFF; // 8 bits of SOC
    stateofcharge = (float) number;
#ifdef SERIAL_SHELL
    if (verbose) {
        Serial.print(stateofcharge, 2);
        Serial.println(F("% SoC"));
    }
#endif
    return stateofcharge;
}

float readStateOfCharge() {
    return pollStateOfCharge(true);
}

float pollCurrent(bool verbose, bool *valid = nullptr) {
    PACKET temppacket;
    if (valid) {
        *valid = false;
    }

    memset(&temppacket, 0, sizeof(temppacket));
    int result = readPacket(0xD4, temppacket, verbose);
    if (result != 0) {
        return 0.0f;
    }
    if (temppacket.sum == 0xff && temppacket.chk == 0x0 && temppacket.msb == 0x0 && temppacket.lsb == 0x0) {
#ifdef SERIAL_SHELL
        if (verbose) {
            Serial.println(F("I2C ERR"));
        }
#endif
        return 0.0f;
    }
    if (temppacket.sum != 0) {
#ifdef SERIAL_SHELL
        if (verbose) {
            Serial.println(F("CRC ERR"));
        }
#endif
        return 0.0f;
    }

    int16_t rawCurrent = (int16_t) word(temppacket.msb, temppacket.lsb);
    float currentMa = (float) rawCurrent / 0.128f;
    float currentA = currentMa / 1000.0f;
    if (valid) {
        *valid = true;
    }

#ifdef SERIAL_SHELL
    if (verbose) {
        Serial.print(F("Current: "));
        Serial.print(currentA, 2);
        Serial.print(F(" A ("));
        Serial.print(currentMa, 0);
        Serial.println(F(" mA)"));
    }
#endif
    return currentA;
}

float readCurrent() {
    return pollCurrent(true);
}

void scanI2CBus() {
#ifdef SERIAL_SHELL
    Serial.println(F("Scanning I2C bus (0x08..0x77)..."));
#endif
    int foundCount = 0;

    for (uint8_t addr = 0x08; addr <= 0x77; addr++) {
        Wire.clearWireTimeoutFlag();
        Wire.beginTransmission(addr);
        byte err = Wire.endTransmission();
        bool timedOut = Wire.getWireTimeoutFlag();
        if (timedOut) {
            Wire.clearWireTimeoutFlag();
#ifdef SERIAL_SHELL
            Serial.print(F("Bus timeout at 0x"));
            if (addr < 16) Serial.print('0');
            Serial.print(addr, HEX);
            Serial.print(F(" (SDA="));
            Serial.print(digitalRead(SDA) ? F("HIGH") : F("LOW"));
            Serial.print(F(", SCL="));
            Serial.print(digitalRead(SCL) ? F("HIGH") : F("LOW"));
            Serial.println(F(")"));
#endif
            break;
        }

        if (err == 0) {
            foundCount++;
#ifdef SERIAL_SHELL
            Serial.print(F("  Found 0x"));
            if (addr < 16) Serial.print('0');
            Serial.print(addr, HEX);
            if (addr == 0x31) {
                Serial.print(F(" (Segway Lithium BMS)"));
            } else if (addr == 0x62) {
                Serial.print(F(" (Segway NiMH BMS)"));
            } else if (addr == 0x27) {
                Serial.print(F(" (I2C LCD)"));
            }
            Serial.println();
#endif
        }
    }

#ifdef SERIAL_SHELL
    if (foundCount == 0) {
        Serial.println(F("No I2C devices found."));
    } else {
        Serial.print(F("Scan complete: "));
        Serial.print(foundCount);
        Serial.println(F(" device(s) found."));
    }
    Serial.println();
#endif
}

void toggleWakeup() {
#ifdef BMS_WAKEUP_PIN
    wakeupActive = !wakeupActive;
    bool pinLevel = BMS_WAKEUP_ACTIVE_HIGH ? wakeupActive : !wakeupActive;
    digitalWrite(BMS_WAKEUP_PIN, pinLevel ? HIGH : LOW);
#ifdef SERIAL_SHELL
    Serial.print(F("12V BMS wakeup (pin "));
    Serial.print(BMS_WAKEUP_PIN);
    Serial.print(F("): "));
    Serial.println(wakeupActive ? F("ON") : F("OFF"));
#endif
#else
#ifdef SERIAL_SHELL
    Serial.println(F("BMS_WAKEUP_PIN is not enabled in config.h (12V wakeup is hardwired)."));
#endif
#endif
}

void autoBatteryDiagnostics() {
    static bool hasSerial = false;
    static bool wasConnected = false;
    static unsigned long lastRecoveryMillis = 0;

    // Probe I2C bus at battery address
    Wire.clearWireTimeoutFlag();
    Wire.beginTransmission(TYPE);
    byte err = Wire.endTransmission();
    bool timedOut = Wire.getWireTimeoutFlag();
    if (timedOut) {
        Wire.clearWireTimeoutFlag();
    }

    // Attempt automatic runtime I2C bus recovery on timeout or bus error (rate-limited)
    if ((timedOut || err == 4 || err == 5) && (millis() - lastRecoveryMillis >= 3000)) {
        lastRecoveryMillis = millis();
        recoverI2CBus();

        Wire.clearWireTimeoutFlag();
        Wire.beginTransmission(TYPE);
        err = Wire.endTransmission();
        timedOut = Wire.getWireTimeoutFlag();
        if (timedOut) {
            Wire.clearWireTimeoutFlag();
        }
    }

    if (err != 0 || timedOut) {
        if (wasConnected || hasSerial) {
            resetBatteryData();
#if defined(SPI_TFT_DISPLAY) || defined(I2C_LCD_DISPLAY) || defined(SPI_OLED_DISPLAY)
            clearDisplay();
#endif
#ifdef SERIAL_SHELL
            Serial.println(F("BMS disconnected; stale data cleared."));
#endif
        }
        hasSerial = false;
        wasConnected = false;

        int sdaIdle = digitalRead(SDA);
        int sclIdle = digitalRead(SCL);
        byte displayErr = timedOut ? 5 : err;
        const char *errDesc = "";
        switch (displayErr) {
            case 1: errDesc = " (TX long)";
                break;
            case 2: errDesc = " (No ACK)";
                break;
            case 3: errDesc = " (Data NACK)";
                break;
            case 4: errDesc = " (Bus Err)";
                break;
            case 5: errDesc = " (Timeout)";
                break;
            default: errDesc = "";
                break;
        }

        // Check if alternate Segway BMS chemistry responds when configured address NACKs
        char altHint[40] = "";
        if (displayErr == 2) {
            uint8_t altAddr = (TYPE == 0x31) ? 0x62 : 0x31;
            Wire.clearWireTimeoutFlag();
            Wire.beginTransmission(altAddr);
            byte altErr = Wire.endTransmission();
            bool altTimedOut = Wire.getWireTimeoutFlag();
            if (altTimedOut) {
                Wire.clearWireTimeoutFlag();
            } else if (altErr == 0) {
                snprintf(altHint, sizeof(altHint), "%s",
                         (altAddr == 0x62)
                             ? "Found 0x62 (NiMH)! Update config.h"
                             : "Found 0x31 (Li-Ion)! Update config.h");
            }
        }

        char lineBuf[40];
#ifdef SPI_TFT_DISPLAY
        writeText(1, "Segway Battery Diag");
        writeText(2, "Status: Waiting for battery...");
        writeText(3, "I2C: SDA=Pin 20, SCL=Pin 21");
        writeText(4, "Check 12V wakeup signal");
        snprintf(lineBuf, sizeof(lineBuf), "I2C Probe Code: %u%s", displayErr, errDesc);
        writeText(5, lineBuf);
        snprintf(lineBuf, sizeof(lineBuf), "Lines: SDA=%s SCL=%s",
                 sdaIdle ? "HIGH" : "LOW", sclIdle ? "HIGH" : "LOW");
        writeText(6, lineBuf);
        writeText(7, altHint);
        updateDisplay();
#endif
#if defined(I2C_LCD_DISPLAY) || defined(SPI_OLED_DISPLAY)
        storeLine(1, "Waiting for BMS...");
        snprintf(lineBuf, sizeof(lineBuf), "Probe:%u%s", displayErr, errDesc);
        storeLine(2, lineBuf);
        snprintf(lineBuf, sizeof(lineBuf), "SDA:%s SCL:%s",
                 sdaIdle ? "H" : "L", sclIdle ? "H" : "L");
        storeLine(3, lineBuf);
        storeLine(4, (altHint[0] != '\0') ? altHint : "Check 12V wakeup");
        updateDisplay();
#endif
        return;
    }

    if (!wasConnected) {
#if defined(SPI_TFT_DISPLAY) || defined(I2C_LCD_DISPLAY) || defined(SPI_OLED_DISPLAY)
        clearDisplay();
#endif
#ifdef SERIAL_SHELL
        Serial.println(F("BMS detected; starting diagnostics."));
#endif
        wasConnected = true;
    }

    // Once battery responds, read serial number
    if (!hasSerial || serialnumber[0] == '\0') {
        if (pollSerialNumber(false) == 0) {
            hasSerial = true;
        }
    }

    float soc = pollStateOfCharge(false);
    bool hasCurrent = false;
    float currentA = pollCurrent(false, &hasCurrent);
    pollTemps(false);
    pollVoltages(false);

    float packVoltage = 0.0f;
    float minCell = 99.0f;
    float maxCell = 0.0f;
    int validCells = 0;

    for (int i = 0; i < CELLGROUPS; i++) {
        if (cgroup[i].voltage < 1023 && cgroup[i].voltage > 0) {
            float cv = (cgroup[i].voltage * 7.8201f) / 1000.0f;
            packVoltage += cv;
            if (cv < minCell) minCell = cv;
            if (cv > maxCell) maxCell = cv;
            validCells++;
        }
    }

    const float cellCritLow = (TYPE == 0x62) ? 1.00f : 3.00f;
    const float cellCritHigh = (TYPE == 0x62) ? 1.65f : 4.25f;
    const float imbalWarnV = CELL_IMBALANCE_WARN_MV / 1000.0f;
    float avgCell = (validCells > 0) ? (packVoltage / validCells) : 0.0f;
    float deltaV = (validCells > 0) ? (maxCell - minCell) : 0.0f;
    int deltaMv = (int) (deltaV * 1000.0f + 0.5f);

    bool hasFault = (validCells < CELLGROUPS);
    bool hasImbalance = (deltaV > imbalWarnV);

#ifdef SPI_TFT_DISPLAY
    for (int i = 0; i < CELLGROUPS; i++) {
        if (cgroup[i].voltage >= 1023 || cgroup[i].voltage == 0) {
            setBatteryGridColor(i, RED);
            hasFault = true;
        } else {
            float cv = (cgroup[i].voltage * 7.8201f) / 1000.0f;
            if (cv < cellCritLow || cv > cellCritHigh) {
                setBatteryGridColor(i, RED);
                hasFault = true;
            } else if (validCells > 0 && fabsf(cv - avgCell) > imbalWarnV) {
                setBatteryGridColor(i, YELLOW);
                hasImbalance = true;
            } else {
                setBatteryGridColor(i, GREEN);
            }
        }
    }
#endif

    float avgTempC = 0.0f;
    for (int i = 0; i < TSENSORS; i++) {
        int16_t raw = tempsensor[i].temp;
        if (raw & 0x800) {
            raw |= 0xF000;
        }
        avgTempC += ((float) raw * 0.0625f);
    }
    if (TSENSORS > 0) {
        avgTempC /= TSENSORS;
    }

    const char *healthTag = hasFault ? "FAULT" : (hasImbalance ? "IMBAL" : "OK");
    char packBuf[8];
    char curBuf[10];
    char tempBuf[8];
    char minBuf[8];
    char maxBuf[8];
    dtostrf(packVoltage, 4, 1, packBuf);
    dtostrf(avgTempC, 4, 1, tempBuf);
    dtostrf(minCell, 4, 2, minBuf);
    dtostrf(maxCell, 4, 2, maxBuf);
    if (hasCurrent) {
        char numBuf[8];
        dtostrf(fabsf(currentA), 4, 2, numBuf);
        snprintf(curBuf, sizeof(curBuf), "%c%sA", (currentA >= 0.0f) ? '+' : '-', numBuf);
    } else {
        snprintf(curBuf, sizeof(curBuf), "--.--A");
    }

    char lineBuf[40];
    const char *snStr = (serialnumber[0] != '\0') ? serialnumber : "Reading...";
    const char *revStr = (revision[0] != '\0') ? revision : "--";

#ifdef SPI_TFT_DISPLAY
    snprintf(lineBuf, sizeof(lineBuf), "SN: %s Rev: %s", snStr, revStr);
    writeText(1, lineBuf);
    snprintf(lineBuf, sizeof(lineBuf), "Pack: %sV SoC:%d%% I:%s", packBuf, (int) soc, curBuf);
    writeText(2, lineBuf);
    if (validCells > 0) {
        snprintf(lineBuf, sizeof(lineBuf), "Temp: %sC dV:%dmV [%s]", tempBuf, deltaMv, healthTag);
        writeText(3, lineBuf);
        snprintf(lineBuf, sizeof(lineBuf), "Min:%sV Max:%sV (%d/%d)",
                 minBuf, maxBuf, validCells, CELLGROUPS);
        writeText(4, lineBuf);
    } else {
        snprintf(lineBuf, sizeof(lineBuf), "Temp: %sC", tempBuf);
        writeText(3, lineBuf);
        writeText(4, "Reading cell voltages...");
    }
    snprintf(lineBuf, sizeof(lineBuf), "Cells 01-%02d:", CELLGROUPS);
    writeText(5, lineBuf);
    writeText(6, "");
    writeText(7, "");
    updateDisplay();
    drawBatteryGrid();
#endif

#if defined(I2C_LCD_DISPLAY) || defined(SPI_OLED_DISPLAY)
    snprintf(lineBuf, sizeof(lineBuf), "SN:%s", snStr);
    storeLine(1, lineBuf);
    snprintf(lineBuf, sizeof(lineBuf), "%sV %d%% %s", packBuf, (int) soc, curBuf);
    storeLine(2, lineBuf);
    if (validCells > 0) {
        snprintf(lineBuf, sizeof(lineBuf), "%sC dV:%dmV %s", tempBuf, deltaMv, healthTag);
        storeLine(3, lineBuf);
        snprintf(lineBuf, sizeof(lineBuf), "L:%s H:%s", minBuf, maxBuf);
        storeLine(4, lineBuf);
    } else {
        snprintf(lineBuf, sizeof(lineBuf), "Temp:%sC", tempBuf);
        storeLine(3, lineBuf);
        storeLine(4, "Reading cells...");
    }
    updateDisplay();
#endif
}

void readUnknown() {
    PACKET temppacket;
    int result;

    memset(&temppacket, 0, sizeof(temppacket));
    for (int itor = 0; itor < 0x1F; itor++) {
        result = readPacket(0xC, temppacket); // 0xC and 0xCC are mirrored registers with unknown data
        if (result != 0) {
            return;
        }
        if (temppacket.sum == 0xff && temppacket.chk == 0x0 && temppacket.msb == 0x0 && temppacket.lsb == 0x0) {
#ifdef SERIAL_SHELL
            Serial.println("I2C ERR");
#endif
            return;
        }
        if (temppacket.sum != 0) {
#ifdef SERIAL_SHELL
            Serial.println(F("CRC ERR"));
#endif
            return;
        }
#ifdef SERIAL_SHELL
        Serial.print(F("msb ["));
        printBits(temppacket.msb);
        Serial.print(F(" "));
        Serial.print(temppacket.msb, DEC);
        Serial.print(F("] "));
        Serial.print(F("lsb ["));
        printBits(temppacket.lsb);
        Serial.print(F(" "));
        Serial.print(temppacket.lsb, DEC);
        Serial.print(F("] "));
        Serial.print(F("ASCII ["));
        Serial.write(temppacket.lsb);
        Serial.println(F("]"));
#endif
    }
}

void readEveryRegister(void) {
    PACKET temppacket;
    int result;

    for (int itor = 0; itor <= 0xFF; itor++) {
        for (int ytor = 0; ytor < 5; ytor++) {
            memset(&temppacket, 0, sizeof(temppacket));
            result = readPacket(itor, temppacket);
            if (result != 0) { return; }
            if (temppacket.sum == 0xff && temppacket.chk == 0x0 && temppacket.msb == 0x0 && temppacket.lsb == 0x0) {
#ifdef SERIAL_SHELL
                Serial.print(F("REG: "));
                Serial.print(itor, DEC);
                Serial.println(F("I2C ERR"));
#endif
                continue;
            }
            if (temppacket.msb == 0x0 && temppacket.lsb == 0x2) {
                continue; // no interesting data at this register
            }
#ifdef SERIAL_SHELL
            Serial.print(F("address ["));
            Serial.print(itor, DEC);
            Serial.print(F(":0x"));
            Serial.print(itor, HEX);
            Serial.print(F("] "));
            Serial.print(F("msb ["));
            printBits(temppacket.msb);
            Serial.print(F(" "));
            Serial.print(temppacket.msb, DEC);
            Serial.print(F("] "));
            Serial.print(F("lsb ["));
            printBits(temppacket.lsb);
            Serial.print(F(" "));
            Serial.print(temppacket.lsb, DEC);
            Serial.print(F("] "));
            Serial.print(F("ASCII ["));
            Serial.write(temppacket.lsb);
            Serial.println(F("]"));
#endif
        }
    }
}

void introMessage() {
#if defined(I2C_LCD_DISPLAY) || defined(SPI_OLED_DISPLAY)
    char verBuf[21];
    snprintf(verBuf, sizeof(verBuf), "V %s", VERSION);
    storeLine(1, "Segway Batt Diag");
    storeLine(2, verBuf);
    storeLine(3, "");
    storeLine(4, "");
    updateDisplay();
#endif

#ifdef SPI_TFT_DISPLAY
    char lineBuf[40];
    snprintf(lineBuf, sizeof(lineBuf), "V %s", VERSION);
    writeText(1, "Segway Battery Diag");
    writeText(2, lineBuf);
    updateDisplay();
#endif

#ifdef SERIAL_SHELL
    Serial.println(F("Segway Battery Diagnostics"));
    Serial.println(F("Martin Bogomolni ©2020"));
    Serial.print(F("V: "));
    Serial.print(VERSION);
    Serial.println(F("\n"));
#endif
}

void displayBootI2CStatus() {
    int sdaIdle = digitalRead(SDA);
    int sclIdle = digitalRead(SCL);

    Wire.clearWireTimeoutFlag();
    Wire.beginTransmission(TYPE);
    byte err = Wire.endTransmission();
    bool timedOut = Wire.getWireTimeoutFlag();
    if (timedOut) {
        Wire.clearWireTimeoutFlag();
    }

    char probeMsg[24];
    if (timedOut || err == 5) {
        snprintf(probeMsg, sizeof(probeMsg), "ERR 5: Bus Timeout");
    } else {
        switch (err) {
            case 0: snprintf(probeMsg, sizeof(probeMsg), "OK (BMS ACK)");
                break;
            case 1: snprintf(probeMsg, sizeof(probeMsg), "ERR 1: TX too long");
                break;
            case 2: snprintf(probeMsg, sizeof(probeMsg), "ERR 2: No ACK (Addr)");
                break;
            case 3: snprintf(probeMsg, sizeof(probeMsg), "ERR 3: No ACK (Data)");
                break;
            case 4: snprintf(probeMsg, sizeof(probeMsg), "ERR 4: Bus error");
                break;
            default: snprintf(probeMsg, sizeof(probeMsg), "ERR %u", (unsigned int) err);
                break;
        }
    }

    char preStatus[36];
    char postRstStatus[36];
    char linesStatus[36];
    char targetStatus[40];
    snprintf(preStatus, sizeof(preStatus), "Pre-Init:  SDA=%s SCL=%s",
             preResetSda ? "HIGH" : "LOW", preResetScl ? "HIGH" : "LOW");
    snprintf(postRstStatus, sizeof(postRstStatus), "Post-Rst:  SDA=%s SCL=%s",
             postResetSda ? "HIGH" : "LOW", postResetScl ? "HIGH" : "LOW");
    snprintf(linesStatus, sizeof(linesStatus), "Post-Wire: SDA=%s SCL=%s",
             sdaIdle ? "HIGH" : "LOW", sclIdle ? "HIGH" : "LOW");
    snprintf(targetStatus, sizeof(targetStatus), "BMS 0x%02X: %s",
             (unsigned int) TYPE, probeMsg);

#ifdef SPI_TFT_DISPLAY
    char titleBuf[40];
    snprintf(titleBuf, sizeof(titleBuf), "Segway Battery Diag V%s", VERSION);
    writeText(1, titleBuf);
    writeText(2, "Boot I2C SoftReset: DONE");
    writeText(3, preStatus);
    writeText(4, postRstStatus);
    writeText(5, linesStatus);
    writeText(6, targetStatus);
    writeText(7, "Starting diagnostics...");
    updateDisplay();
#endif

#if defined(I2C_LCD_DISPLAY) || defined(SPI_OLED_DISPLAY)
    char shortBuf[21];
    storeLine(1, "I2C SoftReset: DONE");
    snprintf(shortBuf, sizeof(shortBuf), "Pre: SDA=%s SCL=%s",
             preResetSda ? "H" : "L", preResetScl ? "H" : "L");
    storeLine(2, shortBuf);
    snprintf(shortBuf, sizeof(shortBuf), "Bus: SDA=%s SCL=%s",
             sdaIdle ? "H" : "L", sclIdle ? "H" : "L");
    storeLine(3, shortBuf);
    snprintf(shortBuf, sizeof(shortBuf), "0x%02X:%s",
             (unsigned int) TYPE,
             (timedOut || err == 5) ? "Timeout" : (err == 0 ? "OK" : (err == 2 ? "No ACK" : "ERR")));
    storeLine(4, shortBuf);
    updateDisplay();
#endif

#ifdef SERIAL_SHELL
    Serial.println(F("Boot I2C SoftReset: DONE"));
    Serial.println(preStatus);
    Serial.println(postRstStatus);
    Serial.println(linesStatus);
    Serial.println(targetStatus);
    Serial.println();
#endif
}
