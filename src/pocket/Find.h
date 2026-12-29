#pragma once
#include <M5Unified.h>
namespace phoneFind {
void open(bool photo=false);
void close();
bool clearBonds();
void button();
void tick(M5Canvas&);
}
