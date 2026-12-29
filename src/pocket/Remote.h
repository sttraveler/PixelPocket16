#pragma once
#include <M5Unified.h>
namespace pocket { namespace remote {
void enter(bool legacyOn);
void close();
void button();
void render(M5Canvas& canvas);
void dump();
void probe();
} }
