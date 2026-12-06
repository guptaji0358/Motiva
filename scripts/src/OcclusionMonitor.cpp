#include "OcclusionMonitor.h"
#include "OcclusionRegion.h"
#include <QDebug>
#include <dwmapi.h>
#include <cwchar>

namespace {
constexpr int kCoalesceMs = 50;       // while visible: window drags evaluate at <= 20 Hz
constexpr int kCoalesceCoveredMs = 15; // while covered: reveal quickly
constexpr int kSafetyMs = 1000;
// Rounded corners and resize borders of a restored window can show wallpaper.
constexpr int kCornerInset = 8;

struct EnumContext {
    QVector<QRect> covers;
    QVector<QRect> surfaces;
    bool ownUiVisible = false;
    DWORD ownPid = 0;
    const std::set<HWND>* moving = nullptr;
    bool reachedDesktop = false;
};

// The desktop icon host. Windows below it in z-order are hidden by the desktop
// (Win+D raises it above them without minimizing them), so they cover nothing.
bool isDesktopHost(HWND hwnd) {
    wchar_t cls[16] = {};
    GetClassNameW(hwnd, cls, 16);
    return (wcscmp(cls, L"Progman") == 0 || wcscmp(cls, L"WorkerW") == 0) &&
           FindWindowExW(hwnd, nullptr, L"SHELLDLL_DefView", nullptr);
}

bool onScreen(HWND hwnd) {
    if (!IsWindowVisible(hwnd) || IsIconic(hwnd)) {
        return false;
    }
    DWORD cloaked = 0; // other virtual desktop, suspended UWP, ...
    return FAILED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) || cloaked == 0;
}

BOOL CALLBACK enumProc(HWND hwnd, LPARAM lParam) {
    auto* ctx = reinterpret_cast<EnumContext*>(lParam);
    if (!onScreen(hwnd)) {
        return TRUE;
    }
    if (isDesktopHost(hwnd)) {
        ctx->reachedDesktop = true;
        return FALSE; // z-order is top to bottom: nothing further matters
    }
    if (ctx->moving->count(hwnd)) {
        return TRUE;
    }
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    QRect rect;
    const bool opaque = OcclusionMonitor::opaqueCover(hwnd, &rect);
    if (pid == ctx->ownPid) {
        RECT r{};
        if (GetWindowRect(hwnd, &r) && r.right - r.left > 64 && r.bottom - r.top > 64) {
            ctx->ownUiVisible = true;
        }
    }
    if (opaque && (!OcclusionMonitor::coverFilter || OcclusionMonitor::coverFilter(hwnd))) {
        ctx->covers.append(rect);
    }
    return TRUE;
}
} // namespace

OcclusionMonitor* OcclusionMonitor::s_instance = nullptr;
std::function<bool(HWND)> OcclusionMonitor::coverFilter;

bool OcclusionMonitor::opaqueCover(HWND hwnd, QRect* out) {
    if (!onScreen(hwnd)) {
        return false;
    }
    wchar_t cls[64] = {};
    GetClassNameW(hwnd, cls, 64);
    if (wcscmp(cls, L"Progman") == 0 || wcscmp(cls, L"WorkerW") == 0) {
        return false; // the desktop itself
    }
    const LONG_PTR ex = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    if (ex & WS_EX_TRANSPARENT) {
        return false;
    }
    // Overlay helpers composed through DirectComposition may be fully
    // see-through while looking like an ordinary visible window.
    if ((ex & WS_EX_NOREDIRECTIONBITMAP) && (ex & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE))) {
        return false;
    }
    if (ex & WS_EX_LAYERED) {
        // Only a layered window that reports plain, full alpha is trusted;
        // UpdateLayeredWindow windows fail this query and do not count.
        COLORREF key = 0;
        BYTE alpha = 0;
        DWORD flags = 0;
        if (!GetLayeredWindowAttributes(hwnd, &key, &alpha, &flags) || (flags & LWA_COLORKEY) ||
            ((flags & LWA_ALPHA) && alpha != 255)) {
            return false;
        }
    }
    RECT region{};
    if (GetWindowRgnBox(hwnd, &region) != ERROR) {
        return false; // shaped window
    }
    RECT r{};
    if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof(r))) &&
        !GetWindowRect(hwnd, &r)) {
        return false;
    }
    QRect rect(r.left, r.top, r.right - r.left, r.bottom - r.top);
    if (!IsZoomed(hwnd)) {
        // A borderless fullscreen window has square corners.
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        const bool fullscreen = GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi) &&
                                r.left <= mi.rcMonitor.left && r.top <= mi.rcMonitor.top &&
                                r.right >= mi.rcMonitor.right && r.bottom >= mi.rcMonitor.bottom;
        if (!fullscreen) {
            rect.adjust(kCornerInset, kCornerInset, -kCornerInset, -kCornerInset);
        }
    }
    if (rect.isEmpty()) {
        return false;
    }
    *out = rect;
    return true;
}

OcclusionMonitor::State OcclusionMonitor::compute(const QVector<QRect>& surfaces, const std::set<HWND>& moving) {
    State state;
    state.covered.assign(surfaces.size(), false);
    state.clip.assign(surfaces.size(), {});
    EnumContext ctx;
    ctx.ownPid = GetCurrentProcessId();
    ctx.moving = &moving;
    if (!EnumWindows(enumProc, reinterpret_cast<LPARAM>(&ctx)) && !ctx.reachedDesktop) {
        state.ownUiVisible = true; // unknown: keep everything running
        return state;
    }
    state.ownUiVisible = ctx.ownUiVisible;
    for (int i = 0; i < surfaces.size(); ++i) {
        // Only the work area counts: the taskbar is translucent and shows
        // little of the wallpaper behind it.
        QRect target = surfaces[i];
        const RECT s{target.left(), target.top(), target.left() + target.width(), target.top() + target.height()};
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        HMONITOR mon = MonitorFromRect(&s, MONITOR_DEFAULTTONULL);
        if (!mon || !GetMonitorInfoW(mon, &mi)) {
            continue; // off screen / monitor just removed: treat as visible
        }
        target = target.intersected(QRect(mi.rcWork.left, mi.rcWork.top, mi.rcWork.right - mi.rcWork.left,
                                          mi.rcWork.bottom - mi.rcWork.top));
        state.covered[i] = !target.isEmpty() && Occlusion::visibleParts(target, ctx.covers).isEmpty();
        if (!state.covered[i]) {
            // The whole surface, so the strip under the taskbar stays live.
            state.clip[i] = Occlusion::clipRects(surfaces[i], ctx.covers);
        }
    }
    return state;
}

OcclusionMonitor::OcclusionMonitor(QObject* parent) : QObject(parent) {
    m_coalesce.setSingleShot(true);
    m_coalesce.setTimerType(Qt::PreciseTimer);
    m_safety.setInterval(kSafetyMs);
    connect(&m_coalesce, &QTimer::timeout, this, &OcclusionMonitor::evaluate);
    connect(&m_safety, &QTimer::timeout, this, &OcclusionMonitor::evaluate);
}

OcclusionMonitor::~OcclusionMonitor() {
    stop();
}

void OcclusionMonitor::start(SurfaceProvider provider) {
    stop();
    m_provider = std::move(provider);
    s_instance = this;
    // Narrow ranges, so unrelated accessibility events do not wake us.
    const DWORD ranges[][2] = {
        {EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND},
        {EVENT_SYSTEM_MOVESIZESTART, EVENT_SYSTEM_MOVESIZEEND},
        {EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND},
        {EVENT_OBJECT_DESTROY, EVENT_OBJECT_REORDER}, // destroy, show, hide, reorder
        {EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE},
        {EVENT_OBJECT_CLOAKED, EVENT_OBJECT_UNCLOAKED},
    };
    for (const auto& range : ranges) {
        HWINEVENTHOOK hook = SetWinEventHook(range[0], range[1], nullptr, &OcclusionMonitor::winEventProc, 0, 0,
                                             WINEVENT_OUTOFCONTEXT);
        if (!hook) {
            qWarning() << "[Occlusion] SetWinEventHook failed - occlusion handling disabled.";
            stop();
            return;
        }
        m_hooks.push_back(hook);
    }
    schedule();
}

void OcclusionMonitor::stop() {
    for (HWINEVENTHOOK hook : m_hooks) {
        UnhookWinEvent(hook);
    }
    m_hooks.clear();
    m_coalesce.stop();
    m_safety.stop();
    m_moving.clear();
    m_state = State();
    m_provider = nullptr;
    if (s_instance == this) {
        s_instance = nullptr;
    }
}

void OcclusionMonitor::schedule() {
    // Never restarted while pending, so a continuous drag cannot starve it.
    if (isRunning() && !m_coalesce.isActive()) {
        m_coalesce.start(m_safety.isActive() ? kCoalesceCoveredMs : kCoalesceMs);
    }
}

void OcclusionMonitor::evaluateSoon() {
    if (isRunning()) {
        m_coalesce.start(0);
    }
}

void CALLBACK OcclusionMonitor::winEventProc(HWINEVENTHOOK, DWORD event, HWND hwnd, LONG idObject, LONG idChild,
                                             DWORD, DWORD) {
    // Window objects only (not the cursor, caret or list items).
    if (!s_instance || !hwnd || idObject != OBJID_WINDOW || idChild != CHILDID_SELF) {
        return;
    }
    if (GetAncestor(hwnd, GA_ROOT) != hwnd && IsWindow(hwnd)) {
        return; // child windows cannot change what covers the desktop
    }
    switch (event) {
    case EVENT_SYSTEM_MOVESIZESTART:
        s_instance->m_moving.insert(hwnd);
        s_instance->evaluateSoon();
        return;
    case EVENT_SYSTEM_MOVESIZEEND:
        s_instance->m_moving.erase(hwnd);
        break;
    case EVENT_SYSTEM_MINIMIZESTART:
    case EVENT_SYSTEM_FOREGROUND: // includes Win+D raising the desktop
    case EVENT_OBJECT_DESTROY:
    case EVENT_OBJECT_HIDE:
    case EVENT_OBJECT_CLOAKED:
        s_instance->m_moving.erase(event == EVENT_SYSTEM_FOREGROUND ? nullptr : hwnd);
        s_instance->evaluateSoon();
        return;
    default:
        break;
    }
    s_instance->schedule();
}

void OcclusionMonitor::evaluate() {
    if (!m_provider) {
        return;
    }
    // A missed move-end must not leave a window ignored forever.
    for (auto it = m_moving.begin(); it != m_moving.end();) {
        it = IsWindow(*it) && IsWindowVisible(*it) ? std::next(it) : m_moving.erase(it);
    }
    State now = compute(m_provider(), m_moving);
    bool anyCovered = false;
    for (bool c : now.covered) {
        anyCovered = anyCovered || c;
    }
    if (anyCovered && !m_safety.isActive()) {
        m_safety.start();
    } else if (!anyCovered) {
        m_safety.stop();
    }
    if (now == m_state) {
        return;
    }
    m_state = std::move(now);
    emit stateChanged();
}
