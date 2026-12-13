#include "workspace/NativeIconPositionController.h"

#include <cstdlib>

namespace motiva::workspace {

const char* toString(WriteOutcome o)
{
    switch (o) {
    case WriteOutcome::Ok: return "Ok";
    case WriteOutcome::GridSnapped: return "GridSnapped";
    case WriteOutcome::VerifyMismatch: return "VerifyMismatch";
    case WriteOutcome::ShellCallFailed: return "ShellCallFailed";
    case WriteOutcome::OutOfVisibleArea: return "OutOfVisibleArea";
    case WriteOutcome::PreconditionFailed: return "PreconditionFailed";
    case WriteOutcome::NotReady: return "NotReady";
    case WriteOutcome::Aborted: return "Aborted";
    case WriteOutcome::FeatureDisabled: return "FeatureDisabled";
    }
    return "Unknown";
}

namespace {

bool insideVisible(ShellPoint p, const DesktopMetrics& d)
{
    return p.x >= d.origin.x && p.y >= d.origin.y
        && p.x < d.origin.x + d.width && p.y < d.origin.y + d.height;
}

bool withinTolerance(ShellPoint a, ShellPoint b, int tolerance)
{
    return std::abs(a.x - b.x) <= tolerance && std::abs(a.y - b.y) <= tolerance;
}

WriteResult resultFor(const ReconcileWrite& cmd, WriteOutcome outcome)
{
    WriteResult r;
    r.key = cmd.key;
    r.target = cmd.target;
    r.outcome = outcome;
    return r;
}

} // namespace

NativeIconPositionController::NativeIconPositionController(IShellPort& port)
    : m_port(port)
{
}

std::vector<WriteResult> NativeIconPositionController::apply(const std::vector<ReconcileWrite>& batch,
                                                             const ApplyOptions& options)
{
    std::vector<WriteResult> results;
    results.reserve(batch.size());

    // Gate 1: feature flag off means no shell call at all.
    if (!options.featureEnabled) {
        for (const ReconcileWrite& cmd : batch) {
            results.push_back(resultFor(cmd, WriteOutcome::FeatureDisabled));
        }
        return results;
    }

    // Gate 2: preconditions. Auto-arrange on means Explorer would overwrite any write.
    if (m_port.autoArrangeEnabled()) {
        for (const ReconcileWrite& cmd : batch) {
            results.push_back(resultFor(cmd, WriteOutcome::PreconditionFailed));
        }
        return results;
    }

    const DesktopMetrics metrics = m_port.desktopMetrics();
    const bool alignToGrid = m_port.alignToGridEnabled();
    int consecutiveFailures = 0;
    bool aborted = false;

    for (const ReconcileWrite& cmd : batch) {
        if (aborted) {
            results.push_back(resultFor(cmd, WriteOutcome::Aborted));
            continue;
        }
        if (!insideVisible(cmd.target, metrics)) {
            results.push_back(resultFor(cmd, WriteOutcome::OutOfVisibleArea));
            continue;
        }

        const ShellCallResult written = m_port.writePosition(cmd.key, cmd.target);
        if (written.status == ShellStatus::NotReady) {
            results.push_back(resultFor(cmd, WriteOutcome::NotReady));
            aborted = true;  // the view is missing: writing further is pointless
            continue;
        }
        if (written.status != ShellStatus::Ok) {
            WriteResult r = resultFor(cmd, WriteOutcome::ShellCallFailed);
            r.hr = written.hr;
            results.push_back(r);
            if (++consecutiveFailures >= options.abortAfterConsecutiveFailures) {
                aborted = true;
            }
            continue;
        }
        consecutiveFailures = 0;

        // Verify by reading back.
        WriteResult r = resultFor(cmd, WriteOutcome::VerifyMismatch);
        ShellPoint observed{};
        bool known = false;
        const ShellCallResult read = m_port.readPosition(cmd.key, observed, known);
        r.observed = observed;
        r.observedKnown = known && read.status == ShellStatus::Ok;
        r.hr = read.hr;

        if (r.observedKnown && withinTolerance(observed, cmd.target, options.toleranceShellPx)) {
            r.outcome = WriteOutcome::Ok;
        } else if (r.observedKnown && alignToGrid) {
            // Explorer snapped to its grid. Reported distinctly, not as a failure (U2).
            r.outcome = WriteOutcome::GridSnapped;
        }
        results.push_back(r);
    }

    return results;
}

} // namespace motiva::workspace
