# Adaptive-LoRa

*空口时间受限的单射频 LoRa 中基于轮询结果的自适应 TDMA 分组选择*

[English](README.md)

一台只有单个半双工 LoRa 射频的低成本网关，不用多通道集中器，能否监测一座工厂的能耗？每个 15 秒帧只能轮询少数仪表，而且网关不知道哪些仪表有新读数。Adaptive-LoRa 研究的是：只凭先前轮询的结果，下一帧应当轮询哪些客户端。

该规则借鉴面向信息年龄的 Max-Weight 调度（[Kadota 等，2018](https://doi.org/10.1109/TNET.2018.2873606)）和随机到达下的信息年龄研究（[Kadota 与 Modiano，2021](https://doi.org/10.1109/TMC.2019.2959774)），并以 [LoRaHART](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10) 作为考虑硬件约束的 LoRa 调度参考。

> **状态。** 以下结果均来自模型和主机测试。覆盖距离、无线时序和空中交付均为 NOT MEASURED。

**首对台架板卡：** 两块板都选择 `heltec_wifi_lora_32_V3_secure`。[首次构建检查](docs/zh-CN/BENCH_RUNBOOK.md#flash-the-firmware)

## 研究问题

| | 问题 | 目前的回答 |
|---|---|---|
| RQ1 | 在相同的帧、安全机制和空口限制下，新鲜度模式的数据是否比轮换模式更新？ | 48 个仿真场景中有 46 个是，年龄低 4.1 至 28.4 % |
| RQ2 | 代价是什么？ | 最长等待变长。128 个 SF7 客户端时最长间隔为 86 个已发送帧，轮换模式为 43 |
| RQ3 | 学习需求在什么情况下有用？ | 上报周期不同且没有占空比限制时有用。1 % 占空比、64 或 128 个客户端时没有帮助 |
| RQ4 | 这些结论在空中是否成立？ | NOT MEASURED |

## 创新点

基于年龄的规则、队列未知时的轮询以及 LoRa 上的 TDMA 都是已有工作。我们没有找到把以下几点结合起来的先前工作：

1. **只从轮询结果学习。** 网关根据“无 Request”“有 Request 但无 DATA”“DATA 已接受”三种结果估计每个客户端的上报速率和链路质量。报文不增加字段。
2. **分组符合真实的帧。** 规则在一个射频上填充 15 秒时隙表，其中包括签名控制报文、重试以及各客户端不同的 SF，并遵守空口时间限制。
3. **等待有上界。** 即使估计有误，每个客户端也会在 $`R+N-1`$ 个已发送帧内再次被轮询。
4. **证据来自固件代码。** 模型和主机测试直接链接生产固件的选择器，不利于该规则的结果也一并报告。

[最接近的工作、证据与结论边界](docs/research/README.md)

<a name="mode-comparison"></a>

## Adaptive-LoRa（新鲜度模式）与 Adaptive-LoRa（轮换模式）的对比

两种模式是同一套无线系统，区别只在网关的一个决定：下一帧轮询哪些客户端。轮换模式（Rotation Mode）像点名一样按列表顺序进行。新鲜度模式（Freshness Mode）先轮询预计能让数据年龄下降最多的客户端。

| 项目 | 轮换模式（默认） | 新鲜度模式 |
|---|---|---|
| 每帧要回答的问题 | 轮到谁了？ | 轮询谁能让数据最新？ |
| 使用的信息 | 列表位置和 SF | SF 和先前轮询的结果 |
| 学习上报速率和链路质量 | 否 | 是 |
| 某客户端放不进本帧 | 本帧不再添加 | 尝试排序中的下一个客户端 |
| 轮询无应答 | 等待一整轮 | 可以很快再次轮询 |
| 最长轮询等待 | 一轮，$`W`$ 个已发送帧 | $`R+N-1`$ 个已发送帧，$`R=\max(2,2W)`$ |
| 平均年龄，48 个仿真场景 | 2 个场景更低 | 46 个场景更低 |
| 最长间隔，128 个 SF7 客户端 | 43 个已发送帧 | 86 个已发送帧，上界 213 |
| 适用 | 间隔要短且可预测，或作为基线 | 客户端多于一帧容量且要求数据新 |
| 构建 | `heltec_wifi_lora_32_V3_secure` | 网关使用 `heltec_freshness` |

射频、报文、帧、安全机制、SF 自适应、空口限制和客户端固件都相同。客户端只跟随 Beacon，无需对应选项。所有客户端都能放进一帧时，两种模式选出的分组相同，因此只有一个客户端的测试无法比较两者。

![两种规则并列。轮换模式按注册顺序取下一批客户端，新鲜度模式对所有客户端排序后填充本帧。](docs/research/figures/scheduler-comparison-rules.png)

[推导、图表与优缺点](docs/research/SCHEDULER_COMPARISON.md) · [全部结果](docs/research/RESULTS.md) · [构建选项](docs/zh-CN/CONFIGURATION.md#build-options)

## 空口时间预算

```math
\begin{aligned}
T_{\mathrm{sym}}(s)&=2^{s}/B,\\
T_{\mathrm{air}}(L,s)&=\left[20.25+5\max\!\left(0,\left\lceil
                 \frac{8L+44-4s}{4s}\right\rceil\right)\right]T_{\mathrm{sym}}(s),\\
T_{\mathrm{slot},i}&=T_{\mathrm{air}}(\ell_i+28+4+16,\,s_i)+\delta,\\
T_{\mathrm{ctrl}}+T_{\mathrm{data}}+N_{\mathrm{r}}T_{\mathrm{retry}}+T_{\mathrm{tail}}
  &\le T_{\mathrm{frame}}=15\,\mathrm{s},\\
T_{\mathrm{air}}(L,s)+T_{\mathrm{wd}}&\le A_{\mathrm{rem}}(t).
\end{aligned}
```

扩频因子 $`s`$ 为 7 至 10，带宽 $`B`$ 为 125 kHz，前导码 8、编码率 4/5、显式帧头及 CRC。$`L`$ 为编码后的报文字节数。DATA 包含 $`\ell_i`$ 字节应用载荷、28 字节帧头、4 字节会话字段和 16 字节认证标签。帧预算包含签名控制报文、保护时间 $`\delta`$ 和 $`N_{\mathrm{r}}=3`$ 轮重试。仅当报文空口时间与 2 秒驱动看门狗 $`T_{\mathrm{wd}}`$ 之和不超过 $`A_{\mathrm{rem}}(t)`$（所有有效接入规则下剩余的空口时间）时才发射。[各项说明](docs/zh-CN/SCHEDULED_LINK.md#airtime-and-slot-budget)

## 网关与客户端算法

算法 1 在新鲜度模式的网关上运行。算法 2 在两种模式的每个客户端上运行。[LaTeX 源文件](docs/research/figures/adaptive-algorithm.tex)

<a name="algorithm-1-gateway-scheduling"></a>

### 算法 1（网关调度）

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="算法 1。估计轮询结果，对客户端排序，选择符合帧预算的分组。" width="520">


<details>
<summary>算法 1 的符号</summary>

| 符号 | 含义 |
|---|---|
| $`i`$、$`N`$、$`k`$ | 客户端的注册位置、位置总数、格点帧。 |
| $`s_i`$、$`s_i^{\mathrm{R}}`$、$`\ell_{\max}`$ | 预留 DATA SF、Request SF 及 DATA 字节上限。 |
| $`W`$、$`R`$ | 按同样的 SF 和载荷上限计算的参考循环长度（发送轮次）。等待达到 $`R`$ 轮的客户端优先。 |
| $`n_i`$、$`m_i`$、$`g_i`$、$`r_i`$、$`d_i`$ | 衰减计数：轮询、收到有效 Request 的轮询、轮询间隔帧数、Request、已接受的 DATA。 |
| $`\phi_i`$、$`\tilde{g}_i`$ | 收到 Request 的平滑轮询比例及平均轮询间隔。间隔以 $`W`$ 为上限，否则很少被轮询的客户端会被误判为空闲。$`g_0`$ 为 1 帧。 |
| $`\hat{\lambda}_i`$、$`q_i`$、$`p_i`$ | 每帧估计到达速率（限制在给定区间）、此刻轮询获得 Request 的概率、Request 之后 DATA 被接受的概率。 |
| $`x_i`$、$`h_i`$、$`w_i`$ | 距上次轮询的帧数、距最近一次接受 DATA 的帧数、距上次轮询的发送轮次。 |
| $`z_i`$ | 泊松源至少有一次到达时，最新待发样本的期望年龄。 |
| $`I_i`$、$`f_i`$、$`\kappa_i`$ | 指标、优先标志和排序键。优先的客户端中等待最久者在前，同分按注册位置排序。 |
| $`\mathcal{S}_k`$、$`G`$、$`T_{\mathrm{res}}`$ | 名单、最多八个位置的上限，以及包括控制、DATA、重试、保护间隔和尾部的完整帧预留。 |

评分用距最近一次接受 DATA 的时间代替真实年龄。等待按已发送的 Beacon 计数。
网关在 Beacon 之前预留发射时间，只在 Beacon 按时发出后计入该轮。
[推导与边界](docs/research/SCHEDULER_COMPARISON.md#algorithm)

</details>

<a name="algorithm-2-client-delivery"></a>

### 算法 2（客户端交付）

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="算法 2。验证信标，检查 Grant 与当前请求是否匹配，发送 DATA 并检查反馈。" width="520">

<details>
<summary>算法 2 的符号</summary>

| 符号 | 含义 |
|---|---|
| $`i`$ | 本客户端。 |
| $`\mathit{beacon}`$ | 开启本帧并列出本组客户端的签名报文。 |
| $`D`$、$`\lvert D\rvert`$ | 客户端上最早的待发记录及其字节数。 |
| $`\ell_i`$ | 本帧允许该客户端发送的最大载荷字节数。 |
| $`\mathit{grant}`$ | 签名的发送许可。$`\varnothing`$ 表示没有按时收到有效的 Grant。 |
| $`\mathit{sent}`$ | 至少已开始一次 DATA 发射时为 1，否则为 0。 |
| $`a`$、$`N_{\mathrm{r}}`$ | 从 0 开始的发送次数编号，以及重试轮数 3。 |
| $`\mathcal{A}`$、$`\mathcal{R}`$ | 来自签名位图：DATA 已被接受的客户端，以及可以再次发送的客户端。首次发送时 $`\mathcal{R}`$ 只含本客户端。 |
| $`v`$ | 最近一个位图有效时为 1。没有有效位图时 $`v=0`$，两个集合为空。 |

| 步骤 | 含义 |
|---|---|
| `ReceiveBeacon`、`OldestRecord` | 检查 Beacon 的签名、时序和会话，并读取最早的记录。 |
| `MyTurn` | Beacon 列出本客户端，有待发记录且未处于退避期。 |
| `ReserveAirtime` | 为一次 Request 和 $`N_{\mathrm{r}}+1`$ 次 DATA 发送预留空口时间。 |
| `RequestGrant` | 发送经认证的 Request，只接受按时到达且与之匹配的签名 Grant。 |
| `SendData` | 第 0 次使用本客户端的时隙。后续发送需要签名的重试授权，并重复同样的加密字节。 |
| `ReceiveBitmap` | 检查本轮的签名反馈，返回 $`\mathcal{A}`$、$`\mathcal{R}`$ 和 $`v`$。 |

| 结果 | 含义 |
|---|---|
| `PENDING` | 没有发送 DATA，记录等待之后的轮次。 |
| `NOT_ADMITTED` | 记录大于 $`\ell_i`$。 |
| `ACCEPTED` | 网关已接受该记录，客户端将其从闪存队列中删除。 |
| `MISSING` | 已发送 DATA，但最近的有效位图中没有它。 |
| `UNKNOWN` | 已发送 DATA，但最近的位图未到达或无效。 |

[完整步骤定义](docs/zh-CN/SCHEDULED_LINK.md#algorithm-notation)

</details>

## 工作流程

网关使用单个半双工收发器，最多可登记 128 个客户端。每帧最多有八个位置。[各链路的扩频因子](docs/zh-CN/SCHEDULED_LINK.md#airtime-and-slot-budget)会影响空口时间预算下实际可用的位置数。

客户端仅在获得与当前 Request 匹配的 Grant 后，在准入时隙发出 DATA。累积位图区分应用接收和调度重试。应用接收与持久化是不同的结果。

![网关控制和各客户端 DATA 共用一个射频](docs/research/figures/adaptive-architecture.svg)

## 存储转发（默认开启）

**客户端。** 内部闪存专用分区 `alora_fifo` 最多保存八条待发记录，重启后恢复。
每次先发最旧的记录。客户端收到队首记录的 ACK 后，才发送后面的记录。
载荷上限为 32 B 时，每条记录可用的应用载荷为 26 B。

**网关。** `RecordSink` 在运行时识别重复记录 ID。出厂网关确认诊断元数据已接收。
若要持久保存应用数据并在网关重启后去重，须挂接应用接收器，幂等提交后再确认。每次测量应携带跨重试和传输序号回绕保持稳定的应用标识。[集成](docs/zh-CN/SCHEDULED_LINK.md#integration) · [代理交接](docs/en/OPERATIONS.md#connect-an-application)

用 `status` 查看 `DELIVERY_MODE`。用 `delivery off` 切到传统单样本模式，
用 `delivery on` 启用持久 FIFO 和记录模式。切换时暂停提交新样本，排空待发队列后保存设置并重启。
先让客户端排空，再切换网关。所有板卡必须使用相同模式才能交换数据。排空期间可再次输入当前模式来取消切换。

升级两种角色时使用新构建的分区表，保留原有 NVS 和应用分区偏移，勿擦除整片闪存。
更换凭据或降级前先排空并备份待发记录。
[升级与回退](docs/zh-CN/CONFIGURATION.md#delivery-mode) · [应用集成](docs/zh-CN/SCHEDULED_LINK.md#integration)

## 测试方法

<a name="烧录与配置"></a>

运行 `pio run -e heltec_wifi_lora_32_V3_secure` 编译固件 `0.3.0-alpha.1`。按台架手册配置和验证首对板卡。`probe` 可将测试报告排入队列。核对网关 `APP_PAYLOAD` 和客户端 `result=accepted`。实板时序与覆盖范围仍为 NOT MEASURED。

[台架手册](docs/zh-CN/BENCH_RUNBOOK.md) · [协议](docs/zh-CN/SCHEDULED_LINK.md) · [编译选项](docs/zh-CN/CONFIGURATION.md#build-options) · [区域配置](docs/zh-CN/RF_PROFILES.md) · [状态](docs/en/ASSURANCE.md#status) · [集成](docs/zh-CN/SCHEDULED_LINK.md#integration)

[GPL-3.0-only](LICENSE) · [第三方条款](THIRD_PARTY.md) · [工程契约](AGENTS.md)
