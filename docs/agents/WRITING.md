# Writing and claims

The repository is meant to support peer-reviewed publication. Readers
should be able to check every statement against code, a log or a
measurement. Write so that a reviewer finds nothing to discount.

## Voice

Match the existing pages. They read like an engineer's notes for a
colleague who will repeat the work.

- Short declarative sentences in the present tense. "The Gateway sends
  a Beacon at SF9." "A retry sends the same bytes and packet identity."
- Exact values with units: 15 s, 32 B, 0.698 s, 22 dBm requested.
- Name the actor. Gateway, Client, Beacon, Request, Grant, DATA and ACK
  bitmap are capitalized protocol terms.
- Procedures use numbered steps and imperative headings, such as "Flash
  and set roles" and "Save the results".
- Put links at the end of the paragraph they support, separated by ` · `.
- State a limit where it applies: "Physical retune time and drift still
  need measurement." Do not collect limits in a disclaimer section.

Leave out:

- Promotional or inflated words: novel, state-of-the-art, cutting-edge,
  robust, seamless, powerful, comprehensive, revolutionary, game-changing.
- Filler and stock phrasing: leverage, utilize, delve, crucial, pivotal,
  holistic, empower, unlock, streamline, "it is worth noting", "in
  order to", "plays a key role".
- Intensifiers without a number: significantly, dramatically, greatly,
  highly, extremely.
- Emoji, exclamation marks, rhetorical questions, and bold used for
  emphasis inside sentences.
- Opening and closing summaries that repeat the section.
- Sentences that contrast a claim nobody made ("This is not just X, it
  is Y").

| Avoid | Write |
|---|---|
| The robust adaptive scheme ensures reliable delivery. | Eight Clients delivered every frame in the fake-radio test. Physical delivery is NOT MEASURED. |
| Supports 128 nodes simultaneously. | Rotates up to 128 registered Clients through groups of at most eight per 15 s frame. |
| SF9 control significantly reduces airtime. | With SF9 rather than SF10 control, modeled Gateway control TX is 2.361 s per frame instead of 4.272 s. |
| Leverages a Kalman filter for intelligent ADR. | The optional Kalman rule forecasts Request SNR one eligible report ahead. |

## Claims and evidence

Every quantitative or behavioral claim names its evidence. Use these
labels, and do not promote one to another.

| Evidence | Example wording |
|---|---|
| Compile | "All six ESP32 builds returned 0." |
| Native test | "Production state machines over a fake radio", "native fault injection" |
| Analytical model | "Computed with the production airtime functions" |
| Simulation | "Seeded model, ideal control, provisional decode curve" |
| Operator report | "The operator reported …" with "raw capture unavailable" when true |
| Physical measurement | Instrument, setup, sample count and log path |

- The [assurance page](../en/ASSURANCE.md#evidence-classes) rolls these
  labels up into HOST VERIFIED, SIMULATED, HARDWARE VERIFIED, FIELD
  VERIFIED and NOT VERIFIED. Use the classes only in its tables.
- Unknown physical quantities are NOT MEASURED, NOT AVAILABLE or TBD.
- A simulation or model is never RF proof. Say which assumptions it
  makes: ideal timing, independent loss, provisional thresholds.
- Scope capacity claims to what was tested. The registry size, the
  number of Clients per frame and the delivery gap are different
  quantities.
- A comparison needs matched conditions: the same route, antenna
  placement, offered load, control PHY, period and retry policy.
- Report per-Client gaps and spread across repeated runs, not only
  averages.
- An ACK confirms that the receive callback accepted the packet. It does
  not confirm storage downstream.
- Regulatory compliance is outside the evidence in this repository.
  Write "confirm the permitted frequency, EIRP and airtime" rather than
  implying compliance.

## Neutrality

Keep customer identities, employer or site names, internal code names,
private systems, personal names, workstation paths and device serial
identifiers out of tracked files and PR text. Refer to "the owner" or
"the operator" in records. Energy monitoring is the application domain,
not a product.

The repository is public and its commit history names the author. For a
double-blind venue, cite an anonymized snapshot at a pinned commit, not
this repository.

## English and Chinese

English is canonical. When a decision or operator procedure changes,
update the Chinese companion in the same change.

- Keep numbers, commands, serial tokens and equations identical. The
  consistency checker compares the `math` blocks and the provisioning
  commands.
- A Chinese heading that other pages link to carries an explicit
  `<a name="…">` anchor with the English slug, so the same fragment
  works in both languages.
- Follow the terms already used on the Chinese pages. Protocol tokens
  such as Request, Grant, DATA and `APP_PAYLOAD` stay in English.
- Agent pages in this folder are English only.

## Formulas and figures

- Take symbols from the [symbol table](../en/SCHEDULED_LINK.md#airtime-and-slot-budget).
  One symbol has one meaning in every page and listing (ADR-108).
- Write inline formulas as ``$`...`$`` and blocks as ` ```math `. Use
  `\mathrm{}` for names. GitHub refuses `\operatorname`. Write `\lvert`
  and `\rvert` in table cells. Look at the page on GitHub before merging.
- Draw figures with `tools/figures`: Times, white background, thin lines,
  the fixed colours and a caption in the file. Read times and sizes from
  the model or name their source. Never draw an invented measurement.
- When a listing changes, change `adaptive-algorithm.tex` and render the
  PNG files with the commands of the
  [figure register](../references/FIGURE_SOURCE_REGISTER.md).

## Records

Build memory, error and decision entries use the same voice. Write what
was run, what it returned and what remains unknown. If an earlier entry
was wrong, add a correction that names it. Do not rewrite a result.
Older and superseded entries live in the index of each record, and their
full text in Git (ADR-110).
