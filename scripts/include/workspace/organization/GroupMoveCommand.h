#pragma once

// M04-T05: group move command. Pure C++: no Qt GUI, no Win32, no shell writes. The only write path
// is an IPositionWriter (the position controller in production, a fake in tests).
//
// Rules:
//  - One move builds ONE batch (std::vector<ReconcileWrite>, the batch type the position controller
//    already takes) with one target per group member. The anchor target is given by the caller; each
//    member's target is anchorTarget + its offset (SmartGroupManager::resolve), in workspace units,
//    then converted to shell px by CoordinateEngine.
//  - Members are never silently dropped. Each member gets exactly one MemberOutcome:
//      Placed   - the controller reported Ok or GridSnapped (GridSnapped is not a write failure).
//      Failed   - outside the workspace bounds (not sent), no identity key (not sent), no result
//                 returned by the controller, or any other WriteOutcome.
//      Missing  - the workspace does not know the item (not sent).
//  - The batch result is partial() when any member is not Placed. A group with all members Placed is
//    not partial.
//  - Unknown group: GroupError::UnknownGroup, nothing is sent, the writer is not called.
//  - Pre-move positions are kept in the MoveRecord (workspace and shell px) for every member that was
//    sent to the writer, so revert() can restore them. Members that were never sent are not reverted.
//  - Groups are metadata only: a move does not change the anchor or any offset.

#include "workspace/CoordinateEngine.h"
#include "workspace/NativeIconPositionController.h"
#include "workspace/ShellStateReconciler.h"
#include "workspace/Types.h"
#include "workspace/WorkspaceModel.h"
#include "workspace/organization/SmartGroupManager.h"

#include <cstddef>
#include <map>
#include <string>
#include <vector>

namespace motiva::workspace::organization {

// The only write path. NativeIconPositionController has this shape; tests use a fake.
class IPositionWriter {
public:
    virtual ~IPositionWriter() = default;
    // One result per command in `batch`. Called once per move (never with an empty batch).
    virtual std::vector<WriteResult> apply(const std::vector<ReconcileWrite>& batch,
                                           const ApplyOptions& options) = 0;
};

// What the workspace knows about an item right now. Items absent from the snapshot are Missing.
struct KnownItem {
    std::string key;            // identity key used by the position controller; empty = cannot write
    WorkspacePoint position{};  // current workspace position (pre-move)
};
using WorkspaceSnapshot = std::map<ItemId, KnownItem>;

enum class MemberStatus {
    Placed,
    Failed,
    Missing
};

const char* toString(MemberStatus status);

enum class MemberReason {
    None,
    OutOfBounds,     // target outside the workspace bounds; not sent, not clamped
    NoKey,           // the item has no identity key, so it cannot be written; not sent
    NoResult,        // the writer returned no result for this member's key
    WriteFailed      // the writer reported a WriteOutcome other than Ok / GridSnapped
};

const char* toString(MemberReason reason);

struct MemberOutcome {
    ItemId item = 0;
    MemberStatus status = MemberStatus::Missing;
    MemberReason reason = MemberReason::None;
    WorkspacePoint target{};            // workspace target (anchor + offset)
    bool sent = false;                  // true when the item was in the batch
    WriteOutcome writeOutcome = WriteOutcome::FeatureDisabled;  // valid only when sent
};

// Pre-move position of one sent member. Used by revert().
struct RevertEntry {
    ItemId item = 0;
    std::string key;
    WorkspacePoint previousWorkspace{};
    ShellPoint previousShell{};
};

// Batch record kept after a move so the move can be reverted.
struct MoveRecord {
    SmartGroupId group = 0;
    std::vector<RevertEntry> entries;  // one per member sent to the writer, group order
};

struct GroupMoveResult {
    GroupError error = GroupError::None;
    std::vector<MemberOutcome> members;  // one per group member, insertion order; never dropped
    MoveRecord record;                   // pre-move positions; valid when error == None

    bool ok() const { return error == GroupError::None; }
    // True when at least one member is not Placed. Failed and Missing members are reported, not lost.
    bool partial() const;
    std::size_t placedCount() const;
    std::size_t failedCount() const;
    std::size_t missingCount() const;
};

struct RevertOutcome {
    std::vector<MemberOutcome> members;  // one per record entry, in record order
    bool partial() const;
};

class GroupMoveCommand {
public:
    // `engine` converts workspace targets to shell px and supplies the bounds.
    GroupMoveCommand(const CoordinateEngine& engine, IPositionWriter& writer, ApplyOptions options);

    // Move every member of `group` so the anchor lands on `anchorTarget` (workspace units).
    GroupMoveResult move(const SmartGroupManager& groups, SmartGroupId group, WorkspacePoint anchorTarget,
                         const WorkspaceSnapshot& snapshot);

    // Restore the pre-move positions held in `record`. Issues one batch (only when there is at least
    // one entry). The same partial rules apply.
    RevertOutcome revert(const MoveRecord& record);

private:
    const CoordinateEngine& m_engine;
    IPositionWriter& m_writer;
    ApplyOptions m_options;
};

} // namespace motiva::workspace::organization
