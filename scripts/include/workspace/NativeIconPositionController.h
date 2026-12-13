#pragma once

// Single writer of desktop icon positions (M02-T07). Pure logic over IShellPort.
//
// Rules (WINDOWS_SHELL_INTEGRATION §3-§4, D-011, D-008, TEST §4):
//  - Feature flag off: no shell call at all.
//  - Auto-arrange on: no write (PreconditionFailed).
//  - Only positions inside the visible desktop area are written; others are refused.
//  - Each write is verified by reading the position back. Within tolerance -> Ok.
//    A mismatch with align-to-grid on is reported as GridSnapped (not a write failure).
//    Any other mismatch -> VerifyMismatch.
//  - After `abortAfterConsecutiveFailures` shell-call failures in a row, the rest of the
//    batch is Aborted and no further shell calls are made.
//  - Every command yields exactly one result.

#include "workspace/ShellPort.h"
#include "workspace/ShellStateReconciler.h"

#include <cstdint>
#include <string>
#include <vector>

namespace motiva::workspace {

enum class WriteOutcome {
    Ok,
    GridSnapped,
    VerifyMismatch,
    ShellCallFailed,
    OutOfVisibleArea,
    PreconditionFailed,
    NotReady,
    Aborted,
    FeatureDisabled
};

const char* toString(WriteOutcome o);

struct WriteResult {
    std::string key;
    WriteOutcome outcome = WriteOutcome::FeatureDisabled;
    ShellPoint target{};
    ShellPoint observed{};
    bool observedKnown = false;
    std::int32_t hr = 0;
};

struct ApplyOptions {
    bool featureEnabled = false;            // workspace/enabled; default off
    int abortAfterConsecutiveFailures = 3;
    int toleranceShellPx = 2;
};

class NativeIconPositionController {
public:
    explicit NativeIconPositionController(IShellPort& port);

    std::vector<WriteResult> apply(const std::vector<ReconcileWrite>& batch, const ApplyOptions& options);

private:
    IShellPort& m_port;
};

} // namespace motiva::workspace
