#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Preferences.h>
#include <TFT_eSPI.h>
#include "Board.h"
#ifdef CYD28
#include "Cyd28Touch.h"
touch28::Calibration panelCal{};
#endif
#include "Reader.h"
#include "IssueOrder.h"
#include <algorithm>

TFT_eSPI tft;
SPIClass sdSPI(VSPI);
Preferences prefs;
File article;
constexpr uint16_t BG = 0x0020, FG = 0xD7BA, ACCENT = 0x77ED;
constexpr uint16_t RULE = 0x22C6, AMBER = 0xFE07;
constexpr int WIDTH = board::width, HEIGHT = board::height, TOP = 36;
constexpr int BOTTOM = HEIGHT - 84, READER_BAR = HEIGHT - 66;
constexpr int LIST_BAR = HEIGHT - 50, LIST_COL = WIDTH / 3, TOOL_COL = WIDTH / 5;
constexpr unsigned LIST_ROWS = (LIST_BAR - 22 - 42) / 48;
constexpr int TITLE_CHARS = (WIDTH - 18) / 12;
constexpr int bootY(int y) { return y * HEIGHT / 480; }
constexpr int logoPixel = (WIDTH - 30) / 35;
static_assert(LIST_ROWS > 0 && TOOL_COL >= 44, "Controls must fit the screen");
static_assert(TOP < BOTTOM && (BOTTOM - TOP) / 8 <= 45 && (WIDTH - 8) / 6 <= 52,
              "Reader page must fit cell buffer");
enum class Screen { Issues, Articles, Read, Error };
Screen screen = Screen::Issues;
String directory = "/phrack", selectedPath;
String entries[LIST_ROWS];
unsigned listPage = 0, entryCount = 0;
bool moreEntries = false, wrapped = true, dirty = false;
uint8_t fontScale = WIDTH == 240 ? 1 : 2;
uint32_t pan = 0, changedAt = 0;
reader::Cursor position, nextPosition, history[128];
unsigned historyCount = 0;
char cells[45][53];

struct Saved {
  uint32_t magic;
  uint32_t size;
  reader::Cursor cursor;
  uint32_t pan;
  uint8_t scale;
  bool wrap;
  char path[240];
};

void text(int x, int y, const String &s, uint16_t color = FG, int scale = 2) {
  tft.setTextFont(1); tft.setTextSize(scale); tft.setTextColor(color, BG);
  tft.setCursor(x, y); tft.print(s);
}
void button(int x, int y, int w, const String &s) {
  tft.drawRect(x + 1, y, w - 2, 40, RULE);
  tft.drawFastHLine(x + 1, y, 9, ACCENT);
  text(x + (w - int(s.length()) * 6) / 2, y + 16, s, FG, 1);
}
String leaf(const String &path) { return path.substring(path.lastIndexOf('/') + 1); }
void heading(const String &title) {
  tft.fillScreen(BG);
  text(4, 9, ">", ACCENT);
  text(18, 9, title.substring(0, TITLE_CHARS), FG);
  tft.drawFastHLine(0, 32, WIDTH, RULE);
  tft.drawFastHLine(0, 32, 32, ACCENT);
}
void bootScreen() {
  // Original 5x7 masthead. The one-pixel gaps suggest a scanlined terminal.
  static const uint8_t glyphs[][7] = {
    {30, 17, 17, 30, 16, 16, 16},  // P
    {17, 17, 17, 31, 17, 17, 17},  // H
    {30, 17, 17, 30, 20, 18, 17},  // R
    {14, 17, 17, 31, 17, 17, 17},  // A
    {15, 16, 16, 16, 16, 16, 15},  // C
    {17, 18, 20, 24, 20, 18, 17}   // K
  };
  tft.fillScreen(BG);
  text(20, bootY(47), "S8N / ARCHIVE TERMINAL", ACCENT, 1);
  tft.drawFastHLine(20, bootY(64), WIDTH - 40, RULE);
  for (unsigned g = 0; g < 6; ++g) {
    for (unsigned r = 0; r < 7; ++r) {
      for (unsigned c = 0; c < 5; ++c) {
        if (glyphs[g][r] & (16 >> c))
          tft.fillRect((WIDTH - 35 * logoPixel) / 2 + (6 * g + c) * logoPixel, bootY(121) + logoPixel * r, logoPixel, logoPixel - 1, ACCENT);
      }
    }
    delay(650);
  }
  text(20, bootY(197), "OFFLINE JOURNAL READER", FG, 1);
  tft.drawFastHLine(20, bootY(222), WIDTH - 40, RULE);
  text(20, bootY(261), "s8n@cyd", ACCENT, 1);
  tft.setTextSize(1);
  tft.setTextColor(FG, BG);
  tft.setCursor(62, bootY(261));
  for (const char *ch = "$ reader /phrack"; *ch; ++ch) {
    tft.write(*ch);
    delay(125);
  }
  tft.fillRect(161, bootY(261), 5, 8, AMBER);
  text(20, bootY(291), "Opening microSD archive...", FG, 1);
  text(20, bootY(425), board::name, ACCENT, 1);
  text(WIDTH - 92, bootY(425), String(WIDTH) + "x" + HEIGHT + " / SD", FG, 1);
}
void error(const String &message) {
  article.close(); screen = Screen::Error; dirty = false;
  heading("Archive unavailable");
  tft.setTextWrap(true); text(8, 65, message, FG, 1); tft.setTextWrap(false);
  button(8, HEIGHT - 52, WIDTH - 16, "Retry SD / library");
  Serial.println(message);
}
void markDirty() { dirty = true; changedAt = millis(); }
void savePosition() {
  if (!dirty || !article || selectedPath.length() >= sizeof(Saved::path)) return;
  Saved s{};
  s.magic = 0x50524831; s.size = article.size(); s.cursor = position;
  s.pan = pan; s.scale = fontScale; s.wrap = wrapped;
  selectedPath.toCharArray(s.path, sizeof(s.path));
  if (prefs.putBytes("resume", &s, sizeof(s)) == sizeof(s)) dirty = false;
}
enum class PageMove { First, Next, Previous };
void showList(PageMove move = PageMove::First) {
  bool issueList = screen == Screen::Issues;
  bool backwards = move == PageMove::Previous;
  String boundary;
  if (issueList && entryCount && move != PageMove::First)
    boundary = entries[backwards ? 0 : entryCount - 1];
  heading(screen == Screen::Issues ? "PHRACK // ISSUES" : leaf(directory));
  entryCount = 0; moreEntries = false;
  File dir = SD.open(directory);
  if (!dir || !dir.isDirectory()) {
    dir.close(); error("Archive missing. Copy sdcard/phrack to SD root, then retry."); return;
  }
  unsigned index = 0;
  while (true) {
    File f = dir.openNextFile();
    if (!f) break;
    String name = leaf(String(f.name()));
    bool eligible = !name.startsWith(".") && name.length() < 200 &&
      (screen == Screen::Issues ? f.isDirectory() : (!f.isDirectory() && name.endsWith(".txt")));
    f.close();
    if (!eligible) continue;
    if (issueList) {
      if (issues::collect(entries, entryCount, name, boundary, backwards))
        moreEntries = true;
      yield();
      continue;
    }
    if (index++ < listPage * LIST_ROWS) continue;
    if (entryCount == LIST_ROWS) { moreEntries = true; break; }
    entries[entryCount++] = name;
    yield();
  }
  dir.close();
  if (issueList && backwards) {
    std::reverse(entries, entries + entryCount);
    moreEntries = true;  // The page we just came from follows this one.
  }
  for (unsigned i = 0; i < entryCount; ++i) {
    int y = 42 + i * 48;
    text(5, y + 16, screen == Screen::Issues ? "/" : ">", ACCENT, 1);
    text(17, y + 14, entries[i].substring(0, TITLE_CHARS), FG, 2);
    tft.drawFastHLine(5, y + 43, WIDTH - 10, RULE);
  }
  if (!entryCount) text(8, 65, "No entries. See SD setup.", FG, 1);
  text(8, LIST_BAR - 22, "Page " + String(listPage + 1), ACCENT, 1);
  button(4, LIST_BAR, LIST_COL - 6, screen == Screen::Issues ? "Resume" : "Issues");
  button(4 + LIST_COL, LIST_BAR, LIST_COL - 6, "Previous"); button(4 + 2 * LIST_COL, LIST_BAR, LIST_COL - 6, "Next");
}
struct SDSource {
  File &file;
  explicit SDSource(File &f) : file(f) {}
  uint8_t buffer[512];
  size_t index = 0, count = 0;
  bool refill() {
    if (index < count) return true;
    yield();
    size_t bytesRead = file.read(buffer, sizeof(buffer));
    index = 0;
    count = bytesRead <= sizeof(buffer) ? bytesRead : 0;
    return count != 0;
  }
  int read() { return refill() ? buffer[index++] : -1; }
  int peek() { return refill() ? buffer[index] : -1; }
  bool seek(uint32_t offset) { index = count = 0; return file.seek(offset); }
};
unsigned lineHeight() { return 8 * fontScale + (wrapped ? 2 : 0); }
unsigned rows() { return (BOTTOM - TOP) / lineHeight(); }
unsigned cols() { return (WIDTH - 8) / (6 * fontScale); }
reader::Cursor calculate(reader::Cursor start, bool draw) {
  SDSource source{article};
  return reader::page(source, start, rows(), cols(), wrapped, pan,
    [draw](unsigned r, unsigned c, char value) { if (draw) cells[r][c] = value; });
}
void renderArticle() {
  if (!article || !article.seek(position.offset)) { error("Article unavailable. Reinsert SD and retry."); return; }
  heading(leaf(selectedPath));
  memset(cells, ' ', sizeof(cells));
  nextPosition = calculate(position, true);
  for (unsigned r = 0; r < rows(); ++r) {
    cells[r][cols()] = 0;
    text(4, TOP + r * lineHeight(), cells[r], FG, fontScale);
  }
  uint32_t percent = article.size() ? uint64_t(position.offset) * 100 / article.size() : 0;
  text(4, BOTTOM + 3, String(percent) + "% " + (wrapped ? String("READ") : String("SOURCE x=") + String(pan)) + (nextPosition.offset >= article.size() && !nextPosition.spaces ? " END" : ""), ACCENT, 1);
  tft.drawFastHLine(4, READER_BAR - 3, WIDTH - 8, RULE);
  unsigned progressWidth = (WIDTH - 8) * percent / 100;
  if (progressWidth) tft.drawFastHLine(4, READER_BAR - 3, progressWidth, ACCENT);
  button(0, READER_BAR, TOOL_COL, "Library"); button(TOOL_COL, READER_BAR, TOOL_COL, "Prev");
  button(2 * TOOL_COL, READER_BAR, TOOL_COL, "Next"); button(3 * TOOL_COL, READER_BAR, TOOL_COL, "Font"); button(4 * TOOL_COL, READER_BAR, TOOL_COL, wrapped ? "Source" : "Read");
  // Bottom strip: large enough for a stylus; primary navigation uses 40px buttons.
  if (!wrapped) {
    text(10, HEIGHT - 17, "< PAN", ACCENT, 1); text(WIDTH - 70, HEIGHT - 17, "PAN >", ACCENT, 1);
  }
}
bool openArticle(const String &path, bool resume) {
  savePosition(); article.close(); article = SD.open(path, FILE_READ);
  if (!article || article.isDirectory()) { error("Saved/article file not found. Retry to browse library."); return false; }
  selectedPath = path; position = {}; historyCount = 0; pan = 0;
  if (resume && prefs.getBytesLength("resume") == sizeof(Saved)) {
    Saved s{}; prefs.getBytes("resume", &s, sizeof(s));
    if (s.magic == 0x50524831 && s.size == article.size() && s.cursor.offset <= s.size &&
        s.cursor.spaces < 8 && (s.scale == 1 || s.scale == 2)) {
      position = s.cursor; fontScale = s.scale; wrapped = s.wrap; pan = s.pan;
    }
  }
  directory = path.substring(0, path.lastIndexOf('/'));
  screen = Screen::Read; markDirty(); renderArticle(); return true;
}
void resumeArticle() {
  if (prefs.getBytesLength("resume") == sizeof(Saved)) {
    Saved s{}; prefs.getBytes("resume", &s, sizeof(s)); s.path[sizeof(s.path) - 1] = 0;
    String path(s.path);
    if (s.magic == 0x50524831 && path.startsWith("/phrack/") && path.endsWith(".txt")) {
      openArticle(path, true); return;
    }
  }
  directory = "/phrack"; screen = Screen::Issues; listPage = 0; showList();
}
void previousPage() {
  if (historyCount) position = history[--historyCount];
  else {
    // Bounded RAM; after restart/history eviction, rescan to the previous page.
    reader::Cursor scan{}, previous{};
    while (scan.offset < position.offset || (scan.offset == position.offset && scan.spaces > position.spaces)) {
      previous = scan;
      auto next = calculate(scan, false);
      if (reader::equal(scan, next)) break;
      scan = next; yield();
    }
    position = previous;
  }
  markDirty(); renderArticle();
}
void mountCard(bool boot = false) {
  article.close(); SD.end();
  if (!SD.begin(board::sdCS, sdSPI, 10000000)) {
    error("SD mount failed. Use a FAT32 card; insert it, then tap Retry."); return;
  }
  if (boot) {
    text(20, bootY(310), "SD mounted", ACCENT, 1);
    for (unsigned blink = 0; blink < 5; ++blink) {
      delay(500);
      tft.fillRect(161, bootY(261), 5, 8, BG);
      delay(500);
      tft.fillRect(161, bootY(261), 5, 8, AMBER);
    }
    resumeArticle();
    return;
  }
  screen = Screen::Issues; directory = "/phrack"; listPage = 0; showList();
}
void calibrate() {
#ifdef CYD28
  constexpr int m = touch28::inset;
  const int targets[][2] = {{m, m}, {WIDTH - 1 - m, m}, {m, HEIGHT - 1 - m}};
  touch28::Point *samples[] = {&panelCal.origin, &panelCal.right, &panelCal.bottom};
  do {
    for (unsigned i = 0; i < 3; ++i) {
      tft.fillScreen(BG);
      text(16, HEIGHT / 2, "Tap each cross with the stylus", FG, 1);
      int x = targets[i][0], y = targets[i][1];
      tft.drawFastHLine(x - 8, y, 17, ACCENT);
      tft.drawFastVLine(x, y - 8, 17, ACCENT);
      while (!digitalRead(touch28::irq)) delay(10);
      delay(50);
      while (!touch28::raw(*samples[i])) delay(5);
    }
  } while (!touch28::valid(panelCal));
  while (!digitalRead(touch28::irq)) delay(10);
  prefs.putBytes("touch28", &panelCal, sizeof(panelCal));
#else
  uint16_t cal[5];
  heading("TOUCH CALIBRATION");
  text(12, 180, "Tap the corner targets", FG, 1);
  tft.calibrateTouch(cal, ACCENT, BG, 15);
  prefs.putBytes("touch", cal, sizeof(cal)); tft.setTouch(cal);
#endif
}
void tap(uint16_t x, uint16_t y) {
  if (screen == Screen::Error) { if (y >= HEIGHT - 52) mountCard(); return; }
  if (screen != Screen::Read) {
    if (y >= 42 && y < 42 + LIST_ROWS * 48) {
      unsigned i = (y - 42) / 48;
      if (i >= entryCount) return;
      if (screen == Screen::Issues) {
        directory = "/phrack/" + entries[i]; screen = Screen::Articles; listPage = 0; showList();
      } else openArticle(directory + "/" + entries[i], false);
    } else if (y >= LIST_BAR) {
      if (x < LIST_COL) {
        if (screen == Screen::Issues) resumeArticle();
        else { screen = Screen::Issues; directory = "/phrack"; listPage = 0; showList(); }
      } else if (x < 2 * LIST_COL && listPage) { --listPage; showList(PageMove::Previous); }
      else if (x >= 2 * LIST_COL && moreEntries) { ++listPage; showList(PageMove::Next); }
    }
    return;
  }
  if (y >= HEIGHT - 24) {
    if (!wrapped) {
      if (x < WIDTH / 2) pan = pan >= 12 ? pan - 12 : 0;
      else if (pan < 1000000) pan += 12;
      markDirty(); renderArticle();
    }
    return;
  }
  if (y < READER_BAR) return;
  switch (x / TOOL_COL) {
    case 0: savePosition(); article.close(); screen = Screen::Articles; listPage = 0; showList(); break;
    case 1: previousPage(); break;
    case 2:
      if ((nextPosition.offset < article.size() || nextPosition.spaces) && !reader::equal(position, nextPosition)) {
        if (historyCount == 128) {
          memmove(history, history + 1, 127 * sizeof(history[0])); --historyCount;
        }
        history[historyCount++] = position; position = nextPosition;
        markDirty(); renderArticle();
      }
      break;
    case 3: fontScale = fontScale == 2 ? 1 : 2; historyCount = 0;
      markDirty(); renderArticle(); break;
    case 4: wrapped = !wrapped; historyCount = 0; pan = 0;
      markDirty(); renderArticle(); break;
  }
}
void setup() {
  Serial.begin(115200);
  pinMode(board::boot, INPUT_PULLUP);
#ifdef CYD28
  touch28::begin();
#endif
  for (int pin : board::idleHighPins) {
    pinMode(pin, OUTPUT); digitalWrite(pin, HIGH);
  }
  pinMode(board::backlight, OUTPUT); digitalWrite(board::backlight, LOW);
  tft.init(); tft.setRotation(0); tft.setTextWrap(false);
  digitalWrite(board::backlight, HIGH);
  prefs.begin("phrack", false);
#ifdef CYD28
  if (prefs.getBytesLength("touch28") != sizeof(panelCal) ||
      prefs.getBytes("touch28", &panelCal, sizeof(panelCal)) != sizeof(panelCal) ||
      !touch28::valid(panelCal)) calibrate();
#else
  if (prefs.getBytesLength("touch") == 10) {
    uint16_t cal[5]; prefs.getBytes("touch", cal, sizeof(cal)); tft.setTouch(cal);
  } else calibrate();
#endif
  sdSPI.begin(board::sdClock, board::sdMiso, board::sdMosi, board::sdCS);
  bootScreen();
  mountCard(true);
  Serial.printf("S8N Phrack reader: %s / %dx%d\n", board::name, WIDTH, HEIGHT);
}
void loop() {
  static bool held = false, calibrated = false;
  static uint32_t lastTouch = 0, bootAt = 0;
  uint16_t x, y;
#ifdef CYD28
  touch28::Point rawPoint;
  bool touched = touch28::raw(rawPoint) && touch28::mapPoint(panelCal, rawPoint, x, y);
#else
  bool touched = tft.getTouch(&x, &y);
#endif
  if (touched) {
    lastTouch = millis();
    if (!held) { held = true; if (x < WIDTH && y < HEIGHT) tap(x, y); }
  } else if (millis() - lastTouch > 120) held = false;
  if (digitalRead(board::boot) == LOW) {
    if (!bootAt) bootAt = millis();
    if (!calibrated && millis() - bootAt > 2000) {
      savePosition(); calibrate(); calibrated = true;
      if (screen == Screen::Read) renderArticle(); else mountCard();
    }
  } else { bootAt = 0; calibrated = false; }
  if (dirty && millis() - changedAt > 3000) savePosition();
  delay(10);
}
