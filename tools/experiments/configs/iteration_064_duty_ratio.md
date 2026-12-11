# Iteration 064 duty pricing preregistration

Evidence class is MODEL. The baseline replay uses the iteration 059
scheduling plan's 16-Client two-class workload, LEGACY SF policy, 24 h
duration and default 20 % warm-up. It selects the unconstrained,
1 % and 10 % model profiles from that plan and enables lattice traces.

Hypothesis. When the remaining Gateway duty budget binds, maximizing
expected freshness-index gain per expected Gateway transmit time across
calendar-feasible roster prefixes lowers mean normalized age against
both ROTATION and FRESHNESS in both duty scenarios. Without a binding
duty budget, the candidate must match FRESHNESS on every seed and show
no regression against ROTATION on the primary metric.

The candidate retains the existing ranked order and compares the
successive prefixes of its calendar packing. Its price is the Beacon
airtime plus the Grant and four bitmap airtimes multiplied by the
estimated probability of at least one valid Request. The latter uses
the complement of the product of the individual no-Request
probabilities. It assumes independence. Prefer an admissible prefix,
then more forced positions, then the highest gain per expected airtime.
Use the ordinary selector when no duty rule can bind at a full-roster
transmission every lattice point or when the remaining budget covers
that worst case through one accountant bucket plus the current frame.
Keep the conservative accounting and the calendar admission in place.

The JSON plan specifies the scenarios, metric families, paired
evaluation seeds starting at 1000, fixed bootstrap seed, and the
contract's 10-seed batches and 5 % precision threshold against
ROTATION with a 60-seed cap. Report both candidate contrasts for every
scenario, using the paired 95 % t interval and the contract's other
statistics. A duty scenario supports promotion only if the upper ends
of both primary intervals are below zero. Investigate any primary
failure using the preregistered frame traces and Client outcomes.
