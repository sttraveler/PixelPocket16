#pragma once
#include <M5Unified.h>
#include "Art.h"
namespace arcade {
constexpr int count=7;
void open(int);
void close();
void lakeSample(float ax,float az,float gx,float gz,uint32_t now);
int lakeEntries();
void resumeAfter(uint32_t elapsed);
void tick(M5Canvas&,float gx,float gy,float shake);
}
