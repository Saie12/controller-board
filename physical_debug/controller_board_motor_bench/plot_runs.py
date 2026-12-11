#!/usr/bin/env python3
"""Controller-Board — plots and summary table for motor bench sequences.

Reads CSV files downloaded from the web panel (/log.csv) and generates:
  - current_duty_curves.png: steady-state I_supply vs |duty|, forward (solid) and reverse (dashed)
    for each sweep test
  - time_series.png: channel duty and VM current vs time, one row per test
  - summary.md: steady-state table per step (mean ± std, 10 ms peak, estimated I_motor)

Steady-state for each step is the mean of `isens_a` over the last window (--window s) while duty is at
its nominal value: matches the sequence measurement window if --window equals "measure" in the panel.

Usage:
    python3 plot_runs.py "N20 free=data/N20.csv" "FM free=data/FM.csv" --out plots/
    python3 plot_runs.py "FM 50 kHz=fm50k.csv" --window 2

Requires matplotlib.
"""

import argparse
import csv
import os
import re
import statistics

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

# Validated categorical palette: blue, orange, aqua, yellow, magenta, green, violet, red.
# Aqua and yellow have low contrast on light backgrounds, so curves carry direct labels and summaries use tables.
SERIES = ["#2a78d6", "#eb6834", "#1baf7a", "#eda100", "#e87ba4", "#008300", "#6250d6", "#e34948"]
SURFACE, INK, INK2, GRID = "#fcfcfb", "#0b0b0b", "#52514e", "#e4e3de"
LOG_HZ = 10


def load(path):
    rows = list(csv.DictReader(open(path, newline="")))
    for r in rows:
        for k in ("t_s", "duty1", "duty2", "isens_a", "isens_max_a", "isens_min_a"):
            r[k] = float(r[k])
        r["step"] = int(r["step"])
    return rows


def steps_of(rows, window_s):
    """Group by step and compute steady-state for each step at nominal duty (sweep, soak, step...)."""
    groups = {}
    for r in rows:
        groups.setdefault(r["step"], []).append(r)
    out = []
    last_step = max(groups)
    for k, rs in groups.items():
        lab = rs[0]["label"]
        m_ch, m_d = re.search(r"M([12])", lab), re.search(r"([+-]?\d+)%", lab)
        if not (m_ch and m_d):
            continue
        ch, nominal = int(m_ch.group(1)), float(m_d.group(1))
        key = f"duty{ch}"
        at = [r for r in rs if abs(r[key] - nominal) < 0.05]
        if not at:
            continue
        win = at[-max(1, round(window_s * LOG_HZ)):]
        i = [r["isens_a"] for r in win]
        mean = statistics.mean(i)
        out.append({
            "label": lab, "ch": ch, "duty": nominal, "n": len(win), "i": mean, "sd": statistics.pstdev(i),
            "peak": win[-1]["isens_max_a"], "min": win[-1]["isens_min_a"],
            "imotor": mean / (abs(nominal) / 100) if abs(nominal) >= 20 else None,
            # If the last step ends with duty still at nominal, the sequence was cut short (HALT/STOP)
            "incomplete": k == last_step and abs(rs[-1][key] - nominal) < 0.05 and "sweep" in lab,
        })
    return out


def style(ax):
    ax.set_facecolor(SURFACE)
    ax.grid(True, color=GRID, linewidth=0.8)
    ax.set_axisbelow(True)
    for s in ("top", "right"):
        ax.spines[s].set_visible(False)
    for s in ("left", "bottom"):
        ax.spines[s].set_color(INK2)
    ax.tick_params(colors=INK2, labelsize=9)
    ax.yaxis.label.set_color(INK2)
    ax.xaxis.label.set_color(INK2)


def plot_curves(runs, path):
    fig, ax = plt.subplots(figsize=(9, 5.4), dpi=150, facecolor=SURFACE)
    style(ax)
    ends = []
    for idx, (name, rows, st) in enumerate(runs):
        sw = [s for s in st if "sweep" in s["label"]]
        if not sw:
            continue
        c = SERIES[idx % len(SERIES)]
        for sign, ls, mk in ((1, "-", "o"), (-1, "--", "s")):
            pts = sorted((abs(s["duty"]), s["i"], s["sd"], s["incomplete"]) for s in sw if s["duty"] * sign > 0)
            if not pts:
                continue
            x, y, e = [p[0] for p in pts], [p[1] for p in pts], [p[2] for p in pts]
            ax.errorbar(x, y, yerr=e, color=c, linestyle=ls, linewidth=2, marker=mk, markersize=6,
                        markeredgecolor=SURFACE, markeredgewidth=1.5, capsize=3, elinewidth=1, zorder=3)
            for xi, yi, _, inc in pts:
                if inc:  # point from an aborted step: hollow
                    ax.plot(xi, yi, marker=mk, markersize=11, markerfacecolor="none", markeredgecolor=c, zorder=4)
            if sign == 1:
                ends.append([x[-1], y[-1], name, c])
    # Direct labels at the end of the forward curve, separated if overlapping
    ends.sort(key=lambda t: t[1])
    span = ax.get_ylim()[1] - ax.get_ylim()[0]
    for k in range(1, len(ends)):
        ends[k][1] = max(ends[k][1], ends[k - 1][1] + 0.06 * span)
    for x, y, name, c in ends:
        ax.annotate(name, (x, y), xytext=(10, 0), textcoords="offset points", va="center", fontsize=9,
                    color=INK, bbox=dict(boxstyle="round,pad=0.2", fc=SURFACE, ec=c, lw=1.5))
    ax.set_xlim(0, 125)
    ax.set_xticks(range(0, 101, 20))
    ax.set_ylim(bottom=0)
    ax.set_xlabel("|duty| (%)")
    ax.set_ylabel("VM supply current, steady-state (A)")
    ax.set_title("VM current vs duty — sweep, mean over measurement window ± std",
                 loc="left", fontsize=11, color=INK)
    handles = [plt.Line2D([], [], color=SERIES[i % len(SERIES)], linewidth=2, label=n) for i, (n, _, _) in
               enumerate(runs)]
    handles += [plt.Line2D([], [], color=INK2, linestyle="-", marker="o", label="forward (+)"),
                plt.Line2D([], [], color=INK2, linestyle="--", marker="s", label="reverse (−)"),
                plt.Line2D([], [], color=INK2, linestyle="none", marker="o", markersize=11, markerfacecolor="none",
                           label="aborted step")]
    leg = ax.legend(handles=handles, loc="upper left", fontsize=8.5, frameon=True, facecolor=SURFACE,
                    edgecolor=GRID, labelcolor=INK)
    leg.get_frame().set_linewidth(0.8)
    fig.tight_layout()
    fig.savefig(path, facecolor=SURFACE)
    plt.close(fig)


def plot_series(runs, path):
    n = len(runs)
    fig, axes = plt.subplots(n + 1, 1, figsize=(10, 1.9 * (n + 1)), dpi=150, sharex=True, facecolor=SURFACE,
                             gridspec_kw={"height_ratios": [0.8] + [1] * n})
    ref = runs[0][1]
    ch = runs[0][2][0]["ch"] if runs[0][2] else 2
    ax = axes[0]
    style(ax)
    ax.plot([r["t_s"] for r in ref], [r[f"duty{ch}"] for r in ref], color=INK2, linewidth=1.5)
    ax.set_ylabel(f"duty M{ch} (%)", fontsize=9)
    ax.set_title(f"Commanded duty ({runs[0][0]}; identical across runs) and VM current at 10 Hz", loc="left",
                 fontsize=11, color=INK)
    ymax = max(max(r["isens_a"] for r in rows) for _, rows, _ in runs) * 1.1
    for idx, (name, rows, _) in enumerate(runs):
        ax = axes[idx + 1]
        style(ax)
        c = SERIES[idx % len(SERIES)]
        ax.plot([r["t_s"] for r in rows], [r["isens_a"] for r in rows], color=c, linewidth=1.6)
        ax.set_ylim(min(0, min(r["isens_a"] for r in rows)) - 0.02, ymax)
        ax.set_ylabel("I (A)", fontsize=9)
        ax.text(0.005, 0.92, name, transform=ax.transAxes, va="top", fontsize=9, color=INK,
                bbox=dict(boxstyle="round,pad=0.2", fc=SURFACE, ec=c, lw=1.5))
    axes[-1].set_xlabel("time from sequence start (s)")
    fig.tight_layout()
    fig.savefig(path, facecolor=SURFACE)
    plt.close(fig)


def summary_md(runs, window_s):
    lines = [f"Steady-state = mean of `isens_a` over the last {window_s:g} s of each step at nominal duty. "
             "I_motor ≈ I_supply / duty (only for duty ≥ 20 %).", ""]
    for name, rows, st in runs:
        lines += [f"**{name}** ({len(rows)} rows, {rows[-1]['t_s']:.1f} s)", "",
                  "| Step | I_supply (A) | ± (A) | Peak 10 ms (A) | Min 10 ms (A) | Est. I_motor (A) |",
                  "|---|---|---|---|---|---|"]
        for s in st:
            im = "—" if s["imotor"] is None else f"{s['imotor']:.3f}"
            note = " (aborted)" if s["incomplete"] else ""
            lines.append(f"| {s['label']}{note} | {s['i']:.3f} | {s['sd']:.3f} | {s['peak']:.3f} | {s['min']:.3f} | {im} |")
        lines.append("")
    return "\n".join(lines)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("runs", nargs="+", help='"name=file.csv", in color order')
    ap.add_argument("--out", default=".", help="output directory (default: current)")
    ap.add_argument("--window", type=float, default=1.0, help='steady-state window in s (= "measure"; default 1)')
    args = ap.parse_args()

    runs = []
    for spec in args.runs:
        name, _, path = spec.partition("=")
        if not path:
            ap.error(f"'{spec}' is not name=file.csv")
        rows = load(path)
        runs.append((name, rows, steps_of(rows, args.window)))
    os.makedirs(args.out, exist_ok=True)
    plot_curves(runs, os.path.join(args.out, "current_duty_curves.png"))
    plot_series(runs, os.path.join(args.out, "time_series.png"))
    md = summary_md(runs, args.window)
    with open(os.path.join(args.out, "summary.md"), "w") as f:
        f.write(md + "\n")
    print(md)
    print(f"-> {args.out}/current_duty_curves.png, time_series.png, summary.md")


if __name__ == "__main__":
    main()
