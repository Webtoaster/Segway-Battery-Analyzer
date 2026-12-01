
#include "config.h"

#ifdef I2C_LCD_DISPLAY
#include "i2c_lcd.h"
#include "char.h"

struct displaymsg i2cdisplay;
static struct displaymsg prevI2cDisplay;

int spinstate;
int refreshDisplay;

LiquidCrystal_I2C lcd(DISPADDR, DISPCOLS, DISPROWS);

void initDisplay() {
    memset(&i2cdisplay, 0, sizeof(i2cdisplay));
    memset(&prevI2cDisplay, 0, sizeof(prevI2cDisplay));
    spinstate = 0;
    refreshDisplay = 0;
    lcd.init();
    lcd.backlight();
    lcd.clear();
    lcd.home();
}

void doBlink() {
    switch (spinstate) {
        case 0:
            lcd.createChar(0, batt0);
            lcd.setCursor(19, 3);
            lcd.write(uint8_t(0));
            spinstate++;
            break;
        case 1:
            lcd.createChar(0, batt1);
            lcd.setCursor(19, 3);
            lcd.write(uint8_t(0));
            spinstate++;
            break;
        case 2:
            lcd.createChar(0, batt2);
            lcd.setCursor(19, 3);
            lcd.write(uint8_t(0));
            spinstate++;
            break;
        case 3:
            lcd.createChar(0, batt3);
            lcd.setCursor(19, 3);
            lcd.write(uint8_t(0));
            spinstate++;
            break;
        case 4:
            lcd.createChar(0, batt4);
            lcd.setCursor(19, 3);
            lcd.write(uint8_t(0));
            spinstate++;
            break;
        case 5:
            lcd.createChar(0, batt5);
            lcd.setCursor(19, 3);
            lcd.write(uint8_t(0));
            spinstate++;
            break;
        case 6:
            lcd.createChar(0, batt6);
            lcd.setCursor(19, 3);
            lcd.write(uint8_t(0));
            spinstate++;
            break;
        case 7:
            lcd.createChar(0, batt7);
            lcd.setCursor(19, 3);
            lcd.write(uint8_t(0));
            spinstate = 0;
            break;
        default:
            spinstate = 0;
            break;
    }
}

void storeLine(int line, const char *message) {
    char *dst = nullptr;
    size_t dstSize = 0;
    switch (line) {
        case 1: dst = i2cdisplay.line1; dstSize = sizeof(i2cdisplay.line1); break;
        case 2: dst = i2cdisplay.line2; dstSize = sizeof(i2cdisplay.line2); break;
        case 3: dst = i2cdisplay.line3; dstSize = sizeof(i2cdisplay.line3); break;
        case 4: dst = i2cdisplay.line4; dstSize = sizeof(i2cdisplay.line4); break;
        default: return;
    }
    if (message != nullptr) {
        strncpy(dst, message, dstSize - 1);
        dst[dstSize - 1] = '\0';
    } else {
        dst[0] = '\0';
    }
}

static void renderLcdLine(uint8_t row, uint8_t maxCols, const char *curr, char *prev, size_t prevSize) {
    if (strncmp(curr, prev, maxCols) == 0) {
        return;
    }
    char padded[DISPCOLS + 1];
    uint8_t i = 0;
    for (; i < maxCols && curr[i] != '\0'; i++) {
        padded[i] = curr[i];
    }
    for (; i < maxCols; i++) {
        padded[i] = ' ';
    }
    padded[maxCols] = '\0';

    lcd.setCursor(0, row);
    lcd.print(padded);

    strncpy(prev, curr, prevSize - 1);
    prev[prevSize - 1] = '\0';
}

void updateDisplay() {
    if (refreshDisplay) {
        lcd.home();
        lcd.clear();
        memset(&prevI2cDisplay, 0, sizeof(prevI2cDisplay));
        refreshDisplay = 0;
    }
    renderLcdLine(0, DISPCOLS, i2cdisplay.line1, prevI2cDisplay.line1, sizeof(prevI2cDisplay.line1));
    renderLcdLine(1, DISPCOLS, i2cdisplay.line2, prevI2cDisplay.line2, sizeof(prevI2cDisplay.line2));
    renderLcdLine(2, DISPCOLS, i2cdisplay.line3, prevI2cDisplay.line3, sizeof(prevI2cDisplay.line3));
    renderLcdLine(3, DISPCOLS - 1, i2cdisplay.line4, prevI2cDisplay.line4, sizeof(prevI2cDisplay.line4));
}

void clearDisplay(void) {
    lcd.clear();
    memset(&i2cdisplay, 0, sizeof(i2cdisplay));
    memset(&prevI2cDisplay, 0, sizeof(prevI2cDisplay));
    refreshDisplay = 0;
}

#endif
