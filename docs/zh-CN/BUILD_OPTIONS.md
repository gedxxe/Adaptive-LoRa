# 编译选项

[首页](../../README.zh-CN.md) · [烧录与现场测试](BENCH_RUNBOOK.md) · [协议](SCHEDULED_LINK.md) · [结果](PROGRESS.md) · [English](../en/BUILD_OPTIONS.md)

出厂镜像为不带任何选项的 `pio run -e heltec_wifi_lora_32_V3_secure`。先安装项目工具链。下列每个选项都是编译期宏。
同一轮测试的所有板卡使用相同选项，并随试验一同记录。网关在 `SCHEDULE_CONFIG` 中报告 SF 选项和分组选择规则，
每块板在 `STATUS` 中报告 `loop_watchdog`。[工具链配置（英文）](../agents/VERIFY.md#prerequisites)

<a name="firmware-options"></a>

## 固件选项

| 宏 | 取值 | 默认 | 作用 | 串口状态中的显示 |
|---|---|---|---|---|
| `ADAPTIVE_LORA_ADR_RULE` | `0`、`1`、`2` | `0` | 网关的 SF 规则。`0` 为交付窗口规则，`1` 为 EWMA 余量规则，`2` 为卡尔曼余量规则。 | `adr_rule=LEGACY`、`MARGIN_EWMA` 或 `MARGIN_KALMAN` |
| `ADAPTIVE_LORA_FIXED_SF_COMPARISON` | 定义即启用 | 关 | 网关把所有 DATA 时隙都授权为 SF7，用于同条件基线。 | `adr_rule=FIXED_SF` |
| `ADAPTIVE_LORA_REQUEST_SF_START` | `0`、`1` | `0` | 尚未交付过的会话直接试用首个 Request 余量所支持的最低 DATA SF，而不是从 SF7 开始。它依赖 Request 到 DATA 的 SNR 偏移，需先完成标定（ADR-060）。 | `adr_options=request_sf_start` |
| `ADAPTIVE_LORA_EARLY_DOWNSHIFT` | `0`、`1` | `0` | 已锁定的客户端在三次而非六次首传成功后试用低一级 SF，使过时的高 SF 预留更早结束（ERR-092）。低一级 SF 仍需满足该规则的 SNR 或余量条件。 | `adr_options=early_downshift` |
| `ADAPTIVE_LORA_SF10_RETRY` | `0`、`1` | `0` | Request 余量支持 SF10 时，SF10 试用可承受一次丢失，因为网关无法区分 Grant 丢失与 DATA 丢失（ERR-095）。 | `adr_options=sf10_retry` |
| `ADAPTIVE_LORA_SCHEDULER` | `0`、`1` | `0` | 网关的分组选择规则（ADR-075）。`0` 为按注册顺序轮换。`1` 为新鲜度规则：按信息年龄的期望降幅对注册位置排序，需求从每次轮询的结果中学习，并按精确帧预留装入分组；等待达到当前轮换帧数两倍的位置优先，等待最久者排在最前。两种规则使用相同的帧预留、Request SF、载荷上限和空口时间准入。客户端接受两种规则的分组。[新鲜度调度](../research/FRESHNESS_SCHEDULING.md) | `scheduler=ROTATION` 或 `FRESHNESS` |
| `ADAPTIVE_LORA_GATEWAY_DUTY_PRICING` | `0`、`1`、`2` | `0` | 适用于 `ADAPTIVE_LORA_SCHEDULER=1` 的实验性网关空口时间计价。当占空比预算成为约束时，`1` 将分组前缀的平方年龄期望降幅除以预期的签名控制帧空口时间。`2` 使用线性年龄降幅。[模型对比](../research/FRESHNESS_SCHEDULING.md#gateway-duty-pricing-iteration-064)后，两种方式仍须手动启用。 | `scheduler=FRESHNESS` |
| `ADAPTIVE_LORA_SECURE_APP_ONLY` | 定义即启用 | 关 | 使 `application` 成为客户端的默认负载类型，用于架构 1 的记录和控制台暂存。架构 2 或 3 的记录自带负载类型并以其为准。负载类型为 `application` 时，客户端不排入合成样本，由应用提交载荷，或由操作员发送 `probe`。[配置](CONFIGURATION.md) | `workload=application`、`auto_sample=0` |
| `ADAPTIVE_LORA_LOOP_WATCHDOG` | `0`、`1` | `1` | 在启动流程结束时把 Arduino 主循环任务加入 ESP-IDF 任务看门狗。主循环 5 秒未返回时复位板卡。启动流程在看门狗之前运行，因此无应答的无线芯片会报告 `RADIO_INIT` 和 `result=failed`，控制台仍可使用（ERR-098）。仅在断点调试时设为 `0`。 | `loop_watchdog=1` 或 `0` |

多个 SF 选项用 `+` 连接显示，例如 `adr_options=request_sf_start+sf10_retry`，出厂镜像显示 `adr_options=none`。SF 选项和调度规则改变网关的决策。
仅应用载荷选项改变客户端的默认负载。关闭标为“定义即启用”的宏时省略该宏。设为 `0` 仍算定义。

**证据。** 默认策略为带 ADR-060 会话起始规则和 ADR-078、ADR-081 提升时隙 Request 规则的算法 3。SF 选项只有主机模型结果，现场未测（NOT MEASURED）。
Request 余量起始依赖 Request 到 DATA 的 SNR 偏移：在 24 小时轮换模型中它少交付 2.4–3.8%，因为起始 SF 高于需要的会话要等
较慢的降档才能回落。`ADAPTIVE_LORA_SF10_RETRY` 在八个种子上使每种 ADR 规则的平均最大交付间隔变长。两者默认关闭。
[模型结果](PROGRESS.md#secure-rotation-experiment)

新鲜度规则只有主机结果：基于生产状态机的本机测试和帧级模型。其收益与代价取决于上报组合和负载，空口未测（NOT MEASURED）。
在台架对比两种规则之前保持关闭。[两种规则的对比](../research/SCHEDULER_COMPARISON.md) ·
[新鲜度调度](../research/FRESHNESS_SCHEDULING.md#results)

<a name="build-an-option-image"></a>

## 构建选项镜像

做 FRESHNESS 配对实验时，在 VS Code 中选择 **heltec_freshness** 环境，
完成[台架预检](BENCH_RUNBOOK.md)后对每块板运行 **Upload and Monitor**。
检查网关 `SCHEDULE_CONFIG` 中的 `scheduler=FRESHNESS`。仅构建时运行
`pio run -e heltec_freshness`。该预设仅增加 `-DADAPTIVE_LORA_SCHEDULER=1`。
选择 `heltec_wifi_lora_32_V3_secure` 可切回 ROTATION。

每组选项使用独立的构建目录和专用终端。以下四组选项、FRESHNESS 预设与出厂镜像对应
[CI 固件矩阵（英文）](../en/CI.md#what-each-gate-checks)。

| 构建目录 | `PLATFORMIO_BUILD_SRC_FLAGS` |
|---|---|
| `.pio/secure-app-build` | `-DADAPTIVE_LORA_SECURE_APP_ONLY=1` |
| `.pio/secure-ewma-options` | `-DADAPTIVE_LORA_ADR_RULE=1 -DADAPTIVE_LORA_REQUEST_SF_START=1 -DADAPTIVE_LORA_EARLY_DOWNSHIFT=1 -DADAPTIVE_LORA_SF10_RETRY=1` |
| `.pio/secure-kalman-debug` | `-DADAPTIVE_LORA_ADR_RULE=2 -DADAPTIVE_LORA_LOOP_WATCHDOG=0` |
| `.pio/secure-fixed-sf` | `-DADAPTIVE_LORA_FIXED_SF_COMPARISON=1` |

在 PowerShell 中选择表中一行的目录和参数再构建。该行的所有宏写在同一个引号内。

```powershell
$env:PLATFORMIO_BUILD_DIR = '.pio/secure-app-build'
$env:PLATFORMIO_BUILD_SRC_FLAGS = '-DADAPTIVE_LORA_SECURE_APP_ONLY=1'
pio run -e heltec_wifi_lora_32_V3_secure
```

在 POSIX 终端，用 `PLATFORMIO_BUILD_DIR=… PLATFORMIO_BUILD_SRC_FLAGS='…' pio run -e heltec_wifi_lora_32_V3_secure`
为命令指定相同的变量。上传选项镜像时沿用目录和参数，并加 `-t upload --upload-port COMx`。将 `COMx` 换为实测端口。
安装凭据时向安装工具传入对应产物，FRESHNESS 预设使用 `--build-dir .pio/build/heltec_freshness`。
烧录后发送 `status`，核对报告的选项。[烧录与配置](BENCH_RUNBOOK.md)

<a name="host-options"></a>

## 主机选项

| 名称 | 类型 | 作用 |
|---|---|---|
| `ADAPTIVE_LORA_NATIVE_TEST` | 由 `env:native` 设置的宏 | 用主机替身构建正式模块，固件构建不得设置。 |
| `ADAPTIVE_LORA_LONG_SOAK` | 宏 | 使 `test_secure_link` 只运行 128 客户端静止轮换测试：`1` 运行种子 41–48，或指定 41 到 48 中的一个种子。 |
| `ADAPTIVE_LORA_MBEDTLS_DIR` | 环境变量 | PlatformIO 的 Mbed TLS 3.6.6 源码不在默认位置时，为主机测试指定其目录。 |

主机测试通过 `PLATFORMIO_BUILD_FLAGS` 传入宏，例如
`PLATFORMIO_BUILD_FLAGS=-DADAPTIVE_LORA_SF10_RETRY=1 pio test -e native -f test_adr_policy -f test_secure_link`。
[验证矩阵](../agents/VERIFY.md#verification-matrix)先以默认值运行全部套件，再启用全部 SF 选项运行一次。
