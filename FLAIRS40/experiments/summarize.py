#!/usr/bin/env python3
"""Print final-step mean (sd) for every experiment, plus values at t=250."""
import glob, os, sys
import numpy as np
D = sys.argv[1] if len(sys.argv) > 1 else "results"
def final(label):
    return np.loadtxt(os.path.join(D, label + "_final.dat"))[:, 1:]
def at(label, t):
    return np.loadtxt(os.path.join(D, label + ".dat"))[t - 1, 1:]
if __name__ == "__main__":
    pat = sys.argv[2] if len(sys.argv) > 2 else ""
    for f in sorted(glob.glob(os.path.join(D, "*_final.dat"))):
        lab = os.path.basename(f)[:-10]
        if pat in lab:
            x = final(lab); m = x.mean(0); s = x.std(0, ddof=1); e = at(lab, 250)
            print(f"{lab:28s} TV {m[0]:7.1f}({s[0]:5.1f}) U {m[1]:5.1f}({s[1]:4.1f}) "
                  f"E {m[2]:.3f}({s[2]:.3f}) | t250 TV {e[0]:6.1f} U {e[2]:5.1f} E {e[4]:.3f}")
