#pragma once
#include "tracking.h"
#include <mutex>
#include <memory>

namespace xc {
// One outstanding accessibility lookup. A slow provider must not block the UI.
class Automation {
    struct State;
    std::shared_ptr<State> state;

  public:
    Automation();
    ~Automation();
    void request(Target t, unsigned epoch);
    Location result(Target t, unsigned epoch);
};
struct JavaGeometry;
Location accessibleCaret(Target t, JavaGeometry* diagnostic = nullptr);
Location visibleCodeCaret(Location caret, RECT edit);
RECT textViewport(RECT focus, RECT element, RECT frame);
Location serialStart(RECT edit, UINT dpi);
Location msaaCaret(Target t);
} // namespace xc
