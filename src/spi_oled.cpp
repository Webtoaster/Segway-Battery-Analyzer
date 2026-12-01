
#include "config.h"

#ifdef SPI_OLED_DISPLAY
#include "spi_oled.h"

struct displaymsg oledmsg;
static struct displaymsg prevOledmsg;
int refreshdisplay;

Adafruit_SSD1331 display = Adafruit_SSD1331(cs, dc, rst);

void initDisplay() {
    memset(&oledmsg, 0, sizeof(oledmsg));
    memset(&prevOledmsg, 0, sizeof(prevOledmsg));
    display.begin();
    display.fillScreen(BLACK);
    display.setTextSize(1);
    display.setTextColor(WHITE, BLACK);
    refreshdisplay = 0;
}

void clearDisplay() {
    display.fillScreen(BLACK);
    memset(&oledmsg, 0, sizeof(oledmsg));
    memset(&prevOledmsg, 0, sizeof(prevOledmsg));
    refreshdisplay = 1;
}

void storeLine(int line, const char *message) {
    char *dst = nullptr;
    size_t dstSize = 0;
    switch (line) {
        case 1: dst = oledmsg.line1; dstSize = sizeof(oledmsg.line1); break;
        case 2: dst = oledmsg.line2; dstSize = sizeof(oledmsg.line2); break;
        case 3: dst = oledmsg.line3; dstSize = sizeof(oledmsg.line3); break;
        case 4: dst = oledmsg.line4; dstSize = sizeof(oledmsg.line4); break;
        default: return;
    }
    char nextBuf[21];
    if (message != nullptr) {
        strncpy(nextBuf, message, sizeof(nextBuf) - 1);
        nextBuf[sizeof(nextBuf) - 1] = '\0';
    } else {
        nextBuf[0] = '\0';
    }
    if (strncmp(dst, nextBuf, dstSize) != 0) {
        strncpy(dst, nextBuf, dstSize - 1);
        dst[dstSize - 1] = '\0';
        refreshdisplay = 1;
    }
}

static void renderOledLine(int y, const char *curr, char *prev, size_t maxChars) {
    if (strcmp(curr, prev) == 0) {
        return;
    }
    display.setCursor(0, y);
    display.print(curr);
    int currLen = (int) strlen(curr);
    int prevLen = (int) strlen(prev);
    int pad = (prevLen > currLen) ? (prevLen - currLen) : 0;
    while (pad-- > 0) {
        display.print(' ');
    }
    strncpy(prev, curr, maxChars);
    prev[maxChars] = '\0';
}

void updateDisplay() {
    if (!refreshdisplay) {
        return;
    }
    display.setTextSize(1);
    display.setTextColor(WHITE, BLACK);
    renderOledLine(0, oledmsg.line1, prevOledmsg.line1, sizeof(prevOledmsg.line1) - 1);
    renderOledLine(12, oledmsg.line2, prevOledmsg.line2, sizeof(prevOledmsg.line2) - 1);
    renderOledLine(24, oledmsg.line3, prevOledmsg.line3, sizeof(prevOledmsg.line3) - 1);
    renderOledLine(36, oledmsg.line4, prevOledmsg.line4, sizeof(prevOledmsg.line4) - 1);
    refreshdisplay = 0;
}

void lcdTestPattern() {
    uint8_t w, h;
    display.setAddrWindow(0, 0, 96, 64);

    for (h = 0; h < 64; h++) {
        for (w = 0; w < 96; w++) {
            if (w > 83) { display.drawPixel(w, h, WHITE); } else if (w > 71) { display.drawPixel(w, h, BLUE); } else if
            (w > 59) { display.drawPixel(w, h, GREEN); } else if (w > 47) { display.drawPixel(w, h, CYAN); } else if (
                w > 35) { display.drawPixel(w, h, RED); } else if (w > 23) { display.drawPixel(w, h, MAGENTA); } else if
            (w > 11) { display.drawPixel(w, h, YELLOW); } else { display.drawPixel(w, h, BLACK); }
        }
    }
}

#endif
