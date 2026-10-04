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
// Source must implement read(), peek(), seek(uint32_t). Emit receives (row, col, char).
// Only the cursor and caller's fixed-size display buffer are held in memory.
template<class Source, class Emit>
Cursor page(Source &source, Cursor cursor, unsigned rows, unsigned cols,
            bool wrap, uint32_t pan, Emit emit) {
  if (!rows || !cols || !source.seek(cursor.offset)) return cursor;
  unsigned row = 0, col = 0;
  while (row < rows) {
    int c;
    if (cursor.spaces) { c = ' '; --cursor.spaces; }
    else {
      c = source.read();
      if (c < 0) break;
      ++cursor.offset;
      if (c == '\r') continue;
      if (c == '\n') { ++row; col = 0; cursor.column = 0; continue; }
      if (c == '\t') {
        cursor.spaces = static_cast<uint8_t>(8 - cursor.column % 8 - 1);
        c = ' ';
      }
    }
    if (wrap) emit(row, col, c >= 32 && c < 127 ? char(c) : '?');
    else if (cursor.column >= pan && cursor.column - pan < cols)
      emit(row, cursor.column - pan, c >= 32 && c < 127 ? char(c) : '?');
    ++cursor.column;
    if (wrap && ++col == cols) {
      col = 0;
      ++row;
      // Consume a line ending at the right edge, avoiding a spurious blank row.
      if (!cursor.spaces) {
        if (source.peek() == '\r') { source.read(); ++cursor.offset; }
        if (source.peek() == '\n') {
          source.read(); ++cursor.offset; cursor.column = 0;
        }
      }
    }
  }
  return cursor;
}
}
