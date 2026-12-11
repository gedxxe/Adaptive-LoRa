# Iteration 064 linear age gain preregistration

Evidence class is MODEL. At 10 % duty, the first ratio rule reduced
mean normalized age by 0.116 against FRESHNESS and was 0.031 higher
than ROTATION (paired 95 % t interval [−0.027, 0.089], 50 seeds).
The traces show 147.6 sent frames/h against 143.3 for FRESHNESS and
168.6 for ROTATION. The fast-class normalized ages were 4.192, 4.583
and 4.175, respectively. Slow-class ages were 0.770, 0.799 and 0.737.
The price recovers some polling opportunities. The ratio's numerator
still favors large absolute ages quadratically when the objective is
average age normalized by each Client's period.

Hypothesis. Estimate the change in normalized age in one delivery,
using the learned reporting rate as the inverse-period proxy. In the
binding branch, replace the squared-age difference in the ratio rule
with the linear age difference. Use that gain both to order unforced
positions and to value the same calendar-feasible roster prefixes.
Keep the Request and delivery probabilities, the expected-airtime
denominator, the binding test, forced priority and the fallback.
The candidate will lower mean normalized age against both ROTATION
and FRESHNESS at 1 % and 10 %. The unconstrained candidate must match
FRESHNESS on every seed and show no primary regression against ROTATION.

Use the same scenarios, metric families, stopping rule and promotion
criterion as the first plan. Start at 1060, the first evaluation seed
past the first plan's maximum, and pair all policies on these new seeds.
Include the first ratio rule as a secondary comparison on those seeds.
Keep the candidate opt-in if either duty scenario fails the primary
criterion of paired 95 % t upper bounds below zero against both baselines.
