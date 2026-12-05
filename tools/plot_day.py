import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "sim"))

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import FuncFormatter, MultipleLocator

from core import LEVELS
from monitor import Monitor, run
from room import Room

TRUE = "#9aa5b1"
CO2 = "#257de0"
PM = "#f47230"
INK = "#1f2933"
MUTED = "#616e7c"
GRID = "#e4e7eb"

rows = run(Room(), Monitor())
h = [r[0] / 3600 for r in rows]

plt.rcParams.update({"font.family": "DejaVu Sans", "font.size": 10, "axes.edgecolor": GRID, "axes.labelcolor": MUTED,
                     "xtick.color": MUTED, "ytick.color": MUTED})
fig, (a1, a2, a3) = plt.subplots(3, 1, figsize=(11, 8.2), sharex=True, gridspec_kw={"height_ratios": [3, 3, 2]})

a1.plot(h, [r[1] for r in rows], color=TRUE, lw=1.2, label="room")
a1.plot(h, [r[2] if r[2] is not None else float("nan") for r in rows], color=CO2, lw=2, label="SCD41 reading")
for y, name in ((1000, "moderate"), (1400, "poor"), (2000, "very poor")):
    a1.axhline(y, color=GRID, lw=1, ls="--", zorder=0)
    a1.text(19.0, y - 20, name, ha="center", va="top", color=MUTED, fontsize=8.5)
a1.set_ylabel("CO₂ (ppm)")
a1.legend(loc="lower right", frameon=False, ncol=2)

a2.plot(h, [r[3] for r in rows], color=TRUE, lw=1.2, label="room")
a2.step(h, [r[4] if r[4] is not None else float("nan") for r in rows], where="post", color=PM, lw=2,
        label="PMS5003, 10 s average every 5 min")
for y, name, va in ((35.4, "moderate", "top"), (55.4, "poor", "bottom"), (125.4, "very poor", "bottom")):
    a2.axhline(y, color=GRID, lw=1, ls="--", zorder=0)
    a2.text(11.5, y + (2 if va == "bottom" else -2), name, ha="center", va=va, color=MUTED, fontsize=8.5)
a2.set_ylabel("PM2.5 (µg/m³)")
a2.legend(loc="upper left", frameon=False, bbox_to_anchor=(0, 1.02))

a3.step(h, [r[5] for r in rows], where="post", color=INK, lw=2)
a3.set_ylim(0.5, 6.5)
a3.yaxis.set_major_locator(MultipleLocator(1))
a3.yaxis.set_major_formatter(FuncFormatter(lambda v, _: LEVELS[int(v)] if 1 <= v <= 6 else ""))
a3.set_ylabel("Matter AirQuality")
a3.set_xlim(0, 24)
a3.xaxis.set_major_locator(MultipleLocator(3))
a3.xaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{int(v):02d}:00"))

for ax in (a1, a2, a3):
    ax.grid(axis="y", color=GRID, lw=0.8)
    ax.spines[["top", "right"]].set_visible(False)


for x, text, ha in ((3.2, "two people asleep, door closed", "center"), (7.25, "windows open", "left")):
    a1.annotate(text, (x, a1.get_ylim()[1]), xytext=(0, -4), textcoords="offset points", ha=ha, va="top",
                color=MUTED, fontsize=8.5)
for x, text in ((13.45, "frying at lunch"), (19.75, "cooking dinner")):
    peak = max(r[3] for r in rows[int((x - 1) * 3600):int((x + 1) * 3600)])
    a2.annotate(text, (x, peak), xytext=(8, -2), textcoords="offset points", ha="left", va="top", color=MUTED,
                fontsize=8.5)

fig.suptitle("A simulated day in a 32 m³ room, Lagos harmattan background", x=0.065, ha="left", color=INK,
             fontsize=13, fontweight="bold")
fig.text(0.065, 0.925, "The real sensor drivers and classifier, fed emulated SCD41 and PMS5003 bytes",
         color=MUTED, fontsize=10)
fig.tight_layout(rect=(0, 0, 1, 0.93))
out = ROOT / "docs/simulated-day.png"
fig.savefig(out, dpi=150)
print(out)
