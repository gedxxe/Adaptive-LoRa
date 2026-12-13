# Iteration 076 paired population validation

Fix ten paired validation seeds (2600 to 2609) per cell. Use 1, 2, 4, 8,
32 and 128 Clients at 1 % modeled duty, 24 h, 3 h warm-up, 32-byte
payload, the same offered traffic and 10 % control loss. Use LEGACY SF
adaptation for both ROTATION and FRESHNESS. Compare the steady arm and
a separately modeled Gateway restart at hour 12. The restart arm's
whole-window metrics include downtime. Separately report time from
restart to first successful Gateway delivery, and count missing
observations.

Report normalized AoI, Jain delivery, starvation, p95/p99 gap,
worst-client inter-delivery gap, unique deliveries and duplicates.
Use the paired bootstrap interval for AoI. Report the existing
per-client maximum observed inter-delivery gap separately from the
starvation definition, which also counts gaps to observation edges.
Do not treat a null gap as zero or an unobserved recovery as a pass.
Both arms must have zero starvation and no increased worst-client
gap to support a reliability improvement claim.

This is a nominal-airtime selector comparison. Firmware admission
headroom and real SPI, crypto and RF timing require distinct evidence.
