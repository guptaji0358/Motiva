"""Scenario table for the physical multi-monitor validation.

Each scenario is a list of steps. A step = (label, actions, expect, observe_s).
  actions : list of ("cover", mon) full-monitor opaque cover | ("cover_max", mon) maximized window | ("partial", mon, frac)
            cover of the left `frac` of the monitor work area | ("uncover", mon) | ("move", from_mon, to_mon)
            | ("wait", seconds) | ("toggle", mon, n, period_s) rapid cover/uncover cycles
  expect  : dict mon -> True (fully covered) / False (not fully covered); "all_covered_mode2" bool for decoder suspension.
Expectations are what Motiva's design says (OcclusionMonitor::compute: a surface is covered only when the monitor WORK area
is fully hidden; the decoder is suspended, mode 2, only when ALL surfaces are covered, after kOcclusionSuspendDelayMs=2000).
Monitors are addressed by index 0..N-1 in left-to-right order of mm_common.enumerate_monitors().
"""

S = []


def sc(name, steps):
    S.append({"name": name, "steps": steps})


sc("S01_both_visible", [("both visible", [("wait", 1.0)], {0: False, 1: False, "mode2": False}, 4.0)])

sc("S02_display1_covered", [
    ("cover D1", [("cover", 0)], {0: True, 1: False, "mode2": False}, 5.0),
    ("uncover D1", [("uncover", 0)], {0: False, 1: False, "mode2": False}, 3.0)])

sc("S03_display2_covered", [
    ("cover D2", [("cover", 1)], {0: False, 1: True, "mode2": False}, 5.0),
    ("uncover D2", [("uncover", 1)], {0: False, 1: False, "mode2": False}, 3.0)])

sc("S04_both_covered", [
    ("cover both", [("cover", 0), ("cover", 1)], {0: True, 1: True, "mode2": True}, 5.0),
    ("uncover both", [("uncover", 0), ("uncover", 1)], {0: False, 1: False, "mode2": False}, 3.0)])

sc("S05_foreground_window_moves_between_displays", [
    ("cover D1", [("cover", 0)], {0: True, 1: False, "mode2": False}, 3.0),
    ("move cover D1->D2", [("move", 0, 1)], {0: False, 1: True, "mode2": False}, 4.0),
    ("move cover D2->D1", [("move", 1, 0)], {0: True, 1: False, "mode2": False}, 4.0),
    ("close", [("uncover", 0)], {0: False, 1: False, "mode2": False}, 3.0)])

sc("S06_uncover_sequences", [
    ("cover both", [("cover", 0), ("cover", 1)], {0: True, 1: True, "mode2": True}, 4.0),
    ("uncover D1 first", [("uncover", 0)], {0: False, 1: True, "mode2": False}, 3.0),
    ("uncover D2", [("uncover", 1)], {0: False, 1: False, "mode2": False}, 3.0),
    ("cover both again", [("cover", 0), ("cover", 1)], {0: True, 1: True, "mode2": True}, 4.0),
    ("uncover D2 first", [("uncover", 1)], {0: True, 1: False, "mode2": False}, 3.0),
    ("uncover D1", [("uncover", 0)], {0: False, 1: False, "mode2": False}, 3.0)])

sc("S07_maximized_windows", [
    ("maximized on D1", [("cover_max", 0)], {0: True, 1: False, "mode2": False}, 4.0),
    ("maximized on D1 and D2", [("cover_max", 1)], {0: True, 1: True, "mode2": True}, 4.0),
    ("close both", [("uncover", 0), ("uncover", 1)], {0: False, 1: False, "mode2": False}, 3.0)])

sc("S08_partial_coverage", [
    ("left half of D1", [("partial", 0, 0.5)], {0: False, 1: False, "mode2": False}, 4.0),
    ("left half of D1 and D2", [("partial", 1, 0.5)], {0: False, 1: False, "mode2": False}, 4.0),
    ("D1 full, D2 half", [("uncover", 0), ("cover", 0)], {0: True, 1: False, "mode2": False}, 4.0),
    ("close all", [("uncover", 0), ("uncover", 1)], {0: False, 1: False, "mode2": False}, 3.0)])

sc("S09_rapid_transitions", [
    ("20 cycles D1 @150 ms", [("toggle", 0, 20, 0.15)], {0: False, 1: False, "mode2": False}, 4.0),
    ("20 cycles both @100 ms", [("toggle", None, 20, 0.10)], {0: False, 1: False, "mode2": False}, 4.0),
    ("20 cycles alternating @120 ms", [("toggle", "alt", 20, 0.12)], {0: False, 1: False, "mode2": False}, 4.0)])

sc("S10_long_cover_restore_sync", [
    ("both covered 8 s (decoder suspended)", [("cover", 0), ("cover", 1), ("wait", 8.0)],
     {0: True, 1: True, "mode2": True}, 1.0),
    ("uncover both together", [("uncover", 0), ("uncover", 1)], {0: False, 1: False, "mode2": False}, 4.0),
    ("D1 covered 8 s, D2 visible", [("cover", 0), ("wait", 8.0)], {0: True, 1: False, "mode2": False}, 1.0),
    ("uncover D1 (D2 kept playing)", [("uncover", 0)], {0: False, 1: False, "mode2": False}, 4.0)])

# S01-S10 run once in the order above; each scenario is preceded by a settle and a "both visible" sanity capture.
