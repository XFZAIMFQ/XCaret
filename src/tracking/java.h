#pragma once
#include "tracking.h"

namespace xc {
bool javaWindow(HWND hwnd);
RECT javaCaretBox(POINT position, int height, RECT monitor, UINT dpi);
Location javaCaret(Target t);
void pumpJavaMessages();
} // namespace xc
