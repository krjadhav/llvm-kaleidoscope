from pathlib import Path
import re
import matplotlib as mpl
mpl.use("svg")
import matplotlib.pyplot as plt

mpl.rcParams.update({"svg.hashsalt": "kaleidoscope", "svg.fonttype": "none"})
assets = Path("assets")
def save(fig, name):
    fig.savefig(assets / name, bbox_inches="tight", metadata={"Date": None})
    plt.close(fig)

ir = Path("build/cube.ll").read_text()
fig, axes = plt.subplots(1, 2, figsize=(11, 4))
for ax, name, title in zip(axes, ["cube", "slope"], ["Primal · cube(x)", "Adjoint · grad cube(x)"]):
    body = re.search(r"define double @" + name + r"\(.*?\{\n(.*?)\n\}", ir, re.S)[1]
    ax.axis("off")
    ax.set_title(title, loc="left", color="#146663")
    ax.text(0, .93, body.replace("0.000000e+00", "0.0"), transform=ax.transAxes,
            va="top", family="monospace", fontsize=10)
save(fig, "grad-ir-diff.svg")

rows = [line.split("|") for line in Path(".local/BENCH.md").read_text().splitlines()
        if "calls/sample" in line and line.startswith("|")]
fig, axes = plt.subplots(2, 1, figsize=(8, 4.5), gridspec_kw={"height_ratios":[3,1]})
for ax, fib in zip(axes, [False, True]):
    group = [r for r in rows if ("fib" in r[2]) == fib]
    values = [float(r[3]) / (1e6 if fib else 1) for r in group]
    bars = ax.barh([r[1].strip()+" · "+r[2].strip() for r in group], values, color="#227773")
    ax.bar_label(bars, fmt="%.2f", padding=4)
    ax.set_xlim(0,max(values)*1.22)
    ax.set_xlabel("ms/call" if fib else "ns/call")
    ax.spines[["right","top"]].set_visible(False)
fig.tight_layout()
save(fig, "bench-chart.svg")
