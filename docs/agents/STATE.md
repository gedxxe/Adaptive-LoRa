# Current state

Step 3 of the [reading order](README.md#reading-order). Where the work
stands and which record numbers come next. Replace old text here. The
history is in the [build memory](../en/BUILD_MEMORY.md).

`python tools/check_consistency.py` compares the table with `VERSION`,
`platformio.ini` and the records. Keep the row names.

<!-- state:start -->
| Field | Value |
|---|---|
| Firmware | `0.3.0-alpha.1` |
| Default build | `heltec_wifi_lora_32_V3_secure` |
| Wire versions | 7 only. Older versions are in the tag `v0.2.0-alpha.7`. |
| Last iteration | 088 |
| Last error entry | ERR-164 |
| Last decision | ADR-110 |
| Next numbers | Iteration 089, ERR-165, ADR-111 |
| Milestones | M0–M2 physical IN PROGRESS. M3–M8 host evidence only. |
<!-- state:end -->

ADR-029, ERR-039 and ERR-040 were never assigned.

## Last iteration

Iteration 088 states the research questions and the contribution, names
the two modes in plain words, and reduces the documents, records and logs
to what is current (ADR-110). No firmware change.
[Build record](../en/BUILD_MEMORY.md#iteration-088-repository-cleanup-and-research-questions)

## In flight

Work that has started but is not merged. Remove a row when its pull
request merges or closes.

| Branch | Work | State |
|---|---|---|
| `claude/088-repo-cleanup` | Cleanup of iteration 088 | Open for the owner's review |

## Next

1. Prepare the test of one pair outdoors: profile `ID_920_923`, the
   supplied dipole antennas (about 3 dBi nominal, not measured), 32 B and
   64 B payload, commands for macOS, record sheet and analysis (B1, B4,
   B8, B9).
2. Security timing and radio timing on the same pair (B2, B3).
3. Freshness Mode against Rotation Mode on air, once enough boards exist
   (B13).
4. Settings of the owner for CI, and the Pillow review by 2027-01-21 UTC
   (H23).

[Backlog](BACKLOG.md)

## Open risks

- Range, radio timing, Client security timing, the watchdog reset, the
  `alora_nvs` migration and delivery with several Clients are NOT MEASURED.
- The gains of Freshness Mode are host results over a modeled channel.
- A board with a schema 1 or 2 record stays silent until it gets a
  regional profile (F17).
- Under a duty limit every reset silences a board for one window, 3,600 to
  3,656.25 s at 1 h (F18).
- Schedule revision 4 and older boards do not work together. Update every
  board of a network.
- A flash rollback can restore revoked credentials, and physical access
  exposes them. Hardware security stays off during research (ADR-074).
- The regional checks apply the listed limits. They do not establish
  legal compliance; the site decision is the owner's (B8).

The full list with controls and tests is in
[failure modes](../en/ASSURANCE.md#failure-modes).
