// Stands in for Arduino's Wire in the PC tests. The test says what is at the other end.
#pragma once
#include <stddef.h>
#include <stdint.h>
struct TwoWire {
  int sda = -1, scl = -1, begins = 0; bool on = false;
  bool begin(int data, int clock, uint32_t) { if (on) return false; on = true; begins++; sda = data; scl = clock; return true; }
  bool end() { on = false; return true; }
  uint8_t address = 0, out[32], in[32]; int outN = 0, inN = 0, inAt = 0;
  bool (*written)(uint8_t address, uint8_t *d, int n) = nullptr;     // false: nobody answered
  int (*read_)(uint8_t address, uint8_t *d, int n) = nullptr;        // how many bytes came
  void beginTransmission(uint8_t a) { address = a; outN = 0; }
  size_t write(const uint8_t *d, size_t n) { for (size_t i = 0; i < n && outN < 32; i++) out[outN++] = d[i]; return n; }
  uint8_t endTransmission() { return written(address, out, outN) ? 0 : 2; }
  uint8_t requestFrom(uint8_t a, uint8_t n) { inAt = 0; inN = read_(a, in, n); return (uint8_t)inN; }
  int read() { return inAt < inN ? in[inAt++] : -1; }
};
