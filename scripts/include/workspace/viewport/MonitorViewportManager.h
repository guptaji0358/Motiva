#pragma once

// M03-T03: per-monitor viewport records for the Multi-monitor viewport system.
// Each record holds a ViewportCamera (M03-T01) keyed by the stable monitor ID that
// MonitorTopologyManager reports (M03-T02). Records outlive disconnects: an unplugged
// monitor keeps its centre and zoom and gets them back when it is replugged with the
// same ID. Pure C++: no Qt, no Win32, no shell writes (D-017). Viewport records are
// advisory; nothing here touches icons.
//
// Persistence (DATA_MODEL): a line-based text document, see serialize() below.

#include "workspace/viewport/MonitorTopologyManager.h"
#include "workspace/viewport/ViewportCamera.h"

#include <cstddef>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace motiva::workspace::viewport {

struct MonitorViewportRecord {
    std::string monitorId;
    ViewportCamera camera;
    bool connected = false;

    explicit MonitorViewportRecord(std::string id, const CameraConfig& config)
        : monitorId(std::move(id)), camera(config)
    {
    }
};

// Outcome of restore(): how many records loaded as stored, and how many were corrupt
// and were reset to the default viewport.
struct RestoreReport {
    std::size_t loaded = 0;
    std::size_t resetToDefault = 0;
    bool headerValid = true;
};

class MonitorViewportManager {
public:
    static constexpr const char* kFormatHeader = "motiva-viewport-records 1";

    // `config` is the workspace bounds and zoom range shared by every monitor record.
    explicit MonitorViewportManager(const CameraConfig& config);

    // Applies a topology snapshot. Unknown IDs get a default record (centred, zoom 1).
    // Known IDs keep centre and zoom and receive the (possibly new) resolution via
    // setSurface, which re-clamps the centre to the bounds. IDs absent from `screens`
    // are marked disconnected but keep their record.
    void sync(const std::vector<ScreenInfo>& screens);

    // Every record ID in ascending order (connected or not). Used by M03-T06 to feed the sink.
    std::vector<std::string> monitorIds() const;

    bool hasRecord(const std::string& monitorId) const;
    bool isConnected(const std::string& monitorId) const;
    std::size_t recordCount() const { return records_.size(); }

    // Null when there is no record for the ID.
    const MonitorViewportRecord* record(const std::string& monitorId) const;
    MonitorViewportRecord* record(const std::string& monitorId);

    // Serializes every record (connected or not). Format:
    //   motiva-viewport-records 1
    //   record monitorId=<esc> centerX=<n> centerY=<n> zoom=<n> surfaceWidth=<n> surfaceHeight=<n>
    // Monitor IDs are escaped (%20 for space, %25 for '%', %3D for '=', %0A / %0D for newlines).
    // Numbers are written with 17 significant digits so doubles round-trip exactly.
    std::string serialize() const;

    // Replaces all records from `text`. A record line that is malformed (missing or
    // duplicate field, unparsable or non-finite number, non-positive surface size,
    // empty ID, negative surface size; 0 means "surface never set") is corrupt: its monitor gets the default viewport instead. A missing
    // or wrong header marks the whole document corrupt and every monitor in `screens`
    // gets the default viewport. Monitors in `screens` with no stored record also get
    // the default. Records are then synced to `screens`, so the caller gets live surfaces.
    RestoreReport restore(const std::string& text, const std::vector<ScreenInfo>& screens);

    // Default viewport for the primary monitor: centred on the bounds, zoom 1.0.
    // Corrupt records are reset to this same default state.
    const CameraConfig& config() const { return config_; }

private:
    MonitorViewportRecord& ensureRecord(const std::string& monitorId);
    void resetToDefault(const std::string& monitorId);

    CameraConfig config_;
    std::map<std::string, MonitorViewportRecord> records_;
};

} // namespace motiva::workspace::viewport
