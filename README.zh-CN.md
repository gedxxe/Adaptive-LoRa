# Adaptive-LoRa

*空口时间受限的单射频 LoRa 中基于轮询结果的自适应 TDMA 分组选择*

[English](README.md)

如果只用一部半双工 LoRa 射频芯片组成低成本网关，无需多通道集中器，能否完成工业能耗监测？这个问题促使我们研究空口时间受限时，网关该把哪些客户端安排在同一帧。设计借鉴了 Kadota 等人面向信息年龄的 Max-Weight 调度、Kadota 和 Modiano 对随机更新到达的研究，以及 LoRaHART 对 LoRa 硬件约束的处理。该方法根据先前轮询的 Request 和 DATA 结果，在帧时长和网关空口时间预算内选择下一组客户端。调度算法可以在论文中成立，同时留下一个实际问题。我们希望在运行中的工厂回答它。当报文丢失、设备重启时，一台低成本网关能否及时收到最弱链路上的仪表读数？[Max-Weight 调度](https://doi.org/10.1109/TNET.2018.2873606) · [随机更新到达](https://doi.org/10.1109/TMC.2019.2959774) · [LoRaHART](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)

ROTATION 是默认的循环基线。FRESHNESS 是 `heltec_freshness` 预设中的实验调度策略。下文证据来自模型和主机测试，工业现场验证仍待完成。[构建选项](docs/zh-CN/BUILD_OPTIONS.md)

在[网关重启的 32 个客户端仿真中](docs/research/DUTY_LIMITED_MODE.md#iteration-076-population-and-restart-validation)，FRESHNESS 降低了平均信息年龄。各次仿真中最长交付间隔的平均值从 31,006 秒增至 32,294 秒。

**首对台架板卡** · 在 PIOArduino 中为两块板选择 `heltec_wifi_lora_32_V3_secure`。默认镜像使用空口 v7 和调度版本 4。[首次构建检查](docs/zh-CN/BENCH_RUNBOOK.md#flash-the-firmware)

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

算法 1 定义 `heltec_freshness` 的 FRESHNESS 分组选择。网关在 Beacon 之前另行预留发射时间，只在 Beacon 按时完成后计入该轮。[LaTeX 源文件](docs/research/figures/adaptive-algorithm.tex)

<a name="algorithm-1-gateway-scheduling"></a>

### 算法 1（网关调度）

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="算法 1。估计轮询结果，对客户端排序，选择符合帧预算的 FRESHNESS 分组。" width="520">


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

评分以距最近一次接受 DATA 的时间作为代理。轮次数上界适用于同一会话的
Beacon 机会。交付时限还取决于发射预算和链路。[估计公式与边界](docs/research/FRESHNESS_SCHEDULING.md#algorithm) ·
[轮换与新鲜度规则对比](docs/research/SCHEDULER_COMPARISON.md)

</details>

<a name="algorithm-2-client-delivery"></a>

### 算法 2（客户端交付）

<details>
<summary>协议伪代码</summary>

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="算法 2。验证信标，检查 Grant 与当前请求是否匹配，发送 DATA 并检查反馈。" width="520">

[步骤与名称](docs/zh-CN/SCHEDULED_LINK.md#algorithm-notation)

</details>

## 工作流程

网关使用单个半双工收发器，最多可登记 128 个客户端。每帧最多有八个位置。[各链路的扩频因子](docs/research/EXPERIMENT_RESULTS.md)会影响空口时间预算下实际可用的位置数。

客户端仅在获得与当前 Request 匹配的 Grant 后，在准入时隙发出 DATA。累积位图区分应用接收和调度重试。应用接收与持久化是不同的结果。

![网关控制和各客户端 DATA 共用一个射频](docs/research/figures/adaptive-architecture.svg)

![网关每帧选择一个符合空口预算的分组](docs/research/figures/rotation.svg)

## 存储转发（默认开启）

**客户端。** 内部闪存专用分区 `alora_fifo` 最多保存八条待发记录，重启后恢复。
每次先发最旧的记录。客户端收到队首记录的 ACK 后，才发送后面的记录。
载荷上限为 32 B 时，每条记录可用的应用载荷为 26 B。

**网关。** `RecordSink` 在运行时识别重复记录 ID。出厂网关确认诊断元数据已接收。
若要持久保存应用数据并在网关重启后去重，须挂接应用接收器，幂等提交后再确认。每次测量应携带跨重试和传输序号回绕保持稳定的应用标识。[集成](docs/zh-CN/SCHEDULED_LINK.md#integration) · [代理交接](docs/agents/INTEGRATION_PROMPT.md)

用 `status` 查看 `DELIVERY_MODE`。用 `delivery off` 切到传统单样本模式，
用 `delivery on` 启用持久 FIFO 和记录模式。切换时暂停提交新样本，排空待发队列后保存设置并重启。
先让客户端排空，再切换网关。所有板卡必须使用相同模式才能交换数据。排空期间可再次输入当前模式来取消切换。

升级两种角色时使用新构建的分区表，保留原有 NVS 和应用分区偏移，勿擦除整片闪存。
更换凭据或降级前先排空并备份待发记录。
[升级与回退](docs/zh-CN/CONFIGURATION.md#delivery-mode) · [应用集成](docs/zh-CN/SCHEDULED_LINK.md#integration)

## 测试方法

<a name="烧录与配置"></a>

运行 `pio run -e heltec_wifi_lora_32_V3_secure` 编译固件 `0.3.0-alpha.1`。按台架手册配置和验证首对板卡。`probe` 可将测试报告排入队列。核对网关 `APP_PAYLOAD` 和客户端 `result=accepted`。实板时序与覆盖范围仍为 NOT MEASURED。

[台架手册](docs/zh-CN/BENCH_RUNBOOK.md) · [协议](docs/zh-CN/SCHEDULED_LINK.md) · [编译选项](docs/zh-CN/BUILD_OPTIONS.md) · [区域配置](docs/zh-CN/RF_PROFILES.md) · [结果](docs/zh-CN/PROGRESS.md) · [集成](docs/zh-CN/SCHEDULED_LINK.md#integration)

[GPL-3.0-only](LICENSE) · [第三方条款](THIRD_PARTY.md) · [工程契约](AGENTS.md)
