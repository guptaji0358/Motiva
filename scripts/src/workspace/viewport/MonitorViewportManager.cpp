#include "workspace/viewport/MonitorViewportManager.h"

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <sstream>

namespace motiva::workspace::viewport {

namespace {

std::string escapeId(const std::string& id)
{
    std::string out;
    out.reserve(id.size());
    for (char c : id) {
        switch (c) {
        case '%': out += "%25"; break;
        case ' ': out += "%20"; break;
        case '=': out += "%3D"; break;
        case '\n': out += "%0A"; break;
        case '\r': out += "%0D"; break;
        default: out += c; break;
        }
    }
    return out;
}

// Returns false on a malformed escape sequence.
bool unescapeId(const std::string& in, std::string& out)
{
    out.clear();
    for (std::size_t i = 0; i < in.size(); ++i) {
        if (in[i] != '%') {
            out += in[i];
            continue;
        }
        if (i + 2 >= in.size()) {
            return false;
        }
        const std::string hex = in.substr(i + 1, 2);
        if (hex == "25") out += '%';
        else if (hex == "20") out += ' ';
        else if (hex == "3D") out += '=';
        else if (hex == "0A") out += '\n';
        else if (hex == "0D") out += '\r';
        else return false;
        i += 2;
    }
    return true;
}

std::string formatNumber(double v)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.17g", v);
    return buf;
}

bool parseDouble(const std::string& s, double& out)
{
    if (s.empty()) {
        return false;
    }
    char* end = nullptr;
    errno = 0;
    const double v = std::strtod(s.c_str(), &end);
    if (end != s.c_str() + s.size() || !std::isfinite(v)) {
        return false;
    }
    out = v;
    return true;
}

bool parseInt(const std::string& s, int& out)
{
    if (s.empty()) {
        return false;
    }
    char* end = nullptr;
    errno = 0;
    const long v = std::strtol(s.c_str(), &end, 10);
    // 0 is allowed: it means the surface was never set.
    if (end != s.c_str() + s.size() || errno != 0 || v < 0 || v > 1000000) {
        return false;
    }
    out = static_cast<int>(v);
    return true;
}

struct ParsedRecord {
    std::string monitorId;
    double centerX = 0.0;
    double centerY = 0.0;
    double zoom = 1.0;
    int surfaceW = 0;
    int surfaceH = 0;
};

// Parses one "record key=value ..." line. Returns false for any malformed line.
bool parseRecordLine(const std::string& line, ParsedRecord& out)
{
    std::istringstream in(line);
    std::string tag;
    if (!(in >> tag) || tag != "record") {
        return false;
    }
    std::set<std::string> seen;
    std::string token;
    bool haveId = false, haveX = false, haveY = false, haveZoom = false, haveW = false, haveH = false;
    while (in >> token) {
        const auto eq = token.find('=');
        if (eq == std::string::npos) {
            return false;
        }
        const std::string key = token.substr(0, eq);
        const std::string val = token.substr(eq + 1);
        if (!seen.insert(key).second) {
            return false; // duplicate field
        }
        if (key == "monitorId") {
            if (!unescapeId(val, out.monitorId) || out.monitorId.empty()) return false;
            haveId = true;
        } else if (key == "centerX") {
            if (!parseDouble(val, out.centerX)) return false;
            haveX = true;
        } else if (key == "centerY") {
            if (!parseDouble(val, out.centerY)) return false;
            haveY = true;
        } else if (key == "zoom") {
            if (!parseDouble(val, out.zoom) || out.zoom <= 0.0) return false;
            haveZoom = true;
        } else if (key == "surfaceWidth") {
            if (!parseInt(val, out.surfaceW)) return false;
            haveW = true;
        } else if (key == "surfaceHeight") {
            if (!parseInt(val, out.surfaceH)) return false;
            haveH = true;
        } else {
            return false; // unknown field
        }
    }
    return haveId && haveX && haveY && haveZoom && haveW && haveH;
}

} // namespace

MonitorViewportManager::MonitorViewportManager(const CameraConfig& config)
    : config_(config)
{
}

MonitorViewportRecord& MonitorViewportManager::ensureRecord(const std::string& monitorId)
{
    auto it = records_.find(monitorId);
    if (it == records_.end()) {
        it = records_.emplace(monitorId, MonitorViewportRecord(monitorId, config_)).first;
    }
    return it->second;
}

void MonitorViewportManager::resetToDefault(const std::string& monitorId)
{
    records_.erase(monitorId);
    ensureRecord(monitorId);
}

void MonitorViewportManager::sync(const std::vector<ScreenInfo>& screens)
{
    for (auto& entry : records_) {
        entry.second.connected = false;
    }
    for (const ScreenInfo& s : screens) {
        if (s.id.empty()) {
            continue;
        }
        MonitorViewportRecord& rec = ensureRecord(s.id);
        rec.connected = true;
        // A zero or negative size leaves the camera unset; the centre and zoom survive.
        rec.camera.setSurface(s.width, s.height);
    }
}

std::vector<std::string> MonitorViewportManager::monitorIds() const
{
    std::vector<std::string> ids;
    ids.reserve(records_.size());
    for (const auto& entry : records_) {
        ids.push_back(entry.first);
    }
    return ids;
}

bool MonitorViewportManager::hasRecord(const std::string& monitorId) const
{
    return records_.find(monitorId) != records_.end();
}

bool MonitorViewportManager::isConnected(const std::string& monitorId) const
{
    const auto it = records_.find(monitorId);
    return it != records_.end() && it->second.connected;
}

const MonitorViewportRecord* MonitorViewportManager::record(const std::string& monitorId) const
{
    const auto it = records_.find(monitorId);
    return it == records_.end() ? nullptr : &it->second;
}

MonitorViewportRecord* MonitorViewportManager::record(const std::string& monitorId)
{
    const auto it = records_.find(monitorId);
    return it == records_.end() ? nullptr : &it->second;
}

std::string MonitorViewportManager::serialize() const
{
    std::ostringstream out;
    out << kFormatHeader << '\n';
    for (const auto& entry : records_) {
        const MonitorViewportRecord& rec = entry.second;
        out << "record"
            << " monitorId=" << escapeId(rec.monitorId)
            << " centerX=" << formatNumber(rec.camera.centerX())
            << " centerY=" << formatNumber(rec.camera.centerY())
            << " zoom=" << formatNumber(rec.camera.zoom())
            << " surfaceWidth=" << rec.camera.surfaceWidth()
            << " surfaceHeight=" << rec.camera.surfaceHeight()
            << '\n';
    }
    return out.str();
}

RestoreReport MonitorViewportManager::restore(const std::string& text, const std::vector<ScreenInfo>& screens)
{
    RestoreReport report;
    records_.clear();

    std::istringstream in(text);
    std::string line;
    if (!std::getline(in, line) || line != kFormatHeader) {
        report.headerValid = false;
        for (const ScreenInfo& s : screens) {
            if (!s.id.empty()) {
                resetToDefault(s.id);
                ++report.resetToDefault;
            }
        }
        sync(screens);
        return report;
    }

    while (std::getline(in, line)) {
        if (line.empty()) {
            continue;
        }
        ParsedRecord p;
        if (!parseRecordLine(line, p)) {
            // The ID may be readable even when another field is corrupt; reset that monitor.
            // An unreadable ID cannot be attributed to a monitor, so the line is dropped.
            const auto pos = line.find("monitorId=");
            if (pos != std::string::npos) {
                std::string raw = line.substr(pos + 10);
                const auto sp = raw.find(' ');
                if (sp != std::string::npos) raw = raw.substr(0, sp);
                std::string id;
                if (unescapeId(raw, id) && !id.empty()) {
                    resetToDefault(id);
                    ++report.resetToDefault;
                }
            }
            continue;
        }
        if (records_.count(p.monitorId) != 0) {
            // Duplicate monitor: keep the first record, reset the monitor to default.
            resetToDefault(p.monitorId);
            ++report.resetToDefault;
            continue;
        }
        MonitorViewportRecord rec(p.monitorId, config_);
        if (p.surfaceW > 0 && p.surfaceH > 0) {
            rec.camera.setSurface(p.surfaceW, p.surfaceH);
        }
        rec.camera.setZoom(p.zoom);
        rec.camera.setCenter(p.centerX, p.centerY);
        records_.emplace(p.monitorId, std::move(rec));
        ++report.loaded;
    }

    sync(screens);
    return report;
}

} // namespace motiva::workspace::viewport
