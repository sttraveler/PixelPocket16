#pragma once
#include <Arduino.h>
namespace weatherApp {
void open(bool silent=false);
bool provisioned();
bool credentials(char*,char*);
int32_t zoneOffset();
bool radioIdle();
bool isRaining();
// Last successful observation for the lake, independent of a forecast page's lifetime.
struct LakeFix { int64_t utc; int32_t offset; int code; };
LakeFix lakeFix();
void close();
void refresh();
void invalidate();
void draw();

struct Day {
  char date[11];
  int code, low, high, rain, wind;
};
struct Forecast {
  Day day[2];
  int32_t offset;
  int64_t updated;
};
struct View {
  char status[24], ap[20], key[12], label[18];
  Forecast forecast;
  bool setup;
  uint32_t generation;
};
bool snapshot(View& v);
}
