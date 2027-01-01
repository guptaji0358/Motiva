#pragma once

// Where PositionRestorer keeps the positions Motiva itself wrote (TASK-032).
//
// The record is a LayoutSnapshot whose LayoutItem::position holds SHELL pixels, not workspace
// units: it is a copy of what was verified on the desktop, so no conversion is applied.
// It is kept apart from the user's saved layout (its own folder).

#include "workspace/WorkspaceRecoveryManager.h"

#include <QString>

#include <utility>

namespace motiva::workspace {

class IWrittenPositionStore {
public:
    virtual ~IWrittenPositionStore() = default;

    // Returns the stored record; empty when there is none or nothing valid can be read.
    virtual LayoutSnapshot load() = 0;
    virtual bool save(const LayoutSnapshot& snapshot) = 0;
};

// Adapter over the layout persistence interface; the storage format is its business.
class RecoveryPositionStore final : public IWrittenPositionStore {
public:
    explicit RecoveryPositionStore(QString root) : m_manager(std::move(root)) {}

    LayoutSnapshot load() override { return m_manager.load().snapshot; }

    bool save(const LayoutSnapshot& snapshot) override
    {
        const SaveStatus s = m_manager.save(snapshot);
        // RecoveryPointError means the current record was written.
        return s == SaveStatus::Ok || s == SaveStatus::RecoveryPointError;
    }

private:
    WorkspaceRecoveryManager m_manager;
};

} // namespace motiva::workspace
