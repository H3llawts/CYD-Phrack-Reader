#include "Reader.h"
#include "IssueOrder.h"
#include <algorithm>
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
void checkIssuePages() {
  std::vector<std::string> card = {"phrack01", "phrack10", "phrack02", "phrack20",
    "phrack03", "phrack30", "phrack04", "phrack05", "phrack06", "phrack07",
    "phrack08", "phrack09", "phrack11", "phrack12", "phrack100"};
  std::string names[7];
  unsigned count = 0;
  auto page = [&](std::string boundary, bool backwards) {
    count = 0;
    bool overflow = false;
    for (const auto &name : card)
      if (issues::collect(names, count, name, boundary, backwards)) overflow = true;
    if (backwards) std::reverse(names, names + count);
    return overflow;
  };
  assert(page("", false));
  assert(count == 7 && names[0] == "phrack01" && names[6] == "phrack07");
  assert(page(names[6], false));
  std::vector<std::string> middle = {"phrack08", "phrack09", "phrack10", "phrack11",
    "phrack12", "phrack20", "phrack30"};
  assert(count == 7 && std::equal(middle.begin(), middle.end(), names));
  assert(!page(names[6], false) && count == 1 && names[0] == "phrack100");
  assert(page(names[0], true) && count == 7 && std::equal(middle.begin(), middle.end(), names));
  assert(!page(names[0], true) && count == 7 && names[0] == "phrack01" && names[6] == "phrack07");
  assert(issues::compare("Phrack9", "phrack010") < 0);
  assert(issues::compare("phrack2", "phrack02") != 0);
}

int main() {
  checkIssuePages();
  Source s{"1234\r\n\nAB\tZ\nEOF"}; reader::Cursor p{};
  auto out = render(s, p, 2, 4);
  assert(out[0] == "1234" && out[1] == "    " && p.offset == 7);
  out = render(s, p, 2, 4); assert(out[0] == "AB Z" && out[1] == "EOF ");
  auto end = p; render(s, p, 1, 4); assert(reader::equal(p, end));

  Source prose{"   Alpha beta gamma\r\n\r\n0123456789\n"};
  p = {};
  out = render(prose, p, 1, 7); assert(out[0] == "Alpha  ");
  auto resume = p;
  out = render(prose, p, 3, 7);
  assert(out[0] == "beta   " && out[1] == "gamma  " && out[2] == "       ");
  assert(render(prose, resume, 3, 7) == out && reader::equal(p, resume));
  out = render(prose, p, 2, 7);
  assert(out[0] == "0123456" && out[1] == "789    " && p.offset == prose.data.size());
  Source hardLines{std::string(52, 'a') + " end\r\nnext line\n\n" + "  New paragraph"};
  p = {}; out = render(hardLines, p, 4, 52);
  assert(out[0] == std::string(52, 'a') && out[1].substr(0, 13) == "end next line");
  assert(out[2] == std::string(52, ' ') && out[3].substr(0, 13) == "New paragraph");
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
  std::cout << "PASS: word wrap, terminal-width reflow, CRLF, blank lines, tabs, resume, EOF, pan, 2MiB file\n";
}
