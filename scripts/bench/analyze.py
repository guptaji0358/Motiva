"""Statistics, comparison tables and report.json from a run directory.

    python scripts/bench/analyze.py out/bench-runs/<timestamp>
"""
import json
import os
import sys

import pandas as pd

import graphs

SCENARIO_ORDER = ["visible", "small_window", "multiple_small", "half_covered", "fully_covered",
                  "rapid_cover_uncover"]
UNAVAILABLE = {
    "frames_shown_on_screen": "Not measured: needs ETW/PresentMon (elevation). 'presents' counts successful "
                              "Present1 calls inside the app.",
    "decoder_internal_stats": "Qt Multimedia exposes none. Observed instead: frames delivered to the video sink, "
                              "playback position, and the GPU VideoDecode engine counter.",
    "restoration_photon_latency": "Not measured: latency ends at the app's Present, not at the pixel on screen.",
    "power_energy": "Not measured.",
}


def describe(series):
    s = series.dropna()
    if s.empty:
        return {"n": 0}
    return {"n": int(s.size), "mean": s.mean(), "median": s.median(), "min": s.min(), "max": s.max(),
            "p5": s.quantile(0.05), "p95": s.quantile(0.95), "stdev": s.std() if s.size > 1 else 0.0}


def load(out, name):
    path = os.path.join(out, f"raw_{name}.csv")
    if not os.path.exists(path) or os.path.getsize(path) < 5:
        return pd.DataFrame()
    return pd.read_csv(path)


def rates(intervals):
    df = intervals.copy()
    for key in ("decoded", "conversions", "presents", "uploads"):
        df[f"{key}_per_s"] = df[f"delta_{key}"] / df["seconds"]
    df["shaded_mpixels_per_s"] = df["delta_shadedPixels"] / df["seconds"] / 1e6
    df["occlusion_changes_per_s"] = df["delta_occlusionChanges"] / df["seconds"]
    return df


def summarize(frame, metrics, kind):
    rows = []
    if frame.empty:
        return rows
    for (audio, scenario, config), group in frame.groupby(["audio", "scenario", "config"]):
        for metric in metrics:
            if metric in group:
                rep_means = group.groupby("rep")[metric].mean().dropna()
                rows.append({"kind": kind, "audio": audio, "scenario": scenario, "config": config,
                             "metric": metric, **describe(group[metric]),
                             "rep_mean_min": rep_means.min() if len(rep_means) else None,
                             "rep_mean_max": rep_means.max() if len(rep_means) else None})
    return rows


def compare(summary):
    """optimized - baseline, with whether the per-repetition ranges overlap."""
    rows = []
    table = summary[summary["n"] > 0]
    for key, group in table.groupby(["audio", "scenario", "metric"]):
        by = {r["config"]: r for r in group.to_dict("records")}
        if {"baseline", "optimized"} - set(by):
            continue
        b, o = by["baseline"], by["optimized"]
        overlap = not (o["rep_mean_max"] < b["rep_mean_min"] or o["rep_mean_min"] > b["rep_mean_max"])
        rows.append({"audio": key[0], "scenario": key[1], "metric": key[2],
                     "baseline_mean": b["mean"], "optimized_mean": o["mean"],
                     "baseline_median": b["median"], "optimized_median": o["median"],
                     "difference": o["mean"] - b["mean"],
                     "percent": None if abs(b["mean"]) < 0.5 else 100 * (o["mean"] - b["mean"]) / b["mean"],
                     "rep_ranges_overlap": overlap})
    return pd.DataFrame(rows)


def markdown(frame, metrics):
    lines = ["| audio | scenario | metric | baseline mean (median) | optimized mean (median) | diff | % | ranges |",
             "|---|---|---|---|---|---|---|---|"]
    order = {s: i for i, s in enumerate(SCENARIO_ORDER + ["restore_minimize", "restore_move"])}
    rows = sorted(frame.to_dict("records"),
                  key=lambda r: (r["audio"] != "muted", order.get(r["scenario"], 99), r["metric"]))
    for r in rows:
        if r["metric"] not in metrics:
            continue
        percent = "-" if r["percent"] is None or pd.isna(r["percent"]) else f"{r['percent']:+.0f}%"
        lines.append(f"| {r['audio']} | {r['scenario']} | {r['metric']} | {r['baseline_mean']:.2f} "
                     f"({r['baseline_median']:.2f}) | {r['optimized_mean']:.2f} ({r['optimized_median']:.2f}) | "
                     f"{r['difference']:+.2f} | {percent} | {'overlap' if r['rep_ranges_overlap'] else 'separate'} |")
    return "\n".join(lines) + "\n"


def main(out):
    samples, intervals, latency, probes, checks = (load(out, n) for n in
                                                   ("samples", "intervals", "latency", "probes", "verifications"))
    # An interval with another application's window on screen is not the scenario it names:
    # it is listed in the report but excluded from every statistic and graph.
    contamination, excluded = [], {}
    if not intervals.empty:
        intervals["foreign_windows"] = intervals["foreign_windows"].astype(object).fillna("")
        key = ["audio", "config", "rep", "scenario"]
        bad = intervals[intervals["foreign_windows"].ne("")]
        contamination = bad[key + ["user_input", "foreign_windows"]].to_dict("records")
        bad_keys = set(map(tuple, bad[key].values.tolist()))

        def keep(frame, name):
            if frame.empty:
                return frame
            mask = [tuple(row) not in bad_keys for row in frame[key].values.tolist()]
            excluded[name] = len(mask) - sum(mask)
            return frame[mask]

        intervals, samples, probes = keep(intervals, "intervals"), keep(samples, "samples"), keep(probes, "probes")
    if not latency.empty:
        # Trials without a recorded window check cannot be trusted.
        if "foreign_windows" in latency:
            valid = latency["foreign_windows"].fillna("") == ""
        else:
            valid = pd.Series(False, index=latency.index)
        excluded["latency"] = int((~valid).sum())
        latency = latency[valid]
    sample_metrics = [c for c in samples.columns if c.endswith(("_pct", "_mb"))]
    intervals = rates(intervals)
    interval_metrics = [c for c in intervals.columns if c.endswith("_per_s")] + [
        "covered_fraction", "decoder_playing_fraction", "max_clip_rects"]
    latency_metrics = ["first_present_ms", "second_present_ms", "uncover_detected_ms"]
    summary = pd.DataFrame(summarize(samples, sample_metrics, "sample")
                           + summarize(intervals, interval_metrics, "interval")
                           + summarize(latency, latency_metrics, "latency")
                           + summarize(probes, ["microseconds"], "occlusion_probe"))
    summary.to_csv(os.path.join(out, "summary.csv"), index=False)
    comparison = compare(summary)
    comparison.to_csv(os.path.join(out, "comparison.csv"), index=False)
    key_metrics = ["app_cpu_one_core_pct", "dwm_cpu_one_core_pct", "system_cpu_pct", "app_gpu_3d_pct",
                   "dwm_gpu_3d_pct", "system_gpu_3d_pct", "app_gpu_videodecode_pct",
                   "app_gpu_videoprocessing_pct", "working_set_mb", "private_mb", "app_gpu_shared_mb",
                   "app_gpu_dedicated_mb", "decoded_per_s", "conversions_per_s", "presents_per_s",
                   "shaded_mpixels_per_s", "first_present_ms", "second_present_ms", "uncover_detected_ms",
                   "microseconds"]
    if not comparison.empty:
        with open(os.path.join(out, "comparison.md"), "w", encoding="utf-8") as f:
            f.write(markdown(comparison, key_metrics))

    trials = {}
    if not latency.empty:
        for (scenario, config), g in latency.groupby(["scenario", "config"]):
            trials[f"{scenario}/{config}"] = {
                "trials": len(g), "no_present_within_1500ms": int(g["first_present_ms"].isna().sum()),
                "cover_still_on_screen": int((~g["cover_gone_from_screen"]).sum()),
                "covered_before_uncover": int((g["covered_before"] > 0).sum())}

    def read_json(name):
        path = os.path.join(out, name)
        if not os.path.exists(path):
            return None
        with open(path, encoding="utf-8") as f:
            return json.load(f)

    made = graphs.make(out, samples, intervals, latency, probes)
    report = {
        "environment": read_json("environment.json"), "status": read_json("status.json"),
        "intervals_measured": len(intervals), "samples": len(samples),
        "contaminated_intervals": contamination, "excluded_rows": excluded,
        "latency_trials": trials,
        "restoration_verifications": checks.to_dict("records"),
        "unavailable": UNAVAILABLE, "graphs": made,
        "missing_metrics": [m for m in key_metrics if summary.empty or
                            not ((summary["metric"] == m) & (summary["n"] > 0)).any()],
        "summary": json.loads(summary.to_json(orient="records")) if not summary.empty else [],
        "comparison": json.loads(comparison.to_json(orient="records")) if not comparison.empty else [],
    }
    with open(os.path.join(out, "report.json"), "w", encoding="utf-8") as f:
        json.dump(report, f, indent=2, default=float)
    print(f"[analyze] intervals={len(intervals)} samples={len(samples)} latency={len(latency)} "
          f"contaminated={len(contamination)} excluded={excluded} graphs={len(made)}")


if __name__ == "__main__":
    main(sys.argv[1])
