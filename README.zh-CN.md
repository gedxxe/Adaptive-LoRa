# Adaptive-LoRa

*Adaptive TDMA Group Selection from Poll Outcomes in Airtime-Constrained Single-Radio LoRa*

[English](README.md) · [研究报告（英文）](docs/research/README.md) · [烧录与现场测试](docs/zh-CN/BENCH_RUNBOOK.md)

Adaptive-LoRa 是面向仪表和传感器的无线网络。一台网关通过 LoRa（一种低速远距离无线技术）收集最多 128 块板卡（称为客户端）的短读数。每块板卡只有一个射频，同一时刻只能发送或接收。因此网关以 15 秒为一帧，每帧只询问少数客户端。

询问会占用空口时间，而网关不知道谁有新读数。本项目研究一个问题：如果只能从以往询问的结果中学习，网关下一次应当询问哪些客户端？

![网关与客户端共用一个 LoRa 信道，同一时刻只有一个报文在空中](docs/research/figures/adaptive-architecture.svg)

仓库包含 ESP32-S3 固件、仿真模型、运行记录和研究报告。

> **状态：研究原型。** 所有结果均来自计算、模型和主机测试。通信距离、射频时序、能耗和空口交付均为 NOT MEASURED。

## 研究问题

年龄指最新收到的读数自采集以来经过的时间，除以该客户端的上报周期。年龄为 1 表示数据已有一个周期之久。

| | 问题 | 目前的回答 |
|---|---|---|
| RQ1 | 根据以往轮询结果选择客户端，数据是否比固定轮换更新？ | 模型中是：48 个场景中有 46 个，年龄低 4.1 至 28.4 %。没有占空比限制时，年龄为 0.7 至 3.6，轮换为 0.8 至 4.4。 |
| RQ2 | 代价是什么？ | 最长轮询等待约增加一倍：128 个 SF7 客户端时为 86 帧，轮换为 43 帧。客户端的发射时间更长。 |
| RQ3 | 学习到的需求在什么情况下有用？ | 上报周期不同且没有占空比限制时有用。1 % 占空比、64 或 128 个客户端时没有帮助。 |
| RQ4 | 这些结论在空口是否成立？ | NOT MEASURED |

## 本研究的贡献

基于年龄的规则、队列未知时的轮询以及 LoRa 上的时隙都是已有工作。我们没有找到把以下几点结合起来的先前工作。该检索不是系统综述。

<!-- GAP w1-related-work -->

- 网关从三种轮询结果估计客户端的上报频率和链路质量：没有 Request、有 Request 但没有 DATA、DATA 已接受。客户端不为此发送任何额外内容。
- 一次决策为 15 秒的帧选出多个速率不同的客户端。发送之前已计入签名控制报文、重试和空口时间限制。
- 在同一网关会话内，每个客户端都会在 $`R+N-1`$ 个已发送帧内再次被轮询，估计有误时也是如此。

[相关工作、证明与证据（英文）](docs/research/README.md)

<a name="mode-comparison"></a>

## Adaptive-LoRa（新鲜度模式）与 Adaptive-LoRa（轮换模式）的对比

射频、报文、安全机制和客户端固件都相同，区别只在网关如何决定轮询谁。轮换模式（Rotation Mode）像点名一样按列表顺序进行。新鲜度模式（Freshness Mode）先选等待过久的客户端，再按一次轮询预计能降低多少数据年龄对其余客户端排序。

| | 新鲜度模式 | 轮换模式（默认） |
|---|---|---|
| 下一批客户端 | 逾期者优先，然后是预计收益最大者 | 列表中的下一批 |
| 是否从以往轮询中学习 | 是 | 否 |
| 某客户端放不进本帧 | 跳过，尝试下一个 | 结束本帧的分组 |
| 轮询没有应答 | 可以很快再次轮询 | 等待一整轮 |
| 最长轮询等待 | $`R+N-1`$ 个已发送帧，$`R=\max(2,2W)`$ | $`W`$ 个已发送帧，即一轮 |
| 适用情况 | 客户端多于一帧容量，且关注平均年龄 | 最长等待必须短，或需要基线 |
| 网关构建 | `heltec_freshness` | `heltec_wifi_lora_32_V3_secure` |

$`N`$ 是已登记的客户端数，$`W`$ 是一轮的长度。所有客户端都能放进一帧时，两种模式选出的分组相同。

![轮换模式按登记顺序取下一批客户端，新鲜度模式对所有客户端排序后填充本帧。](docs/research/figures/scheduler-comparison-rules.png)

## 主要结果

模型包含 48 个场景，客户端为 16、64 或 128 个，每个场景 20 个种子。所有 95 % 区间均不含零。[日志](logs/test/iteration-087-slot-times.log)

| 场景 | 年龄较低的模式 | 新鲜度模式的年龄 | 轮换模式的年龄 |
|---|---|---:|---:|
| 24 个，无占空比限制 | 新鲜度模式 22 个，轮换模式 2 个 | 0.667 至 3.556 | 0.760 至 4.436 |
| 8 个，1 % 占空比，16 个客户端 | 新鲜度模式 8 个 | 6.417 至 9.462 | 7.238 至 11.680 |
| 16 个，1 % 占空比，64 和 128 个客户端 | 新鲜度模式 16 个 | 18.654 至 62.976 | 22.906 至 82.616 |

以下情况中新鲜度模式更差或没有帮助：

- 16 个客户端随机上报且负载较轻时，年龄高 1.2 % 和 1.9 %。
- 第二个模型中，16 个客户端、10 % 占空比限制时年龄更高：1.602，轮换模式为 1.478。
- 1 % 占空比、64 或 128 个客户端时，两种模式的数据都已有数十个周期之久。
- 已知上报周期的规则在 14 个场景中的 6 个更好。
- 已关机的客户端会继续吸引轮询，对其他客户端的影响尚无定论。

<!-- GAP w4-results -->

[全部结果（英文）](docs/research/README.md#7-results)

## 网关与客户端算法

算法 1 在新鲜度模式的网关上运行。算法 2 在两种模式的每个客户端上运行。[LaTeX 源文件](docs/research/figures/adaptive-algorithm.tex)

<a name="algorithm-1-gateway-scheduling"></a>

### 算法 1（网关调度）

每个 Beacon 之前，网关估计轮询各客户端的结果，对客户端排序，并按此顺序填充本帧。

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="算法 1。估计各客户端的轮询结果，排序，并加入能放进本帧的客户端。" width="520">

| 符号 | 含义 |
|---|---|
| $`i`$、$`N`$、$`k`$ | 客户端的注册位置、位置总数、帧编号。 |
| $`s_i`$、$`s_i^{\mathrm{R}}`$、$`\ell_{\max}`$ | 期望与预留 DATA SF 中的较大者、Request SF、载荷上限（字节）。 |
| $`W`$、$`R`$ | 轮换模式一次循环的已发送帧数；客户端逾期前的等待帧数。 |
| $`n_i`$、$`m_i`$、$`g_i`$、$`r_i`$、$`d_i`$ | 衰减计数：轮询、收到有效 Request 的轮询、轮询间隔帧数、Request、已接受的 DATA。 |
| $`\phi_i`$、$`\tilde{g}_i`$、$`g_0`$ | 收到 Request 的轮询比例、以 $`W`$ 为上限的平均轮询间隔、先验间隔 1 帧。 |
| $`\hat{\lambda}_i`$、$`q_i`$、$`p_i`$ | 每帧估计载荷数、轮询得到 Request 的概率、Request 之后 DATA 被接受的概率。 |
| $`x_i`$、$`h_i`$、$`w_i`$ | 距上次轮询的帧数、距最近一次接受 DATA 的帧数、距上次轮询的已发送帧数。本会话中尚无轮询或 DATA 时，$`x_i=k`$，$`h_i=k+1`$。 |
| $`z_i`$ | 最新待发样本的期望年龄，不超过 $`h_i`$。 |
| $`I_i`$、$`f_i`$、$`\kappa_i`$ | 指标、逾期标志、排序键。 |
| $`\mathcal{S}_k`$、$`G`$ | 本帧的分组及其上限 8 个客户端。 |
| $`T_{\mathrm{res}}`$、$`T_{\mathrm{frame}}`$ | 为控制、DATA、重试和保护间隔预留的时间，以及 15 秒帧长。 |

| 步骤 | 含义 |
|---|---|
| `RotationSweep`（第 1 行） | 计算轮换模式在当前 SF 下轮询全部客户端所需的帧数。 |
| 估计（第 3 至 6 行） | 从以往轮询学习需求和链路。客户端无数据与 Request 丢失无法区分。 |
| 排序（第 7、8 行） | 用估计速率对年龄平方的期望减少量加权。逾期客户端优先，等待最久者在前。 |
| 装入（第 9 至 11 行） | 加入仍能放下的客户端，跳过其余客户端。 |
| 返回（第 12 行） | 按客户端 ID 排序后写入 Beacon。仅当 Beacon 按时发出时才计为一次轮询。 |

[推导、上界与限制（英文）](docs/research/README.md#5-group-selection)

<a name="algorithm-2-client-delivery"></a>

### 算法 2（客户端交付）

Beacon 列出客户端时，客户端申请时隙。只有收到匹配的 Grant 才发送 DATA，只有签名位图允许时才重发。

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="算法 2。检查 Beacon 和载荷，申请 Grant，发送 DATA，并读取每一轮的反馈。" width="520">

| 符号 | 含义 |
|---|---|
| $`i`$ | 本客户端。 |
| $`\mathit{beacon}`$ | 开启本帧并列出分组的签名报文。 |
| $`D`$、$`\lvert D\rvert`$ | 等待发送的载荷及其字节数（使用记录头时包含记录头）。 |
| $`\ell_i`$ | Beacon 允许本客户端发送的最大载荷。 |
| $`\mathit{grant}`$ | 签名的发送许可。$`\varnothing`$ 表示没有按时收到匹配的 Grant。 |
| $`\mathit{sent}`$ | 已开始过 DATA 发射时为 1，否则为 0。 |
| $`a`$、$`N_{\mathrm{r}}`$ | 从 0 开始的帧内轮次，未发射的轮次也计入；重试轮数 3。 |
| $`\mathcal{A}`$、$`\mathcal{R}`$ | DATA 已被接受的客户端，以及下一轮可以发送的客户端。 |
| $`v`$ | 本轮位图有效时为 1，否则 $`v=0`$ 且两个集合为空。 |

| 步骤 | 含义 |
|---|---|
| `ReceiveBeacon`（第 1 行） | 检查签名、会话和时序。 |
| `MyTurn`（第 2 行） | Beacon 列出本客户端，且有载荷等待。仅用于校准时钟的 Beacon 不算。 |
| `PendingPayload`（第 3、6 行） | 读取载荷。最新值队列在 Request 之前可以替换它。 |
| `SlotOpen`（第 5 行） | 按时到达 Request 时隙，且未处于会话退避期。 |
| `ReserveAirtime`（第 8 行） | 检查空口时间预算能否容纳 SF10 下的一次 Request 和四次 DATA，另加 2 秒。 |
| `RequestGrant`（第 9 行） | 发送 Request，只接受与之匹配的 Grant。 |
| `SendData`（第 13 行） | 第 0 轮使用自己的时隙，之后使用获准的重试时隙。每次发送相同的加密字节。 |
| `ReceiveBitmap`（第 14 行） | 检查签名反馈。没有有效反馈时，下一轮不能重发。 |

| 结果 | 含义 |
|---|---|
| `PENDING` | 未发送 DATA。这不是最终结果，等待中的载荷留到以后的帧。 |
| `NOT_ADMITTED` | 载荷大于 $`\ell_i`$。 |
| `ACCEPTED` | 有效位图列出本客户端。队列随后删除该记录；删除失败时记录保留。 |
| `MISSING` | 已发送 DATA，最后一轮的有效位图未列出本客户端。 |
| `UNKNOWN` | 已发送 DATA，但未收到最后一轮的有效位图。网关可能已收到载荷。 |

出厂闪存队列只在 `ACCEPTED` 后删除记录，其他结果下均保留。

## 开始使用

需要两块带天线的 Heltec WiFi LoRa 32 V3 板卡，以及所在地允许的射频配置。没有天线或 50 欧负载时切勿发射。编译固件 `0.3.0-alpha.1`：

```sh
pio run -e heltec_wifi_lora_32_V3_secure
```

两块板使用同一镜像，由凭据记录决定哪块是网关、哪块是客户端。[烧录与现场测试](docs/zh-CN/BENCH_RUNBOOK.md)说明凭据、烧录和首次交付。要使用新鲜度模式，请为网关编译 `heltec_freshness`。

重复研究结果不需要板卡。以下命令由运行记录输出主要结果：

```sh
python tools/scheduler_comparison.py
```

[全部命令（英文）](docs/research/EXPERIMENTS.md)

## 限制

- 一台网关只服务一个信道。网关故障时网络停止。
- 载荷为 32 B 时，一帧可容纳 SF7 客户端三个、SF8 或 SF9 客户端两个、SF10 客户端一个。128 是登记容量，不是一帧的容量。
- 1 % 占空比限制下每小时约可发送十帧。
- DATA 已接受不等于已存储。存储由网关上的应用完成。
- 固件会拒绝无效的射频配置，但这不能证明在某地合规。

## 仓库结构

| 目录 | 内容 |
|---|---|
| [docs/research](docs/research/README.md) | 研究报告、命令、结论依据（英文） |
| `docs/zh-CN`、`docs/en` | [协议](docs/zh-CN/SCHEDULED_LINK.md)、[配置](docs/zh-CN/CONFIGURATION.md)、[射频配置](docs/zh-CN/RF_PROFILES.md)、[运行](docs/zh-CN/OPERATIONS.md)、[测试状态（英文）](docs/en/ASSURANCE.md) |
| `src`、`include`、`test` | 固件及其测试 |
| `tools` | 模型、实验、配置和台架工具 |
| `logs` | 运行记录 |
| [AGENTS.md](AGENTS.md) | 贡献者和 AI 代理的规则（英文） |

## 引用与许可

引用时请注明所用的提交：

> Adaptive-LoRa: Adaptive TDMA Group Selection from Poll Outcomes in
> Airtime-Constrained Single-Radio LoRa, version 0.3.0-alpha.1, 2026.
> https://github.com/gedxxe/Adaptive-LoRa

[GPL-3.0-only](LICENSE) · [第三方条款](THIRD_PARTY.md) · [安全策略](SECURITY.md)
