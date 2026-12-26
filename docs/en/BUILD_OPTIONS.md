# Build options

[Home](../../README.md) · [Setup and field test](BENCH_RUNBOOK.md) · [Protocol](SCHEDULED_LINK.md) · [Results](PROGRESS.md) · [简体中文](../zh-CN/BUILD_OPTIONS.md)

The factory image is `pio run -e heltec_wifi_lora_32_V3_secure` with no
options. Install the project toolchain first. Each option below is a
compile-time macro. Build every board of a run with the same options and
record them with the run. The Gateway
reports its SF options and its group selection rule in `SCHEDULE_CONFIG`,
and every board reports `loop_watchdog` in `STATUS`.
[Toolchain setup](../agents/VERIFY.md#prerequisites)

## Firmware options

| Macro | Values | Default | Effect | Shown in serial status |
|---|---|---|---|---|
| `ADAPTIVE_LORA_ADR_RULE` | `0`, `1`, `2` | `0` | SF rule on the Gateway. `0` is the delivery-window rule, `1` the EWMA margin rule, `2` the Kalman margin rule. | `adr_rule=LEGACY`, `MARGIN_EWMA` or `MARGIN_KALMAN` |
| `ADAPTIVE_LORA_FIXED_SF_COMPARISON` | defined | off | The Gateway grants every DATA slot at SF7. Use it for a matched baseline run. | `adr_rule=FIXED_SF` |
| `ADAPTIVE_LORA_REQUEST_SF_START` | `0`, `1` | `0` | A session without an earlier delivery starts a trial at the lowest DATA SF that its first Request margin supports, instead of SF7. It relies on the Request-to-DATA SNR offset, which needs calibration first (ADR-060). | `adr_options=request_sf_start` |
| `ADAPTIVE_LORA_EARLY_DOWNSHIFT` | `0`, `1` | `0` | A locked Client tries the next lower SF after three first-attempt deliveries instead of six, so a stale higher-SF reservation ends sooner (ERR-092). The lower SF still needs the rule's SNR or margin condition. | `adr_options=early_downshift` |
| `ADAPTIVE_LORA_SF10_RETRY` | `0`, `1` | `0` | An SF10 trial survives one loss when the Request margin supports SF10, because the Gateway cannot tell a lost Grant from lost DATA (ERR-095). | `adr_options=sf10_retry` |
| `ADAPTIVE_LORA_SCHEDULER` | `0`, `1` | `0` | Group selection rule on the Gateway (ADR-075). `0` is the rotation in registry order. `1` is the freshness rule: it ranks registry positions by the expected reduction of information age, learned from what each poll returned, packs them under the exact frame reservation, and prioritizes positions waiting at least twice the current rotation sweep, longest wait first. Both rules use the same frame reservation, Request SF, payload ceiling and airtime admission. Clients accept either rule's groups. [Freshness scheduling](../research/FRESHNESS_SCHEDULING.md) | `scheduler=ROTATION` or `FRESHNESS` |
| `ADAPTIVE_LORA_GATEWAY_DUTY_PRICING` | `0`, `1`, `2` | `0` | Experimental Gateway pricing for `ADAPTIVE_LORA_SCHEDULER=1`. When the duty budget binds, `1` prices the squared-age gain of each roster prefix against its expected signed control airtime. `2` uses a linear age gain. Both remain opt-in after the [MODEL comparison](../research/FRESHNESS_SCHEDULING.md#gateway-duty-pricing-iteration-064). | `scheduler=FRESHNESS` |
| `ADAPTIVE_LORA_SECURE_APP_ONLY` | defined | off | Makes `application` the default Client workload: for a schema 1 record and for console staging. A schema 2 or 3 record names its own workload, which wins. With `application` the Client queues no synthetic sample; the application submits payloads, or the operator sends `probe`. [Configuration](CONFIGURATION.md#provisioned-settings) | `workload=application`, `auto_sample=0` |
| `ADAPTIVE_LORA_LOOP_WATCHDOG` | `0`, `1` | `1` | Adds the Arduino loop task to the ESP-IDF task watchdog at the end of setup. A loop that stops returning for 5 s resets the board. Setup runs before the watchdog, so a radio that does not answer reports `RADIO_INIT` with `result=failed` and the console stays usable (ERR-098). Set `0` only to debug with a breakpoint. | `loop_watchdog=1` or `0` |

Combined SF options appear joined by `+`, for example
`adr_options=request_sf_start+sf10_retry`, and the factory image reports
`adr_options=none`. The SF options and the scheduler rule change Gateway
decisions. The application-only option changes the default Client
workload. Omit macros marked `defined` to turn them off. A value of `0`
still defines the macro.

**Evidence.** The default policy is Algorithm 3 with the session-start
rules of ADR-060 and the boosted Request rules of ADR-078 and ADR-081. The SF options are host-model results and are NOT
MEASURED in the field. The request-margin start relies on the
Request-to-DATA SNR offset: in the 24-hour rotation model it cost
2.4–3.8% of the deliveries, because a session that starts above its need
stays there until the slower downshift. `ADAPTIVE_LORA_SF10_RETRY` raised
the mean worst delivery gap of every ADR rule over eight seeds. Both stay
off. [Model results](PROGRESS.md#secure-rotation-experiment)

The freshness rule is a host result: native tests over the production
state machines and a frame-level model. Its gains and its costs depend
on the reporting mix and the load, and they are NOT MEASURED on air. It
stays off until a bench run compares both rules.
[Comparison of both rules](../research/SCHEDULER_COMPARISON.md) ·
[Freshness scheduling](../research/FRESHNESS_SCHEDULING.md#results)

## Build an option image

For a matched FRESHNESS run, select **heltec_freshness** in the VS Code
environment picker. Use **Upload and Monitor** for each board after
the [bench preflight](BENCH_RUNBOOK.md). Check `scheduler=FRESHNESS`
in the Gateway's `SCHEDULE_CONFIG`. For a build alone, run
`pio run -e heltec_freshness`. The preset adds only
`-DADAPTIVE_LORA_SCHEDULER=1`. Select `heltec_wifi_lora_32_V3_secure`
to return to ROTATION.

Use a separate build directory and a dedicated shell for each option
set. The following four sets, the FRESHNESS preset and the factory image cover the firmware
matrix in [CI](CI.md#what-each-gate-checks).

| Build directory | `PLATFORMIO_BUILD_SRC_FLAGS` |
|---|---|
| `.pio/secure-app-build` | `-DADAPTIVE_LORA_SECURE_APP_ONLY=1` |
| `.pio/secure-ewma-options` | `-DADAPTIVE_LORA_ADR_RULE=1 -DADAPTIVE_LORA_REQUEST_SF_START=1 -DADAPTIVE_LORA_EARLY_DOWNSHIFT=1 -DADAPTIVE_LORA_SF10_RETRY=1` |
| `.pio/secure-kalman-debug` | `-DADAPTIVE_LORA_ADR_RULE=2 -DADAPTIVE_LORA_LOOP_WATCHDOG=0` |
| `.pio/secure-fixed-sf` | `-DADAPTIVE_LORA_FIXED_SF_COMPARISON=1` |

In PowerShell, select the directory and flags from one row and build.
Use a single quoted value for all its flags.

```powershell
$env:PLATFORMIO_BUILD_DIR = '.pio/secure-app-build'
$env:PLATFORMIO_BUILD_SRC_FLAGS = '-DADAPTIVE_LORA_SECURE_APP_ONLY=1'
pio run -e heltec_wifi_lora_32_V3_secure
```

In a POSIX shell, set the same variables on the `pio` command with
`PLATFORMIO_BUILD_DIR=… PLATFORMIO_BUILD_SRC_FLAGS='…' pio run -e heltec_wifi_lora_32_V3_secure`.
To upload an option image, use the same directory and flags with
`-t upload --upload-port COMx`, replacing `COMx` with the observed port.
Pass the matching artifacts to the installer, for example
`--build-dir .pio/build/heltec_freshness` for the FRESHNESS preset.
Send `status` after upload and check the reported options.
[Upload and provision](BENCH_RUNBOOK.md)

## Host options

| Name | Kind | Effect |
|---|---|---|
| `ADAPTIVE_LORA_NATIVE_TEST` | Macro set by `env:native` | Builds the production modules against the host fakes. Never set it for firmware. |
| `ADAPTIVE_LORA_LONG_SOAK` | Macro | Builds `test_secure_link` with only the stationary 128-Client sweep: `1` for seeds 41–48, or one seed from 41 to 48. |
| `ADAPTIVE_LORA_MBEDTLS_DIR` | Environment variable | Mbed TLS 3.6.6 source directory for the native tests, when PlatformIO's copy is elsewhere. |

The native tests take macros through `PLATFORMIO_BUILD_FLAGS`, for example
`PLATFORMIO_BUILD_FLAGS=-DADAPTIVE_LORA_SF10_RETRY=1 pio test -e native -f test_adr_policy -f test_secure_link`.
The [verification matrix](../agents/VERIFY.md#verification-matrix) runs
the suites once with the defaults and once with all SF options.
