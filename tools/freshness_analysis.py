# SPDX-License-Identifier: GPL-3.0-only
"""Every number the freshness scheduling documents quote, from a raw grid of tools/freshness_model.py.

Usage: python tools/freshness_analysis.py logs/test/iteration-058-freshness-final-raw.csv
MODEL-ONLY: the input rows come from the frame-level model, never from RF.
"""
import csv
import math
import statistics
import sys

raw = list(csv.DictReader(open(sys.argv[1])))
T = {9: 2.262, 19: 2.093}
key = lambda r: (r["clients"], r["profile"], r["traffic"], r["sf_mix"], r["handoff"])
by = {}
for r in raw:
    by.setdefault(key(r), {}).setdefault(r["policy"], {})[int(r["seed"])] = r
pols = sorted({r["policy"] for r in raw})
fresh = [k for k in by if k[4] == "FRESH"]
mean = lambda k, p, m, seeds=None: statistics.fmean(float(v[m]) for s, v in by[k][p].items() if not seeds or s in seeds)


def paired(a, b, m, keys, seeds=None):
    lower = sig_lower = sig_higher = 0
    for k in keys:
        ss = [s for s in by[k][a] if not seeds or s in seeds]
        d = [float(by[k][a][s][m]) - float(by[k][b][s][m]) for s in ss]
        mu = statistics.fmean(d)
        h = T[len(d) - 1] * statistics.stdev(d) / math.sqrt(len(d))
        lower += mu < 0
        sig_lower += mu + h < 0
        sig_higher += mu - h > 0
    return lower, sig_lower, sig_higher


print("seeds", sorted({int(r['seed']) for r in raw}), "runs", len(raw), "scenarios", len(by))
for label, seeds in (("all", None), ("1-10", set(range(1, 11))), ("11-20", set(range(11, 21)))):
    for m in ("mean_norm_age", "mean_over_2T", "max_norm_age"):
        print(f"FRESHNESS vs ROTATION [{label}] {m}: lower/sig lower/sig higher =", paired("FRESHNESS", "ROTATION", m, fresh, seeds))
for m in ("mean_norm_age", "max_norm_age", "mean_over_2T"):
    print(f"FR_COST vs FRESHNESS {m}:", paired("FR_COST", "FRESHNESS", m, fresh))
not_lower = [k for k in fresh if paired("FRESHNESS", "ROTATION", "mean_norm_age", [k])[0] == 0]
for k in not_lower:
    d = [float(by[k]["FRESHNESS"][s]["mean_norm_age"]) - float(by[k]["ROTATION"][s]["mean_norm_age"]) for s in by[k]["FRESHNESS"]]
    h = T[len(d) - 1] * statistics.stdev(d) / math.sqrt(len(d))
    print("mean not lower:", k, f"{statistics.fmean(d):+.4f} ± {h:.4f}")
sig_up = [k for k in fresh if paired("FRESHNESS", "ROTATION", "mean_norm_age", [k])[2]]
print("mean significantly higher:", sig_up)
worse_worst = [(k, round(mean(k, 'ROTATION', 'max_norm_age'), 2), round(mean(k, 'FRESHNESS', 'max_norm_age'), 2)) for k in fresh
               if mean(k, "FRESHNESS", "max_norm_age") > mean(k, "ROTATION", "max_norm_age")]
print("worst Client older than rotation:", len(worse_worst), worse_worst)

for m in ("mean_norm_age", "max_norm_age"):
    for p in pols:
        reg = []
        for k in fresh:
            best = min(mean(k, q, m) for q in pols)
            reg.append(mean(k, p, m) / best - 1)
        print(f"regret {m} {p:14s} median {100 * statistics.median(reg):6.1f} % max {100 * max(reg):7.1f} %")

print("-- selected scenarios (mean ± ci over seeds; worst)")
sel = [("16", "US_FCC_15_249", "TWO_CLASS", "MIXED"), ("16", "US_FCC_15_249", "POISSON", "SF7"),
       ("64", "US_FCC_15_249", "LOG_UNIFORM", "MIXED"), ("128", "US_FCC_15_249", "TWO_CLASS", "SF7"),
       ("128", "US_FCC_15_249", "LOG_UNIFORM", "MIXED"), ("64", "ID_920_923", "TWO_CLASS", "MIXED"),
       ("128", "ID_920_923", "HOMOGENEOUS", "MIXED")]
for s in sel:
    k = s + ("FRESH",)
    cells = []
    for p in ("ROTATION", "FRESHNESS", "FR_COST", "FR_NO_GUARD", "MAX_AGE"):
        v = [float(x["mean_norm_age"]) for x in by[k][p].values()]
        h = T[len(v) - 1] * statistics.stdev(v) / math.sqrt(len(v))
        cells.append(f"{p}={statistics.fmean(v):.3f}±{h:.3f}")
    rot = statistics.fmean(float(x["offered_per_h"]) for x in by[k]["ROTATION"].values()) / mean(k, "ROTATION", "polls_per_h")
    print(s, f"load={rot:.2f}", " ".join(cells), f"worst {mean(k, 'ROTATION', 'max_norm_age'):.2f}->{mean(k, 'FRESHNESS', 'max_norm_age'):.2f}")

print("-- handoff ablation")
for t in ("TWO_CLASS", "LOG_UNIFORM", "POISSON"):
    for prof in ("US_FCC_15_249", "ID_920_923"):
        a = ("64", prof, t, "MIXED", "FRESH"); b = ("64", prof, t, "MIXED", "ONE_BEHIND")
        print(prof, t, f"RR {mean(b, 'ROTATION', 'mean_norm_age'):.3f}->{mean(a, 'ROTATION', 'mean_norm_age'):.3f}",
              f"FR {mean(b, 'FRESHNESS', 'mean_norm_age'):.3f}->{mean(a, 'FRESHNESS', 'mean_norm_age'):.3f}")
red = [1 - mean(("64", prof, t, "MIXED", "FRESH"), p, "mean_norm_age") / mean(("64", prof, t, "MIXED", "ONE_BEHIND"), p, "mean_norm_age")
       for t in ("TWO_CLASS", "LOG_UNIFORM", "POISSON") for prof in ("US_FCC_15_249", "ID_920_923") for p in ("ROTATION", "FRESHNESS")]
print("handoff reduction range", round(100 * min(red), 1), round(100 * max(red), 1))

print("-- homogeneous gains and polls")
g = [(1 - mean(k, "FRESHNESS", "mean_norm_age") / mean(k, "ROTATION", "mean_norm_age"),
      mean(k, "FRESHNESS", "polls_per_h") / mean(k, "ROTATION", "polls_per_h") - 1) for k in fresh if k[2] == "HOMOGENEOUS"]
print("age gain", round(100 * min(x[0] for x in g), 1), round(100 * max(x[0] for x in g), 1), "polls", round(100 * min(x[1] for x in g), 1), round(100 * max(x[1] for x in g), 1))

print("-- ablations vs rotation, heterogeneous, no duty")
het = [k for k in fresh if k[1] == "US_FCC_15_249" and k[2] != "HOMOGENEOUS"]
for p in ("FR_NO_LEARN", "FR_UNIFORM", "FR_COST", "MAX_AGE"):
    w = [mean(k, p, "mean_norm_age") / mean(k, "ROTATION", "mean_norm_age") - 1 for k in het]
    print(p, "worse in", sum(x > 0 for x in w), "of", len(het), "max", round(100 * max(w), 1), "%")
ma = max((mean(k, "MAX_AGE", "mean_norm_age") / mean(k, "ROTATION", "mean_norm_age"), k) for k in fresh if k[1] == "US_FCC_15_249")
print("MAX_AGE largest ratio to rotation (no duty):", round(ma[0], 2), ma[1])

print("-- deep duty (64/128, ID)")
deep = [k for k in fresh if k[1] == "ID_920_923" and k[0] != "16"]
print("MAX_AGE mean below FRESHNESS:", sum(mean(k, "MAX_AGE", "mean_norm_age") < mean(k, "FRESHNESS", "mean_norm_age") for k in deep), "of", len(deep))
from collections import Counter
print("best by mean:", Counter(min(pols, key=lambda p: mean(k, p, "mean_norm_age")) for k in deep))
gap = max(mean(k, "FRESHNESS", "mean_norm_age") / mean(k, "MAX_AGE", "mean_norm_age") - 1 for k in deep)
print("FRESHNESS above MAX_AGE at most", round(100 * gap, 1), "%")
duty = [k for k in fresh if k[1] == "ID_920_923"]
print("NO_GUARD worst older than rotation (duty):", sum(mean(k, "FR_NO_GUARD", "max_norm_age") > mean(k, "ROTATION", "max_norm_age") for k in duty), "of", len(duty),
      "; all:", sum(mean(k, "FR_NO_GUARD", "max_norm_age") > mean(k, "ROTATION", "max_norm_age") for k in fresh))
print("FRESHNESS worst older than rotation (duty):", sum(mean(k, "FRESHNESS", "max_norm_age") > mean(k, "ROTATION", "max_norm_age") for k in duty))
ng = max(((mean(k, "FR_NO_GUARD", "max_norm_age"), mean(k, "ROTATION", "max_norm_age")), k) for k in duty)
print("NO_GUARD largest worst (duty):", ng)
fr = [mean(k, p, "frames_per_h") for k in duty for p in pols]
print("duty frames/h", round(min(fr), 2), round(max(fr), 2))
k128 = [k for k in duty if k[0] == "128" and k[3] == "MIXED"]
print("128 mixed duty frames/h", round(min(mean(k, p, "frames_per_h") for k in k128 for p in pols), 2), round(max(mean(k, p, "frames_per_h") for k in k128 for p in pols), 2),
      "polls/h", round(min(mean(k, p, "polls_per_h") for k in k128 for p in pols), 1), round(max(mean(k, p, "polls_per_h") for k in k128 for p in pols), 1))
over = min(mean(k, p, "mean_over_2T") for k in deep for p in pols)
print("deep duty min mean over 2T:", round(over, 3))
light = [k for k in fresh if k[1] == "US_FCC_15_249" and k[0] == "16"]
gc = max(mean(k, "FRESHNESS", "mean_norm_age") / mean(k, "FR_NO_GUARD", "mean_norm_age") - 1 for k in light)
print("guard cost under light load (16, no duty) at most", round(100 * gc, 2), "%")
print("-- 16 Clients Poisson no duty: rotation sweep and observed gaps")
for sf in ("SF7", "MIXED"):
    k = ("16", "US_FCC_15_249", "POISSON", sf, "FRESH")
    print(sf, "sweeps", sorted({x["sweep_frames"] for x in by[k]["ROTATION"].values()}), "rotation max gap",
          max(int(x["max_gap_turns"]) for x in by[k]["ROTATION"].values()))
print("-- selection time")
for n in ("16", "64", "128"):
    runs = [r for r in raw if r["clients"] == n and r["policy"] == "FRESHNESS"]
    print(n, "mean", round(statistics.fmean(float(r["select_us"]) for r in runs), 1), "max mean per run",
          round(max(float(r["select_us"]) for r in runs), 1), "longest", round(max(float(r["select_max_us"]) for r in runs), 1),
          "rotation mean", round(statistics.fmean(float(r["select_us"]) for r in raw if r["clients"] == n and r["policy"] == "ROTATION"), 1))
mg = [r for r in raw if r["policy"] == "FRESHNESS"]
w = max(mg, key=lambda r: float(r["max_gap_turns"]) / float(r["bound_turns"]))
print("revisit worst", w["max_gap_turns"], w["bound_turns"], key(w), w["seed"], "exceed", sum(float(r["max_gap_turns"]) > float(r["bound_turns"]) for r in mg))
mg2 = ("128", "US_FCC_15_249", "TWO_CLASS", "MIXED", "FRESH")
print("mean group 128 FCC two-class mixed: RR", round(mean(mg2, "ROTATION", "mean_group"), 2), "FR", round(mean(mg2, "FRESHNESS", "mean_group"), 2))
