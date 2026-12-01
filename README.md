# Segway Battery Analyzer (i2, X2, and PT Models)

## Background
After purchasing 60 Segway units from a seller in New Orleans, I ended up with 400 batteries to test and evaluate. To handle this at scale, I forked [martinbogo/pt-battery-diagnostics](https://github.com/martinbogo/pt-battery-diagnostics) and purchased the pre-built Arduino diagnostic unit from [long16652/segway-battery-diagnostics-V3](https://github.com/long16652/segway-battery-diagnostics-V3).

While the `long16652` hardware was well-built, the firmware didn't account for bus lockups on the I2C communications board—specifically, the board would periodically lock into a low-voltage state on either the SDA or SCL line. Initially suspecting a hardware defect, I replaced the I2C ISO1540 isolator board.

When the lockups persisted, I forked the original [martinbogo/pt-battery-diagnostics](https://github.com/martinbogo/pt-battery-diagnostics) codebase and rebuilt it using [RobTillaart/I2C_SOFTRESET](https://github.com/RobTillaart/I2C_SOFTRESET) to programmatically recover the I2C bus.

## Solution
I am a developer, though C++ is not my primary language. With assistance from AI coding tools, I refactored the codebase to optimize and speed up the TFT display rendering while implementing automatic software resets for the I2C isolator board whenever a bus lockup occurs.

## Software & Tools
* **IDEs:** CLion and VS Code
* **Build System:** PlatformIO
* **AI Assistance:** Google Gemini Code Assist

## Hardware Requirements
* **Microcontroller:** Arduino Mega 2560 R3 (specifically, an ATmega2560 16MHz board with a CH340G USB-to-UART and USB-C interface) — [Amazon Link](https://www.amazon.com/MEGA2560-Development-ATMEGA2560-CH340G-Interface/dp/B0HFCJSSS4/)
* **I2C Isolator:** Adafruit ISO1540 Bidirectional I2C Isolator (STEMMA QT / Qwiic, Product #4903) — [Amazon Link](https://www.amazon.com/dp/B09MC2RQ5P)
* **Display:** 480x320 TFT Touch Screen LCD Display Shield for Mega 2560 — [Amazon Link](https://www.amazon.com/Hosyond-480X320-Display-Compatible-Mega2560/dp/B0B5ML6R5L/)

## Setup & Installation
1. **Install PlatformIO:** Set up the PlatformIO extension in VS Code, CLion, or your preferred IDE.
   > **Note:** This project is structured for PlatformIO in standard C++ rather than a single `.ino` sketch, so it is not compatible with the standard Arduino IDE.
2. **Clone the repository:**
   ```bash
   git clone https://github.com/Webtoaster/Segway-Analyzer.git
   cd Segway-Analyzer
3. Install the Platform IO Extension into your IDE
4. Run "pio run" initially to build all dependencies
5. Compile and load the code into your Arduino. 

By the way, don't follow me... this development performed by a monkey with a machinegun.
.... you have been warned

