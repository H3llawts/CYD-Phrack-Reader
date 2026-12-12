#pragma once
#include <Arduino.h>
#include "Board.h"
#include <algorithm>

// These 2.8-inch boards route the XPT2046 to a third set of pins. Clock these
// directly so the display and microSD can each keep their hardware SPI bus.
namespace touch28 {
constexpr int cs = 33, clockPin = 25, din = 32, dout = 39, irq = 36;
constexpr int inset = 18;
struct Point { int16_t x, y; };
struct Calibration { Point origin, right, bottom; };
inline void begin() {
  pinMode(cs, OUTPUT); digitalWrite(cs, HIGH);
  pinMode(clockPin, OUTPUT); digitalWrite(clockPin, LOW);
  pinMode(din, OUTPUT); pinMode(dout, INPUT); pinMode(irq, INPUT);
}
inline uint16_t convert(uint8_t command) {
  digitalWrite(cs, LOW);
  for (uint8_t mask = 0x80; mask; mask >>= 1) {
    digitalWrite(din, (command & mask) != 0);
    delayMicroseconds(1);
    digitalWrite(clockPin, HIGH);
    delayMicroseconds(1);
    digitalWrite(clockPin, LOW);
  }
  delayMicroseconds(8);
  // XPT2046 presents data on falling edges. Sample on the next rising edge.
  uint16_t sample = 0;
  for (int bit = 0; bit < 16; ++bit) {
    digitalWrite(clockPin, HIGH);
    delayMicroseconds(1);
    sample = (sample << 1) | digitalRead(dout);
    digitalWrite(clockPin, LOW);
    delayMicroseconds(1);
  }
  digitalWrite(cs, HIGH);
  return (sample >> 3) & 4095;
}
inline bool raw(Point &point) {
  if (digitalRead(irq)) return false;
  int16_t xs[5], ys[5];
  for (int i = 0; i < 5; ++i) {
    xs[i] = convert(0xD0);
    ys[i] = convert(0x90);
  }
  if (digitalRead(irq)) return false;
  std::sort(xs, xs + 5); std::sort(ys, ys + 5);
  point = {xs[2], ys[2]};
  return true;
}
inline long cross(Point a, Point b, Point origin) {
  return long(a.x - origin.x) * (b.y - origin.y) -
         long(a.y - origin.y) * (b.x - origin.x);
}
inline bool valid(const Calibration &c) {
  return labs(cross(c.right, c.bottom, c.origin)) > 1000000L;
}
inline bool mapPoint(const Calibration &c, Point point, uint16_t &x, uint16_t &y) {
  long area = cross(c.right, c.bottom, c.origin);
  if (!area) return false;
  float u = float(cross(point, c.bottom, c.origin)) / area;
  float v = float(cross(c.right, point, c.origin)) / area;
  x = constrain(lroundf(inset + u * (board::width - 1 - 2 * inset)), 0L, long(board::width - 1));
  y = constrain(lroundf(inset + v * (board::height - 1 - 2 * inset)), 0L, long(board::height - 1));
  return true;
}
}
