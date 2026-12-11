# FLAIRS-40 Revision: Response to AAAI-27 Reviews

This directory holds the FLAIRS-40 version of the TPIG paper, revised from
`../AAAI27/` to address the AAAI-27 reviews (`AAAI27_reviews.md`).  The
paper (`FLAIRS40.tex`) uses the FLAIRS template, is anonymized for
double-blind review, and fits in 5 pages plus 1 page of references.

## Build

    make            # runs experiments (if needed), tables, figures, PDF

Experiments: `experiments/` (`gen_specs.py` -> `specs.txt` -> `tpig_exp` ->
`results/`, then `make_tables.py` -> `tables/`).  All 14,700 trials run in
about 8 seconds on 32 cores and are bit-identical across thread counts.
The simulator sources in `../` are used unmodified.

## Problems found in the AAAI-27 code and data

These findings drove the rewrite.  The AAAI figures came from
`../NTPIG.cpp`, `../NPIG.cpp`, and related files.

1. **Reward sign.** The code computed `New_KL - Old_KL` (clamped at 0).
   The paper's Eq. 3 is `Old - New`.  Under the code's sign, TPIG rewarded
   discovering new successors, which is a novelty bonus.
2. **No bootstrapping.** `NTPIG.cpp` used `Q(s,a)` as its own target, not
   `max Q(s',a')`.  The paper described standard TD learning.
3. **Tie-breaking.** Ties went to the lowest action (UP).  In 4-TV one TV
   faces up, and every post-TV state is new with all Q = 1, so both PIG and
   TPIG pressed the TV about 98% of the time.  This artifact, not the reward,
   produced the AAAI 4-TV curves.
4. **Headline numbers.** The AAAI text claimed 65% and 88% fewer
   distractions.  The plotted data gave 945 vs 980 (4%) and 23.7 vs 38.1
   (38%).
5. **Metrics.** "Missed states" and "model accuracy" were summed over
   policy-dependent supports (each TV channel added terms), so they
   penalized TV presses by construction.

## Changes, by reviewer comment

### Reviewer 5oU2

| Comment | Change |
|---|---|
| Define the Noisy-TV transition | Environments section: TV is a wall, pressing leaves the cell unchanged, channel is a counter (deterministic given history, never repeats, successor count grows by one per press). A finite-K stochastic variant is added. |
| Eq. 3 is not "actual information gain" | Reward section says explicitly it is not Bayesian information gain or expected-PIG decrease. It is the one-step progress of PIG's pointwise divergence (learning-progress family). Expected-PIG decrease is tested as an ablation. |
| O(1/n) claim not derived | Replaced with a closed form (Eq. 4) and three verified regimes: 0 for first observations, O(1/n) for rare outcomes, O(n^-3) for common ones. The O(1/n) claim was wrong. |
| TD convergence claim too strong | Removed. The paper states that no convergence claim is made and why. |
| Prior unclear with unbounded TV | The estimator is identified as the Dirichlet-process (concentration 1) predictive, which is well defined on countably infinite outcomes. |
| Limited evaluation / extensions are hypotheses | Limitations states that deep-RL extensions are hypotheses. Controlled 6x6 family (TV count x channel count) added. |
| Need a learning-progress baseline | Tabular LP baseline added. |
| Model-accuracy support differs by policy | All metrics now use the fixed set of true transitions, pooled over channels. Model error is the mean total-variation distance. |
| "Statistically robust", linear-scaling claims | Removed. Welch t-tests are reported, and bold in Table 1 marks statistical ties. |
| Rename metrics | "Cumulative TV activations", "Undiscovered transitions", "Model error". |
| Quantify epsilon and gamma sensitivity | Sensitivity subsection with numbers for alpha, gamma, and epsilon. |

### Reviewer BDFX

| Comment | Change |
|---|---|
| Originality vs. learning progress | Related Work cites Oudeyer, Kim et al. 2020, and Hou et al. 2026, and narrows the claimed contribution to an analyzable PIG-based progress signal plus an accounting of components. |
| Reward lacks theory, mechanical decay | Asymptotic analysis agrees with the reviewer (O(n^-2) divergence, O(n^-3) reward). The paper states that decay alone does not separate signal from noise and names the actual mechanism (zero reward for unconfirmed outcomes). |
| PIG with same Q backend | "Reward r = PIG" ablation. |
| TPIG without bootstrapping | Main TPIG now uses gamma = 0. Bootstrapped (gamma = 0.9) is an ablation. |
| Zero-reward optimistic Q | "Optimistic Q" baseline in main comparison. |
| Prior/clipping/infinity ablations | No-clip ablation. The first-observation (infinity) rule is analyzed as the core mechanism. |
| Disagreement, exact posterior IG, aleatoric, hindsight baselines | Cited and discussed. Not implemented, stated as a limitation (they need function approximation or a known finite outcome space). |
| Figures inconsistent with metrics and headline numbers | All numbers now come from `make_tables.py` and the plotted data. |
| Convergence for fixed alpha, greedy visitation | Claim removed. |

### AI Reviewer

| Comment | Change |
|---|---|
| Headline results contradict plots | Fixed (see above). |
| Estimator undefined for unbounded successors, infinity rule determines TV reward | DP predictive stated. The paper says outright that the zero first-observation reward is what makes the TV unrewarding. |
| Eq. 3 is not realized information gain | Same as 5oU2. |
| Support-dependent metrics | Fixed-support metrics. |
| Kim 2020 and Hou 2026 not cited | Cited. Hou et al. was confirmed as an ICLR 2026 paper. |
| Comparisons do not isolate verification | Optimistic Q, PIG-reward, expected-PIG, bootstrap, self-bootstrap, clip, and tie-breaking ablations. |
| Downstream task experiment | Not done. Listed as a limitation and future work. |
| Controlled benchmark family | Added (Table 3). |
| Frame as epistemic vs. aleatoric | Introduction does this. Discussion states that TPIG's property is narrower. |
| Epsilon/alpha/gamma numbers | Sensitivity subsection. |
| Figure 1: position 5, TV activation | Caption defines cell numbering and activation. |
| Define "open-loop" | Defined in the Introduction. |
| Eq. 1 notation | Uses max over a' consistently. |

## Results that weaken the AAAI claims

- TPIG does not beat PIG on every metric. Its model error is higher than
  PIG's in 1-TV and No-TV.
- LP presses the TV less than TPIG but explores much worse.
- TPIG's advantage disappears when the TV has only 2 channels.
- TPIG requires gamma = 0 and a large alpha.

## Open items for the authors

- Confirm the FLAIRS-40 full-paper page limit (FLAIRS-39 allowed 6 pages
  plus references) and the January 2027 abstract and paper deadlines on
  EasyChair.
- Decide whether to release the code before review through an anonymized
  mirror.
- The old `../FLAIRS/` directory is an earlier draft and was not modified.
