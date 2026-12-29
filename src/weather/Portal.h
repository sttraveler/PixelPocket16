#pragma once
#include "Form.h"
#include <Arduino.h>

namespace provisioning {
constexpr char setupKey[] = "12345678";
const char* apName();
bool startPortal();
void stopPortal();
bool pollPortal(Credentials& result);
uint32_t pageViews();
}
