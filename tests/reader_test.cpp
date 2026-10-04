#include "Reader.h"
#include <cassert>
#include <string>
#include <vector>
#include <iostream>
struct Source {
  std::string data; size_t pos = 0;
  explicit Source(std::string value) : data(value) {}
  bool seek(uint32_t p) { pos = p; return p <= data.size(); }
  int read() { return pos < data.size() ? static_cast<unsigned char>(data[pos++]) : -1; }
  int peek() { return pos < data.size() ? static_cast<unsigned char>(data[pos]) : -1; }
};
std::vector<std::string> render(Source &s, reader::Cursor &p, unsigned rows, unsigned cols, bool wrap = true, unsigned pan = 0) {
  std::vector<std::string> out(rows, std::string(cols, ' '));
  p = reader::page(s, p, rows, cols, wrap, pan,
    [&](unsigned r, unsigned c, char ch) { assert(r < rows && c < cols); out[r][c] = ch; });
  return out;
}
int main() {
  Source s{"1234\r\n\nAB\tZ\nEOF"}; reader::Cursor p{};
  auto out = render(s, p, 2, 4);
  assert(out[0] == "1234" && out[1] == "    " && p.offset == 7);
  out = render(s, p, 1, 4); assert(out[0] == "AB  " && p.spaces == 4);
  auto saved = p;
  out = render(s, p, 1, 4); assert(out[0] == "    " && p.spaces == 0);
  out = render(s, p, 2, 4); assert(out[0] == "Z   " && out[1] == "EOF ");
  auto end = p; render(s, p, 1, 4); assert(reader::equal(p, end));
  out = render(s, saved, 1, 4); assert(out[0] == "    ");
  Source source{"\tABCD\r\n0123456789\n"}; p = {};
  out = render(source, p, 2, 4, false, 8);
  assert(out[0] == "ABCD" && out[1] == "89  " && p.offset == source.data.size());
  Source empty{""}; p = {}; render(empty, p, 2, 4); assert(p.offset == 0);
  Source huge{std::string(2 * 1024 * 1024, 'X') + "\nend"}; p = {};
  size_t consumed = 0;
  while (p.offset < huge.data.size()) {
    auto before = p; out = render(huge, p, 22, 26);
    assert(!reader::equal(before, p)); ++consumed;
  }
  assert(consumed > 3000);
  p = {}; out = render(huge, p, 1, 26, false, 2000000);
  assert(out[0] == std::string(26, 'X') && p.offset == 2 * 1024 * 1024 + 1);
  std::cout << "PASS: CRLF, blank lines, tabs across pages, resume, EOF, pan, 2MiB file\n";
}
