# Iteration 073 paired 1 % duty MODEL comparison

Primary scenario uses 128 Clients, 24 h, 20 % warm-up, 32-byte samples,
the default channel, a 60/900 s two-class workload and a Gateway restart
at hour 12. The stress scenario adds 10 % control loss. Both arms use
LEGACY SF adaptation and the same framing, nominal transmit durations,
feedback, retry logic, channel and workload. Only the selector changes.
The engine models signed frame sizes and does not execute cryptography.

Start at seed 1900 in each scenario. Use the engine precision rule: start with 10 paired seeds and add batches of 10 until the relative half-width is at most 5 % or 60 pairs have run.
Use the existing paired 95 % bootstrap interval and report FRESHNESS
minus ROTATION. Primary metric is mean normalized age. Require the
upper bound below zero in the primary scenario to claim improvement.
Also require zero starved Clients and no observed regression in paired
worst-client normalized age, maximum delivery gap or observed restart
recovery maximum. Missing guardrail evidence cannot pass. The stress
scenario checks generalization and cannot rescue a failed primary result.

Report both scenarios, all seeds, unique deliveries, duplicates, delivery
fairness, gap tails, control and data airtime, and recovery. A recovery
summary includes only observed recovery events. Energy is unavailable
without a calibrated current/voltage model. The MODEL uses nominal
airtime and provides no physical evidence about ERR-139.
