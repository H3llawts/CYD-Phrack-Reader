#pragma once
// LCDWIKI E32R35T/E32N35T Specification V1.0, pp. 9-10.
// Display and touch HSPI pins are defined in platformio.ini for TFT_eSPI.
namespace board {
constexpr int backlight = 27;
constexpr int sdCS = 5, sdClock = 18, sdMiso = 19, sdMosi = 23;
constexpr int externalSpiCS = 21;
constexpr int audioEnable = 4; // Active LOW: keep amplifier disabled.
constexpr int boot = 0;
}
