#pragma once
#include "tracking.h"

namespace xc {
bool javaWindow(HWND hwnd);
Location javaCaret(Target t);
void pumpJavaMessages();
} // namespace xc
