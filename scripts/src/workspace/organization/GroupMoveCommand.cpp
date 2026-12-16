#include "workspace/organization/GroupMoveCommand.h"

#include <optional>
#include <utility>

namespace motiva::workspace::organization {

const char* toString(MemberStatus status)
{
    switch (status) {
    case MemberStatus::Placed: return "placed";
    case MemberStatus::Failed: return "failed";
    case MemberStatus::Missing: return "missing";
    }
    return "unknown";
}

const char* toString(MemberReason reason)
{
    switch (reason) {
    case MemberReason::None: return "none";
    case MemberReason::OutOfBounds: return "out-of-bounds";
    case MemberReason::NoKey: return "no-key";
    case MemberReason::NoResult: return "no-result";
    case MemberReason::WriteFailed: return "write-failed";
    }
    return "unknown";
}

bool GroupMoveResult::partial() const
{
    for (const MemberOutcome& m : members) {
        if (m.status != MemberStatus::Placed) return true;
    }
    return false;
}

std::size_t GroupMoveResult::placedCount() const
{
    std::size_t n = 0;
    for (const MemberOutcome& m : members) n += m.status == MemberStatus::Placed ? 1 : 0;
    return n;
}

std::size_t GroupMoveResult::failedCount() const
{
    std::size_t n = 0;
    for (const MemberOutcome& m : members) n += m.status == MemberStatus::Failed ? 1 : 0;
    return n;
}

std::size_t GroupMoveResult::missingCount() const
{
    std::size_t n = 0;
    for (const MemberOutcome& m : members) n += m.status == MemberStatus::Missing ? 1 : 0;
    return n;
}

bool RevertOutcome::partial() const
{
    for (const MemberOutcome& m : members) {
        if (m.status != MemberStatus::Placed) return true;
    }
    return false;
}

namespace {

bool inBounds(const WorkspaceBounds& bounds, WorkspacePoint p)
{
    return p.x >= bounds.minX && p.x <= bounds.maxX && p.y >= bounds.minY && p.y <= bounds.maxY;
}

bool isWrittenOk(WriteOutcome o)
{
    return o == WriteOutcome::Ok || o == WriteOutcome::GridSnapped;
}

// Matches writer results to batch commands by key. Returns the first unused result for `key`.
std::optional<WriteResult> takeResult(const std::vector<WriteResult>& results, std::vector<bool>& used,
                                      const std::string& key)
{
    for (std::size_t i = 0; i < results.size(); ++i) {
        if (!used[i] && results[i].key == key) {
            used[i] = true;
            return results[i];
        }
    }
    return std::nullopt;
}

// Sends one batch and fills the outcome of every sent member from the writer's results.
// `pending` holds the members already marked as sent, in batch order.
void settleSent(IPositionWriter& writer, const ApplyOptions& options, const std::vector<ReconcileWrite>& batch,
                std::vector<MemberOutcome*>& pending)
{
    const std::vector<WriteResult> results = writer.apply(batch, options);
    std::vector<bool> used(results.size(), false);
    for (std::size_t i = 0; i < batch.size(); ++i) {
        MemberOutcome& m = *pending[i];
        const std::optional<WriteResult> r = takeResult(results, used, batch[i].key);
        if (!r) {
            m.status = MemberStatus::Failed;
            m.reason = MemberReason::NoResult;
            continue;
        }
        m.writeOutcome = r->outcome;
        if (isWrittenOk(r->outcome)) {
            m.status = MemberStatus::Placed;
            m.reason = MemberReason::None;
        } else {
            m.status = MemberStatus::Failed;
            m.reason = MemberReason::WriteFailed;
        }
    }
}

} // namespace

GroupMoveCommand::GroupMoveCommand(const CoordinateEngine& engine, IPositionWriter& writer, ApplyOptions options)
    : m_engine(engine), m_writer(writer), m_options(options)
{
}

GroupMoveResult GroupMoveCommand::move(const SmartGroupManager& groups, SmartGroupId group,
                                       WorkspacePoint anchorTarget, const WorkspaceSnapshot& snapshot)
{
    GroupMoveResult out;
    out.record.group = group;

    const auto isKnown = [&snapshot](ItemId item) { return snapshot.count(item) != 0; };
    const GroupResolution resolved = groups.resolve(group, anchorTarget, isKnown);
    if (!resolved.ok()) {
        out.error = resolved.error;
        return out;
    }

    const WorkspaceBounds& bounds = m_engine.config().bounds;
    std::vector<ReconcileWrite> batch;
    std::vector<MemberOutcome*> pending;  // parallel to batch; points into out.members (sized below)
    std::vector<RevertEntry> sentEntries;

    out.members.reserve(resolved.members.size());
    for (const ResolvedMember& rm : resolved.members) {
        MemberOutcome m;
        m.item = rm.item;
        m.target = rm.position;

        if (!rm.present) {
            m.status = MemberStatus::Missing;
            m.reason = MemberReason::None;
            out.members.push_back(m);
            continue;
        }

        const KnownItem& known = snapshot.at(rm.item);
        if (known.key.empty()) {
            m.status = MemberStatus::Failed;
            m.reason = MemberReason::NoKey;
            out.members.push_back(m);
            continue;
        }
        if (!inBounds(bounds, rm.position)) {
            // Not clamped: a clamp would move the member to a place the group layout did not ask for.
            m.status = MemberStatus::Failed;
            m.reason = MemberReason::OutOfBounds;
            out.members.push_back(m);
            continue;
        }

        m.sent = true;
        out.members.push_back(m);
        batch.push_back(ReconcileWrite{known.key, m_engine.toShell(rm.position)});
        RevertEntry entry;
        entry.item = rm.item;
        entry.key = known.key;
        entry.previousWorkspace = known.position;
        entry.previousShell = m_engine.toShell(known.position);
        sentEntries.push_back(entry);
    }

    // Index the sent members (their order in `out.members` matches `batch`).
    if (!batch.empty()) {
        for (MemberOutcome& m : out.members) {
            if (m.sent) pending.push_back(&m);
        }
        settleSent(m_writer, m_options, batch, pending);
    }

    out.record.entries = std::move(sentEntries);
    out.error = GroupError::None;
    return out;
}

RevertOutcome GroupMoveCommand::revert(const MoveRecord& record)
{
    RevertOutcome out;
    if (record.entries.empty()) return out;

    std::vector<ReconcileWrite> batch;
    batch.reserve(record.entries.size());
    out.members.reserve(record.entries.size());
    for (const RevertEntry& e : record.entries) {
        MemberOutcome m;
        m.item = e.item;
        m.target = e.previousWorkspace;
        m.sent = true;
        out.members.push_back(m);
        batch.push_back(ReconcileWrite{e.key, e.previousShell});
    }

    std::vector<MemberOutcome*> pending;
    pending.reserve(out.members.size());
    for (MemberOutcome& m : out.members) pending.push_back(&m);
    settleSent(m_writer, m_options, batch, pending);
    return out;
}

} // namespace motiva::workspace::organization
