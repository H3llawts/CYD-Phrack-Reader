#pragma once

namespace board {
constexpr int sdCS = 5, sdClock = 18, sdMiso = 19, sdMosi = 23;
constexpr int boot = 0;
#ifdef CYD28
constexpr int backlight = 21, width = 240, height = 320;
#else
constexpr int backlight = 27, width = 320, height = 480;
#endif

// CS pins idle high, common-anode LEDs off, LCDWIKI amplifier disabled.
// LCDWIKI pin allocation is on pp. 9-10 of the respective board specifications.
#if defined(LCDWIKI_E32R28T)
constexpr const char *name = "E32R28T";
constexpr int idleHighPins[] = {15, 33, sdCS, 27, 4, 22, 16, 17};
#elif defined(CYD28)
constexpr const char *name = "2432S028R";
constexpr int idleHighPins[] = {15, sdCS, 4, 16, 17};
#else
constexpr const char *name = "E32R35T";
constexpr int idleHighPins[] = {15, 33, sdCS, 21, 4, 22, 16, 17};
#endif
}
