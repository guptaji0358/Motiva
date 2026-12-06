"""PNG comparison charts from measured values only. Bars = mean, whiskers = p5..p95."""
import os

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

COLORS = {"baseline": "#257de0", "optimized": "#f47230"}  # validated categorical pair
INK, MUTED = "#191919", "#666666"
ORDER = ["visible", "small_window", "multiple_small", "half_covered", "fully_covered", "rapid_cover_uncover",
         "restore_minimize", "restore_move"]


def panel(ax, frame, metric, title):
    ax.set_title(title, loc="left", color=INK, fontsize=10)
    ax.spines[["top", "right", "left"]].set_visible(False)
    ax.tick_params(colors=MUTED, labelsize=8, length=0)
    ax.grid(axis="y", color="#e5e5e5", linewidth=0.8)
    ax.set_axisbelow(True)
    if frame.empty or metric not in frame or frame[metric].dropna().empty:
        ax.text(0.5, 0.5, "UNAVAILABLE - no valid measurement", transform=ax.transAxes, ha="center", color=MUTED)
        return
    names = [s for s in ORDER if s in set(frame["scenario"])]
    width = 0.36
    for offset, config in ((-0.19, "baseline"), (0.19, "optimized")):
        for i, scenario in enumerate(names):
            values = frame[(frame["scenario"] == scenario) & (frame["config"] == config)][metric].dropna()
            if values.empty:
                ax.text(i + offset, 0, "n/a", ha="center", va="bottom", color=MUTED, fontsize=7)
                continue
            mean = values.mean()
            low = max(0.0, mean - values.quantile(0.05))
            high = max(0.0, values.quantile(0.95) - mean)
            ax.bar(i + offset, mean, width, color=COLORS[config], label=config if i == 0 else None)
            ax.errorbar(i + offset, mean, yerr=[[low], [high]], color=MUTED, linewidth=1, capsize=2)
            ax.annotate(f"{mean:.1f}" if mean < 100 else f"{mean:.0f}", (i + offset, mean + high),
                        textcoords="offset points", xytext=(0, 2), ha="center", fontsize=7, color=INK)
    ax.set_xticks(range(len(names)), [n.replace("_", "\n") for n in names])
    ax.set_ylim(bottom=0)


def figure(out, name, title, panels, note=""):
    fig, axes = plt.subplots(len(panels), 1, figsize=(10, 2.9 * len(panels) + 0.8), squeeze=False)
    for ax, (frame, metric, label) in zip(axes[:, 0], panels):
        panel(ax, frame, metric, label)
    for ax in axes[:, 0]:
        handles, labels = ax.get_legend_handles_labels()
        if handles:
            fig.legend(handles, labels, loc="upper right", frameon=False, ncols=2, fontsize=9)
            break
    fig.suptitle(title, x=0.01, ha="left", color=INK, fontsize=12)
    fig.text(0.01, 0.004, "Mean; whiskers 5th-95th percentile. " + note, fontsize=8, color=MUTED)
    fig.tight_layout(rect=(0, 0.02, 1, 0.97))
    path = os.path.join(out, "graphs", name)
    fig.savefig(path, dpi=130)
    plt.close(fig)
    return path


def make(out, samples, intervals, latency, probes):
    os.makedirs(os.path.join(out, "graphs"), exist_ok=True)
    made = []

    def by_audio(frame, audio):
        return frame[frame["audio"] == audio] if not frame.empty else frame

    for audio in (["muted", "audible"] if not samples.empty else []):
        s, iv = by_audio(samples, audio), by_audio(intervals, audio)
        if s.empty:
            continue
        suffix = f" ({audio} video)"
        made.append(figure(out, f"cpu_{audio}.png", "CPU utilization" + suffix, [
            (s, "app_cpu_one_core_pct", "Benchmark host process, % of one core"),
            (s, "dwm_cpu_one_core_pct", "Desktop Window Manager, % of one core"),
            (s, "system_cpu_pct", "Whole system, % of all cores")]))
        made.append(figure(out, f"gpu_{audio}.png", "GPU engine utilization" + suffix, [
            (s, "app_gpu_3d_pct", "Host process, 3D engine %"),
            (s, "dwm_gpu_3d_pct", "Desktop Window Manager, 3D engine %"),
            (s, "app_gpu_videodecode_pct", "Host process, VideoDecode engine %"),
            (s, "app_gpu_videoprocessing_pct", "Host process, VideoProcessing engine %")]))
        made.append(figure(out, f"memory_{audio}.png", "Memory" + suffix, [
            (s, "working_set_mb", "Working set, MB"), (s, "private_mb", "Private bytes, MB"),
            (s, "app_gpu_shared_mb", "GPU shared memory, MB"),
            (s, "app_gpu_dedicated_mb", "GPU dedicated memory, MB")]))
        made.append(figure(out, f"frames_{audio}.png", "Frame pipeline" + suffix, [
            (iv, "presents_per_s", "Successful Present calls per second"),
            (iv, "conversions_per_s", "Frame conversions (CPU) per second"),
            (iv, "decoded_per_s", "Frames delivered by the decoder per second"),
            (iv, "shaded_mpixels_per_s", "Megapixels shaded per second")],
            note="One value per repetition. App counters, not on-screen frames."))
    made.append(figure(out, "restoration_latency.png", "Restoration latency (uncover call to app Present)", [
        (latency, "first_present_ms", "First Present after uncovering, ms"),
        (latency, "second_present_ms", "Second Present after uncovering, ms"),
        (latency, "uncover_detected_ms", "Occlusion monitor reports visible, ms (optimized only)")],
        note="Baseline never stops presenting, so its values are the normal frame cadence."))
    made.append(figure(out, "occlusion_probe.png", "Cost of one occlusion evaluation", [
        (probes[probes["audio"] == "muted"] if not probes.empty else probes, "microseconds",
         "OcclusionMonitor::compute(), microseconds")],
        note="Direct timing; the monitor itself does not run in the baseline."))
    return made
