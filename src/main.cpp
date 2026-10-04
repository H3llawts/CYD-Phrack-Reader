#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Preferences.h>
#include <TFT_eSPI.h>
#include "Board.h"
#include "Reader.h"

TFT_eSPI tft;
SPIClass sdSPI(VSPI);
Preferences prefs;
File article;
constexpr uint16_t BG = 0x0841, FG = 0xBFF7, ACCENT = 0x07E0;
constexpr int WIDTH = 320, HEIGHT = 480, TOP = 36, BOTTOM = 396;
constexpr unsigned LIST_ROWS = 7;
enum class Screen { Issues, Articles, Read, Error };
Screen screen = Screen::Issues;
String directory = "/phrack", selectedPath;
String entries[LIST_ROWS];
unsigned listPage = 0, entryCount = 0;
bool moreEntries = false, wrapped = true, dirty = false;
uint8_t fontScale = 2;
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
  tft.drawRect(x, y, w, 40, ACCENT);
  text(x + 5, y + 13, s, FG, 1);
}
String leaf(const String &path) { return path.substring(path.lastIndexOf('/') + 1); }
void heading(const String &title) {
  tft.fillScreen(BG); text(8, 10, title.substring(0, 25), ACCENT);
  tft.drawFastHLine(0, 32, WIDTH, ACCENT);
}
void error(const String &message) {
  article.close(); screen = Screen::Error; dirty = false;
  heading("S8N // PHRACK");
  tft.setTextWrap(true); text(8, 65, message, FG, 1); tft.setTextWrap(false);
  button(8, 428, 304, "Retry SD / library");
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
void showList() {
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
    if (index++ < listPage * LIST_ROWS) continue;
    if (entryCount == LIST_ROWS) { moreEntries = true; break; }
    entries[entryCount++] = name;
    yield();
  }
  dir.close();
  for (unsigned i = 0; i < entryCount; ++i) {
    int y = 42 + i * 48;
    tft.drawRect(4, y, 312, 44, 0x3246);
    text(10, y + 15, entries[i].substring(0, 25), FG, 2);
  }
  if (!entryCount) text(8, 65, "No entries. See SD setup.", FG, 1);
  text(8, 390, "Page " + String(listPage + 1), ACCENT, 1);
  button(4, 430, 100, screen == Screen::Issues ? "Resume" : "Issues");
  button(110, 430, 100, "Previous"); button(216, 430, 100, "Next");
}
struct SDSource {
  File &file;
  explicit SDSource(File &f) : file(f) {}
  uint8_t buffer[512];
  size_t index = 0, count = 0;
  bool refill() {
    if (index < count) return true;
    yield();
    count = file.read(buffer, sizeof(buffer)); index = 0;
    return count > 0 && count <= sizeof(buffer);
  }
  int read() { return refill() ? buffer[index++] : -1; }
  int peek() { return refill() ? buffer[index] : -1; }
  bool seek(uint32_t offset) { index = count = 0; return file.seek(offset); }
};
unsigned rows() { return (BOTTOM - TOP) / (8 * fontScale); }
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
    text(4, TOP + r * 8 * fontScale, cells[r], FG, fontScale);
  }
  uint32_t percent = article.size() ? uint64_t(position.offset) * 100 / article.size() : 0;
  text(4, 399, String(percent) + "% " + (wrapped ? "WRAP" : "SOURCE") +
    " x=" + String(pan) + (nextPosition.offset >= article.size() && !nextPosition.spaces ? " END" : ""), ACCENT, 1);
  button(0, 414, 64, "Library"); button(64, 414, 64, "Prev");
  button(128, 414, 64, "Next"); button(192, 414, 64, "Font"); button(256, 414, 64, "Mode");
  // Bottom strip: large enough for a stylus; primary navigation uses 40px buttons.
  text(10, 463, "< PAN", ACCENT, 1); text(250, 463, "PAN >", ACCENT, 1);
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
void mountCard() {
  article.close(); SD.end();
  if (!SD.begin(board::sdCS, sdSPI, 10000000)) {
    error("SD mount failed. Use a FAT32 card; insert it, then tap Retry."); return;
  }
  screen = Screen::Issues; directory = "/phrack"; listPage = 0; showList();
}
void calibrate() {
  uint16_t cal[5];
  heading("TOUCH CALIBRATION");
  text(12, 180, "Tap the corner targets", FG, 1);
  tft.calibrateTouch(cal, ACCENT, BG, 15);
  prefs.putBytes("touch", cal, sizeof(cal)); tft.setTouch(cal);
}
void tap(uint16_t x, uint16_t y) {
  if (screen == Screen::Error) { if (y >= 428) mountCard(); return; }
  if (screen != Screen::Read) {
    if (y >= 42 && y < 42 + LIST_ROWS * 48) {
      unsigned i = (y - 42) / 48;
      if (i >= entryCount) return;
      if (screen == Screen::Issues) {
        directory = "/phrack/" + entries[i]; screen = Screen::Articles; listPage = 0; showList();
      } else openArticle(directory + "/" + entries[i], false);
    } else if (y >= 430) {
      if (x < 106) {
        if (screen == Screen::Issues) resumeArticle();
        else { screen = Screen::Issues; directory = "/phrack"; listPage = 0; showList(); }
      } else if (x < 212 && listPage) { --listPage; showList(); }
      else if (x >= 212 && moreEntries) { ++listPage; showList(); }
    }
    return;
  }
  if (y >= 456) {
    if (!wrapped) {
      if (x < 160) pan = pan >= 12 ? pan - 12 : 0;
      else if (pan < 1000000) pan += 12;
      markDirty(); renderArticle();
    }
    return;
  }
  if (y < 414) return;
  switch (x / 64) {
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
    case 3: fontScale = fontScale == 2 ? 1 : 2; position = {}; historyCount = 0;
      markDirty(); renderArticle(); break;
    case 4: wrapped = !wrapped; position = {}; historyCount = 0; pan = 0;
      markDirty(); renderArticle(); break;
  }
}
void setup() {
  Serial.begin(115200);
  pinMode(board::boot, INPUT_PULLUP);
  for (int pin : {15, 33, board::sdCS, board::externalSpiCS, board::audioEnable, 22, 16, 17}) {
    pinMode(pin, OUTPUT); digitalWrite(pin, HIGH);
  }
  pinMode(board::backlight, OUTPUT); digitalWrite(board::backlight, LOW);
  tft.init(); tft.setRotation(0); tft.setTextWrap(false);
  digitalWrite(board::backlight, HIGH);
  prefs.begin("phrack", false);
  if (prefs.getBytesLength("touch") == 10) {
    uint16_t cal[5]; prefs.getBytes("touch", cal, sizeof(cal)); tft.setTouch(cal);
  } else calibrate();
  sdSPI.begin(board::sdClock, board::sdMiso, board::sdMosi, board::sdCS);
  mountCard();
  if (screen != Screen::Error) resumeArticle();
  Serial.println("S8N Phrack reader: E32R35T / ST7796 / HSPI touch / VSPI SD");
}
void loop() {
  static bool held = false, calibrated = false;
  static uint32_t lastTouch = 0, bootAt = 0;
  uint16_t x, y;
  if (tft.getTouch(&x, &y)) {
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
