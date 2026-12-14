#pragma once
#include "tracking.h"

namespace xc {
bool javaWindow(HWND hwnd);
RECT javaCaretBox(POINT position, int height, RECT monitor, UINT dpi);
struct JavaGeometry {
    RECT caret{}, viewport{};
};
Location visibleJavaCaret(JavaGeometry geometry, RECT frame);
Location javaCaret(Target t, JavaGeometry* diagnostic = nullptr);
void pumpJavaMessages();
} // namespace xc
