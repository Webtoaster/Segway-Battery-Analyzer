#include "config.h"

#ifdef SPI_TFT_DISPLAY
#include "spi_tft.h"

static int refreshdisplay = 0;

static constexpr int DISPLAY_LINE_COUNT = 7;
static constexpr int DISPLAY_MAX_CHARS = 38;
static char displayLines[DISPLAY_LINE_COUNT][DISPLAY_MAX_CHARS + 2];
static char prevDisplayLines[DISPLAY_LINE_COUNT][DISPLAY_MAX_CHARS + 2];

const int GRID_PAD_HORIZ = 4;
const int GRID_PAD_VERT = 4;

static constexpr int GRID_X = 5;
static constexpr int GRID_Y = 160;
static constexpr int GRID_WIDTH = 470;
static constexpr int GRID_COLS = 4;
static constexpr int GRID_ROWS = 6;
static constexpr int GRID_ITEM_COUNT = 23;
static constexpr int GRID_TEXT_SIZE = 2;
static constexpr int GRID_CHAR_WIDTH = 6 * GRID_TEXT_SIZE;
static constexpr int GRID_LINE_HEIGHT = 8 * GRID_TEXT_SIZE;

static char gridLabels[GRID_ITEM_COUNT][5];
static char gridValues[GRID_ITEM_COUNT][9];
static char prevGridValues[GRID_ITEM_COUNT][9];
static uint16_t VAL_COLORS[GRID_ITEM_COUNT];
static uint16_t prevValColors[GRID_ITEM_COUNT];

MCUFRIEND_kbv display;

static void initBatteryGrid() {
    for (int i = 0; i < GRID_ITEM_COUNT; i++) {
        snprintf(gridLabels[i], sizeof(gridLabels[i]), "%02d:", i + 1);
        strncpy(gridValues[i], "--.--v", sizeof(gridValues[i]) - 1);
        gridValues[i][sizeof(gridValues[i]) - 1] = '\0';
        prevGridValues[i][0] = '\0';
        VAL_COLORS[i] = WHITE;
        prevValColors[i] = BLACK;
    }
}

void resetBatteryGrid() {
    initBatteryGrid();
}

void initDisplay() {
    memset(displayLines, 0, sizeof(displayLines));
    memset(prevDisplayLines, 0, sizeof(prevDisplayLines));
    initBatteryGrid();
    uint16_t ID = display.readID();
    // If the shield returns 0xD3D3, 0xD3, or fails to read ID, 0x9486 is the standard 3.5" 480x320 controller
    if (ID == 0xD3D3 || ID == 0x00D3 || ID == 0x0000 || ID == 0xFFFF) {
        ID = 0x9486;
    }
    display.begin(ID);
    display.setRotation(1); // Landscape: 480x320
    display.fillScreen(BLACK);
    lcdTestPattern();
    delay(500);
    display.setTextColor(WHITE, BLACK);
    display.setTextSize(2);
    display.fillScreen(BLACK);
}

void clearDisplay() {
    display.fillScreen(BLACK);
    for (int i = 0; i < DISPLAY_LINE_COUNT; i++) {
        displayLines[i][0] = '\0';
        prevDisplayLines[i][0] = '\0';
    }
    for (int i = 0; i < GRID_ITEM_COUNT; i++) {
        prevGridValues[i][0] = '\0';
        prevValColors[i] = BLACK;
    }
    refreshdisplay = 1;
}

void writeText(const int line, const char *text) {
    if (line >= 1 && line <= DISPLAY_LINE_COUNT) {
        const int idx = line - 1;
        char nextBuf[DISPLAY_MAX_CHARS + 2];
        if (text != nullptr) {
            strncpy(nextBuf, text, DISPLAY_MAX_CHARS);
            nextBuf[DISPLAY_MAX_CHARS] = '\0';
        } else {
            nextBuf[0] = '\0';
        }
        if (strcmp(displayLines[idx], nextBuf) != 0) {
            strcpy(displayLines[idx], nextBuf);
            refreshdisplay = 1;
        }
    }
}

void updateDisplay() {
    if (!refreshdisplay) {
        return;
    }

    display.setTextColor(WHITE, BLACK);
    display.setTextSize(2);

    for (int i = 0; i < DISPLAY_LINE_COUNT; i++) {
        if (strcmp(displayLines[i], prevDisplayLines[i]) == 0) {
            continue;
        }
        display.setCursor(10, i * 22 + 10);
        display.print(displayLines[i]);

        // Overwrite trailing characters if new line is shorter than previous.
        const int newLen = (int) strlen(displayLines[i]);
        const int prevLen = (int) strlen(prevDisplayLines[i]);
        int padChars = (prevLen > newLen) ? (prevLen - newLen) : 0;
        if (newLen + padChars > DISPLAY_MAX_CHARS) {
            padChars = DISPLAY_MAX_CHARS - newLen;
        }
        while (padChars-- > 0) {
            display.print(' ');
        }
        strcpy(prevDisplayLines[i], displayLines[i]);
    }

    refreshdisplay = 0;
}

void drawBatteryLine(int battery, int voltage) {
    if (battery < 0 || battery >= CELLGROUPS) {
        return;
    }

    int col = (battery > 11) ? 1 : 0;
    int labelX = (col == 1) ? 245 : 10;
    int barX = (col == 1) ? 275 : 40;
    int y = 160 + (11 * (battery % 12));

    // Cell index label
    display.setTextSize(1);
    display.setTextColor(WHITE, BLACK);
    display.setCursor(labelX, y);
    if (battery < 10) display.print(' ');
    display.print(battery);
    display.print(':');

    // Background empty bar (RED) - 190px wide
    display.fillRect(barX, y, 190, 8, RED);

    if (voltage > 460 || voltage < 320) {
        display.fillRect(barX, y, 190, 8, MAGENTA);
    } else {
        // Scale voltage 320-460 across 190 pixels: 190 / 140 = ~1.357 px per step
        int barWidth = (int) (1.357 * (voltage - 320));
        if (barWidth > 190) {
            barWidth = 190;
        }
        if (barWidth > 0) {
            display.fillRect(barX, y, barWidth, 8, GREEN);
        }
    }
}

void setBatteryGridValue(const int batteryIndex, const float voltage, const bool valid, const uint16_t color) {
    if (batteryIndex < 0 || batteryIndex >= GRID_ITEM_COUNT) {
        return;
    }
    if (valid) {
        char numBuf[7];
        dtostrf(voltage, 4, 2, numBuf);
        snprintf(gridValues[batteryIndex], sizeof(gridValues[batteryIndex]), "%sv", numBuf);
    } else {
        strncpy(gridValues[batteryIndex], "ERRv", sizeof(gridValues[batteryIndex]) - 1);
        gridValues[batteryIndex][sizeof(gridValues[batteryIndex]) - 1] = '\0';
    }
    VAL_COLORS[batteryIndex] = color;
}

void setBatteryGridColor(const int batteryIndex, const uint16_t color) {
    if (batteryIndex < 0 || batteryIndex >= GRID_ITEM_COUNT) {
        return;
    }
    VAL_COLORS[batteryIndex] = color;
}

void drawBatteryGrid() {
    constexpr int colContentWidth = (GRID_WIDTH - (GRID_COLS - 1) * 2 * GRID_PAD_HORIZ) / GRID_COLS;
    const int itemCount = (CELLGROUPS < GRID_ITEM_COUNT) ? CELLGROUPS : GRID_ITEM_COUNT;

    display.setTextSize(GRID_TEXT_SIZE);

    for (int i = 0; i < itemCount; i++) {
        const bool needLabel = (prevGridValues[i][0] == '\0');
        const bool valueChanged = (strcmp(gridValues[i], prevGridValues[i]) != 0);
        const bool colorChanged = (VAL_COLORS[i] != prevValColors[i]);
        if (!needLabel && !valueChanged && !colorChanged) {
            continue;
        }

        const int col = i / GRID_ROWS;
        const int row = i % GRID_ROWS;

        const int colX = GRID_X + col * (colContentWidth + 2 * GRID_PAD_HORIZ);
        const int rowY = GRID_Y + row * (GRID_LINE_HEIGHT + 2 * GRID_PAD_VERT);

        const char *lbl = gridLabels[i];
        const char *val = gridValues[i];

        const int lblWidth = (int) strlen(lbl) * GRID_CHAR_WIDTH;
        const int valWidth = (int) strlen(val) * GRID_CHAR_WIDTH;
        const int valX = colX + colContentWidth - valWidth;

        if (needLabel) {
            display.setTextColor(WHITE, BLACK);
            display.setCursor(colX, rowY);
            display.print(lbl);
        }

        if (needLabel || strlen(val) != strlen(prevGridValues[i])) {
            int clearWidth = colContentWidth - lblWidth;
            if (clearWidth > 0) {
                display.fillRect(colX + lblWidth, rowY, clearWidth, GRID_LINE_HEIGHT, BLACK);
            }
        }

        display.setTextColor(VAL_COLORS[i], BLACK);
        display.setCursor(valX, rowY);
        display.print(val);

        strcpy(prevGridValues[i], val);
        prevValColors[i] = VAL_COLORS[i];
    }

    display.setTextColor(WHITE, BLACK);
}

void lcdTestPattern() {
    const int w = display.width();
    const int h = display.height();
    const int barWidth = w / 8;
    for (uint8_t i = 0; i < 8; i++) {
        const uint16_t colors[] = {BLACK, BLUE, GREEN, CYAN, RED, MAGENTA, YELLOW, WHITE};
        display.fillRect(i * barWidth, 0, barWidth, h, colors[i]);
    }
}

#endif
