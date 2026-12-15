#pragma once

// Port between the pure workspace core and the Windows desktop (M02-T07). Pure C++ (D-007):
// no Win32 or COM here. The native implementation lives in NativeDesktopPort.*.
// The controller depends only on this interface, so it can be tested with a fake port.

#include "workspace/ShellStateReconciler.h"
#include "workspace/Types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace motiva::workspace {

enum class ShellStatus {
    Ok,
    NotReady,         // desktop folder view missing or not yet available
    AccessDenied,     // shell returned E_ACCESSDENIED
    CallFailed        // any other shell failure (HRESULT in `hr`)
};

struct ShellCallResult {
    ShellStatus status = ShellStatus::Ok;
    std::int32_t hr = 0;   // HRESULT value when status != Ok (0 otherwise)
};

// The visible desktop area in shell px. Writes outside it are refused (D-011).
struct DesktopMetrics {
    ShellPoint origin{};
    int width = 0;
    int height = 0;
};

class IShellPort {
public:
    virtual ~IShellPort() = default;

    virtual ShellCallResult snapshot(std::vector<ShellItemSnapshot>& out) = 0;
    virtual ShellCallResult readPosition(const std::string& key, ShellPoint& out, bool& known) = 0;
    // Writes one position. Returns after the shell call; verification is done by the controller.
    virtual ShellCallResult writePosition(const std::string& key, ShellPoint target) = 0;

    virtual bool autoArrangeEnabled() = 0;
    virtual bool alignToGridEnabled() = 0;
    virtual DesktopMetrics desktopMetrics() = 0;
};

} // namespace motiva::workspace
