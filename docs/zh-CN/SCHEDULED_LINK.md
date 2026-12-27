# 协议与公式

[配置](CONFIGURATION.md) · [射频配置](RF_PROFILES.md) · [English](../en/SCHEDULED_LINK.md)

空口 v8，调度版本 5，由 v7 改来。半双工网关在一个 LoRa 信道上服务最多 128 个注册客户端。空口表现未测量（NOT MEASURED）。

<a name="wire-format"></a>

## 帧格式

只有两种包。SF9 签名 Beacon 携带时隙表和上一已发帧的 ACK。各表项指定唯一注册位置、SF7 至 SF10 和 1 至 64 B 的载荷上限。队列有记录的客户端在分配的时隙内发一个加密且经认证的 DATA。空队列保持静默。重发需要后续帧的另一个时隙。

<a name="secure-wire-v7"></a>
<a name="secure-wire-v8"></a>

## 安全空口 v8

Beacon 包含网关会话、帧号、周期、时隙表和 ACK。$`n`$ 为当前时隙数，$`m`$ 为 ACK 所覆盖的上一帧时隙数，$`e`$ 为标签回显个数。长度为

```math
B(n,m,e)=115+2n+\lceil m/8\rceil+9e\le237\ \mathrm{B},
\qquad n,m\le32,\quad e\le\min(m,6).
```

上一帧每个时隙占一个 ACK 位。每个回显包含时隙号及 DATA 认证标签前 8 B。`ackBack` 为距上一已发帧的帧号差，范围 1 至 255，0 表示无 ACK 段。客户端先核对上次发送的纪元、会话、帧号、时隙数、时隙、待发记录和启动号，再使用新时隙表。未确认的发送还须匹配标签回显。放不下回显时，客户端保留记录，下次轮询可重发。仅当 DATA 报头字节 27 中经认证的确认位为 0 时，网关才回显。

载荷为 $`L`$ B 的 DATA 全长为 $`49+L`$ B。客户端密封 DATA 时取队首记录，包括收到 Beacon 后才就绪的记录。采样提示从本帧 Beacon 起点按 15 s 网格计，即使网关跳过后续网格点。`1` 表示下一 Beacon 前就绪，`0` 表示未知，`255` 表示很远。参见[启动号与密钥分离](../en/THREAT_MODEL.md#cryptographic-design)。

<a name="airtime-and-slot-budget"></a>
<a name="schedule-timing"></a>

## 空口时间和时隙预算

第一时隙在 Beacon 结束后 340 ms 开始。时隙长度为 $`\tau_i=T_{\mathrm{D}}(s_i,L_i)+140\ \mathrm{ms}`$，其中 $`L_i`$ 取声明的载荷上限。140 ms 包括 60 ms 发射窗口、40 ms CCM、20 ms 接收端交付及 20 ms 调频。即使 DATA 较短或缺席，下一时隙也按预留时长开始。

```math
T_{\mathrm{cal}}(\mathcal{S})=T_{\mathrm{B}}(n,m,e)
+\sum_{i\in\mathcal{S}}\tau_i+1020\ \mathrm{ms}\le T_{\mathrm{f}},
\qquad T_{\mathrm{f}}=15\ \mathrm{s}.
```

1020 ms 包括 Beacon 发射窗口 60 ms、第一时隙前 340 ms、帧尾 400 ms 和准备下一 Beacon 的 220 ms。这些是设计预算。[时序步骤](../en/EXPERIMENT_PROCEDURES.md#p3-check-slot-timing)

<a name="frame-grid"></a>

### 帧网格

网关在 15 s 网格上按限额发 Beacon。推迟的网格点仍增加帧号，但不计已发帧或轮询轮次。只要帧号差在 `ackBack` 范围内，下一个实际发出的 Beacon 就携带 ACK。客户端须收到有效 Beacon 且被分配时隙才可发送。网关重启后，跨度为 1 时至少等 15.160 s 才能发 Beacon。空口时间账本可延长等待。[节拍与限额](RF_PROFILES.md#airtime-accounting)

<a name="frame-capacity"></a>

### 帧容量

**ANALYTICAL。** 使用 [`model_beacon_frame.py`](../../tools/model_beacon_frame.py) 的空口时间函数，代入 340 ms 间隔和 400 ms 帧尾。PHY 为 125 kHz、CR 4/5、8 符号前导、显式报头和 CRC。假设载荷 32 B、$`m=n`$、$`e=0`$，且无空口时间推迟。

| SF | DATA (ms) | 时隙 (ms) | 每帧时隙数 |
|---|---:|---:|---:|
| 7 | 143.616 | 283.616 | 32 |
| 8 | 256.512 | 396.512 | 32 |
| 9 | 472.064 | 612.064 | 21 |
| 10 | 862.208 | 1002.208 | 13 |

SF7 至 SF10 分别分配 11、9、5、3 个时隙时，175 B Beacon 占 902.144 ms，日历占 14.677472 s。128 个客户端均为 SF10、载荷 32 B 时，一轮为 $`W=\lceil128/13\rceil=10`$ 个已发帧。自适应模式的目标上界为 $`2W=20`$ 个已发帧。计算假设容量恒定。回显和准入限额可能降低容量。

<a name="rotating-schedule"></a>

## 调度模式

默认自适应模式（Adaptive Mode）按下列顺序分配：

1. 已等超过 $`W`$ 个已发帧的客户端，等待最久优先。
2. 静默客户端的到期探测。静默至少需要两次未答轮询和两次预期采样。距上次轮询达到静默期的 15% 时探测。
3. 指数为正的客户端，指数高者优先。
4. 其余客户端，等待最久优先。

指数为 $`I_i=\sqrt{\hat\lambda_i}\,q_i\,d_i\,(A_i^2-z_i^2)`$。速率估计 $`\hat\lambda_i`$ 源自记录号。已知提示时 $`q_i`$ 为 0 或 1，否则为 $`1-e^{-\hat\lambda_i(k-p_i)}`$。$`k`$ 为当前帧，$`p_i`$ 为上次轮询，$`d_i`$ 为交付估计，$`A_i`$ 为最近交付样本的年龄，$`z_i`$ 为待发样本的估计年龄。某项放不下就尝试下一项。

轮换模式（Rotation Mode）按注册表顺序分配连续表项，下一已发 Beacon 从下一项开始。两种模式使用同一空口、节拍与 SF 规则。

<a name="adaptation-and-recovery"></a>
<a name="loss-cause-aware-adr"></a>

## SF 与恢复

DATA 从 SF9 开始。网关用 DATA 的 SNR，EWMA 权重为 0.25。SF7 到 SF10 的门限为 −7.5、−10、−12.5、−15 dB。从 SNR 减去限制在 ±8 dB 的偏置。降低 SF 另需 1.5 dB 余量。每次收到应答降低偏置 0.05 dB。每次确认丢包在满帧时加 0.10 dB，有余量时加 0.45 dB。仅在样本已到期、后续应答启动号相同且连续缺失不超过两次时计入。所有优先级大于 0 的客户端均获得时隙时视为有余量。

每连续两次到期未答使下一个时隙升一级 SF，最高 SF10。静默或从未应答的客户端沿用上次 SF，每第三次探测使用 SF10。空时隙本身不能证明丢包。

<a name="integration"></a>
<a name="delivery-semantics"></a>
<a name="separate-application-output"></a>

## 集成

ACK 表示网关接收端接受记录或识别为重复。参见[交付模式](CONFIGURATION.md#delivery-mode)及[应用接口](OPERATIONS.md#connect-an-application)。数据走应用输出，链路事件走诊断串口。

<a name="board-reference"></a>

## 板卡参考

见[安装](BENCH_RUNBOOK.md#before-powering-a-board)和[射频配置](RF_PROFILES.md#profiles)。
