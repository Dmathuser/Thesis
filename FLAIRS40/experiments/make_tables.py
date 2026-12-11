#!/usr/bin/env python3
"""Generate the LaTeX tables for the FLAIRS-40 paper from results/.

Writes ../tables/{main,ablation,family}.tex and prints the Welch t-tests
quoted in the text.
"""
import os
import numpy as np
from scipy import stats

R = "results"
OUT = "../tables"
ENVS = ["4TV", "1TV", "NoTV"]


def final(label):
    """Per-trial final values: columns TV activations, undiscovered, error."""
    return np.loadtxt(os.path.join(R, label + "_final.dat"))[:, 1:]


def fmt(x, col):
    return f"{x:.1f}" if col < 2 else f"{x:.3f}"


def cell(label, col, best_label, sd=True):
    x = final(label)[:, col]
    s = fmt(x.mean(), col)
    if sd:
        s += r"\,$\pm$\," + fmt(x.std(ddof=1), col)
    if best_label is not None:
        b = final(best_label)[:, col]
        same = label == best_label
        if not same and x.std() + b.std() > 0:
            same = stats.ttest_ind(x, b, equal_var=False).pvalue >= 0.05
        if same:
            s = r"\textbf{" + s + "}"
    return s


def best(labels, col):
    return min(labels, key=lambda l: final(l)[:, col].mean())


def main_table():
    pols = [("RW", "Random Walk"), ("PIG", "PIG"), ("EPIG", "EPIG"),
            ("LP", "LP"), ("ZQ", "Optimistic Q"), ("TPIG", "TPIG"),
            ("ETPIG", "ETPIG")]
    names = {"4TV": "4-TV", "1TV": "1-TV", "NoTV": "No-TV"}
    lines = []
    for e in ENVS:
        if e != ENVS[0]:
            lines.append(r"\midrule")
        lines.append(r"\emph{" + names[e] + r"} & & & \\")
        labels = [f"main_{p}_{e}" for p, _ in pols]
        bests = {m: best(labels, m) for m in range(3)}
        for p, name in pols:
            lab = f"main_{p}_{e}"
            row = ["0" if e == "NoTV" else cell(lab, 0, bests[0])]
            row += [cell(lab, m, bests[m]) for m in (1, 2)]
            lines.append(r"\quad " + name + " & " + " & ".join(row) + r" \\")
    with open(os.path.join(OUT, "main.tex"), "w") as f:
        f.write("\n".join(lines) + "\n")


def ablation_table():
    rows = [("main_TPIG", "TPIG"),
            ("main_ZQ", "Reward $r=0$"),
            ("abl_PIGQ", "Reward $r=\\mathrm{PIG}$"),
            ("abl_TPIGE", "Expected PIG"),
            ("abl_TPIGTD", "Bootstrapped, $\\gamma=0.9$"),
            ("abl_LEGACY", "Self-bootstrap"),
            ("abl_NOCLIP", "No clip"),
            ("abl_TPIGDET", "Fixed ties"),
            ("main_PIG", "PIG"),
            ("abl_PIGDET", "PIG, fixed ties")]
    cols = [("4TV", 0), ("4TV", 1), ("1TV", 0), ("1TV", 1), ("NoTV", 1)]
    lines = []
    for lab, name in rows:
        vals = [fmt(final(f"{lab}_{e}")[:, m].mean(), m) for e, m in cols]
        lines.append(name + " & " + " & ".join(vals) + r" \\")
        if lab == "main_TPIG" or lab == "abl_TPIGDET":
            lines.append(r"\midrule")
    with open(os.path.join(OUT, "ablation.tex"), "w") as f:
        f.write("\n".join(lines) + "\n")


def family_table():
    pols = [("RW", "Random Walk"), ("PIG", "PIG"), ("LP", "LP"),
            ("ZQ", "Optimistic Q"), ("TPIG", "TPIG")]
    cols = [(1, 0), (2, 0), (4, 0), (4, 64), (4, 8), (4, 2)]
    bests = {c: best([f"fam_{p}_G{c[0]}_K{c[1]}" for p, _ in pols], 0) for c in cols}
    lines = []
    for p, name in pols:
        row = [cell(f"fam_{p}_G{g}_K{k}", 0, bests[(g, k)], sd=False)
               for g, k in cols]
        lines.append(name + " & " + " & ".join(row) + r" \\")
    with open(os.path.join(OUT, "family.tex"), "w") as f:
        f.write("\n".join(lines) + "\n")


def welch(a, b, col):
    x = final(a)[:, col]
    y = final(b)[:, col]
    t = stats.ttest_ind(x, y, equal_var=False)
    print(f"  {a:22s} {x.mean():8.3f} vs {b:22s} {y.mean():8.3f}  p={t.pvalue:.2g}")


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    main_table()
    ablation_table()
    family_table()
    names = ["TV activations", "undiscovered", "model error"]
    for e in ENVS:
        for col in range(3):
            print(f"{e} {names[col]}:")
            for other in ["PIG", "ZQ", "RW", "LP"]:
                welch(f"main_TPIG_{e}", f"main_{other}_{e}", col)
