#pragma once
#include <stdint.h>
#include <stddef.h>

namespace reader {
struct Cursor {
  uint32_t offset = 0;
  uint32_t column = 0;
  uint8_t spaces = 0;
};
inline bool equal(const Cursor &a, const Cursor &b) {
  return a.offset == b.offset && a.column == b.column && a.spaces == b.spaces;
}
// Portrait at the smallest font fits 52 text columns. Buffer one word at most.
constexpr unsigned maxColumns = 52;
inline bool separator(int ch) {
  return ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n';
}

template<class Source, class Emit>
Cursor prosePage(Source &source, Cursor cursor, unsigned rows, unsigned cols, Emit emit) {
  char word[maxColumns];
  unsigned row = 0, col = 0;
  bool space = false;
  // A saved position from the character wrapper can lie inside an expanded tab.
  cursor.column += cursor.spaces;
  cursor.spaces = 0;
  while (source.peek() >= 0) {
    int ch = source.peek();
    if (separator(ch)) {
      source.read();
      ++cursor.offset;
      if (ch == '\r') continue;
      if (ch == '\n') {
        // Join conventional terminal-width prose lines. Keep blank lines,
        // short headings, and lines that introduce an indented paragraph.
        int next = source.peek();
        bool join = cursor.column >= 55 && next > ' ' &&
                    !(next >= '0' && next <= '9') && next != '-' && next != '*';
        cursor.column = 0;
        if (!join) {
          col = 0;
          if (++row == rows) return cursor;
        }
      } else {
        cursor.column += ch == '\t' ? 8 - cursor.column % 8 : 1;
      }
      space = col > 0;
      continue;
    }

    Cursor start = cursor;
    unsigned length = 0;
    while (length < cols && (ch = source.peek()) >= 0 && !separator(ch)) {
      source.read();
      word[length++] = ch >= 32 && ch < 127 ? char(ch) : '?';
      ++cursor.offset;
      ++cursor.column;
    }
    if (col + unsigned(space) + length > cols) {
      col = 0;
      space = false;
      if (++row == rows) return start;
    }
    if (space) ++col;
    for (unsigned i = 0; i < length; ++i) emit(row, col++, word[i]);
    space = false;
  }
  return cursor;
}

// Source view uses the original file columns for text, tabs, and horizontal pan.
template<class Source, class Emit>
Cursor page(Source &source, Cursor cursor, unsigned rows, unsigned cols,
            bool wrap, uint32_t pan, Emit emit) {
  if (!rows || !cols || !source.seek(cursor.offset)) return cursor;
  if (wrap) return prosePage(source, cursor, rows, cols < maxColumns ? cols : maxColumns, emit);
  unsigned row = 0;
  cursor.column += cursor.spaces;
  cursor.spaces = 0;
  while (row < rows) {
    int ch = source.read();
    if (ch < 0) break;
    ++cursor.offset;
    if (ch == '\r') continue;
    if (ch == '\n') { ++row; cursor.column = 0; continue; }
    if (ch == '\t') { cursor.column += 8 - cursor.column % 8; continue; }
    if (cursor.column >= pan && cursor.column - pan < cols)
      emit(row, cursor.column - pan, ch >= 32 && ch < 127 ? char(ch) : '?');
    ++cursor.column;
  }
  return cursor;
}
}
