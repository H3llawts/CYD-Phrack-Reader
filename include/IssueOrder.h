#pragma once
#include <string.h>

namespace issues {
inline bool digit(char c) { return c >= '0' && c <= '9'; }
inline char fold(char c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c; }

// Compare digit runs by significant length and digits, without integer overflow.
inline int compare(const char *left, const char *right) {
  const char *a = left, *b = right;
  while (*a && *b) {
    if (digit(*a) && digit(*b)) {
      while (*a == '0') ++a;
      while (*b == '0') ++b;
      const char *ae = a, *be = b;
      while (digit(*ae)) ++ae;
      while (digit(*be)) ++be;
      if (ae - a != be - b) return ae - a < be - b ? -1 : 1;
      int difference = memcmp(a, b, ae - a);
      if (difference) return difference;
      a = ae;
      b = be;
    } else {
      int difference = static_cast<unsigned char>(fold(*a++)) -
                       static_cast<unsigned char>(fold(*b++));
      if (difference) return difference;
    }
  }
  if (*a || *b) return *a ? 1 : -1;
  return strcmp(left, right);  // Stable tie-break for alternate padding or case.
}

// Retain the nearest page of names on the requested side of the boundary.
// Reverse scans are collected nearest-first and reversed once for display.
template<class Name, unsigned N>
bool collect(Name (&page)[N], unsigned &count, const Name &name,
             const Name &boundary, bool backwards) {
  if (boundary.length()) {
    int side = compare(name.c_str(), boundary.c_str());
    if (backwards ? side >= 0 : side <= 0) return false;
  }
  bool full = count == N;
  unsigned at = 0;
  while (at < count) {
    int order = compare(name.c_str(), page[at].c_str());
    if (backwards ? order > 0 : order < 0) break;
    ++at;
  }
  if (at < N) {
    if (!full) ++count;
    for (unsigned i = count - 1; i > at; --i) page[i] = page[i - 1];
    page[at] = name;
  }
  return full;
}
}
