
#include "config.h"

#ifdef SERIAL_SHELL
#include "serial_shell.h"

void doMenuInput(void) {
    if (Serial.available() > 0) {
        uint8_t input = Serial.read();
        switch (input) {
            case 'C':
            case 'c': readStateOfCharge();
                break;
            case 'V':
            case 'v': readVoltages();
                break;
            case 'T':
            case 't': readTemps();
                break;
            case 'A':
            case 'a': readCurrent();
                break;
            case 'S':
            case 's': readSerialNumber();
                break;
            case 'U':
            case 'u': readUnknown();
                break;
            case 'R':
            case 'r': readEveryRegister();
                break;
            case 'I':
            case 'i': scanI2CBus();
                break;
            case 'W':
            case 'w': toggleWakeup();
                break;
            case 'H':
            case 'h': showMenu();
                break;
            default: return;
        }
    }
}

void printBits(uint8_t myuint8_t) {
    for (uint8_t mask = 0x80; mask; mask >>= 1) {
        if (mask & myuint8_t)
            Serial.print('1');
        else
            Serial.print('0');
    }
}

const char menuText[] PROGMEM =
                "V) Read voltages\nC) Read SoC\nT) Read Temps\nA) Read Current\nS) Read Serial no.\nU) Read 0xC/0xCC\nR) Read all\nI) Scan I2C bus\nW) Toggle 12V wakeup\nH) Help\n\nPress Key\n\n";

void showMenu(void) {
    for (byte k = 0; k < strlen_P(menuText); k++) {
        char myChar = pgm_read_byte_near(menuText + k);
        Serial.print(myChar);
    }
}

#endif
