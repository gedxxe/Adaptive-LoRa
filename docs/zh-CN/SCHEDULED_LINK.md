# 协议与公式

[配置](CONFIGURATION.md) · [射频配置](RF_PROFILES.md) · [威胁模型（英文）](../en/THREAT_MODEL.md) · [English](../en/SCHEDULED_LINK.md)

空口 v9，调度版本 6，由 v8 改来。半双工网关在一个 LoRa 信道上服务最多 128 个登记客户端。空口表现未测量（NOT MEASURED）。

<a name="wire-format"></a>

## 空口格式

时间分为 7.5 s 的帧。*跨度*（span）是从一个 Beacon 到下一个 Beacon 的 2 至 16 帧。只有两种包：

- SF9 签名 **Beacon** 开始一个跨度。时隙表在跨度的各帧中最多分配 64 个时隙，每项给出登记位置和 SF7 至 SF10。它还确认上一跨度的 DATA。
- 客户端在表中自己的时隙内发送加密且经认证的 **DATA**。每帧末尾的空闲时间划分为 SF9 的*开放时隙*，不属于任何客户端。有记录、但在跨度剩余部分没有时隙的客户端可以使用。

空队列保持静默。

<a name="secure-wire-v7"></a>
<a name="secure-wire-v9"></a>

## 安全空口 v9

$`F`$ 帧中有 $`n`$ 个时隙，被确认的跨度有 $`m`$ 个表内时隙和 $`o`$ 次开放接收，另有 $`e`$ 个标签回显时，Beacon 长度为

```math
B=108+\left\lceil\frac{40+F+10n+m+8o+16\,[o>0]}{8}\right\rceil+9e\le237\ \mathrm{B},
\qquad n,m\le64,\quad o\le31,\quad e\le6 .
```

`ackBack` 为距被确认跨度的 Beacon 的帧数，范围 2 至 255，0 表示不确认。客户端记录自最近收到的 Beacon 以来的每次发送，包括帧、时隙、记录和标签。收到下一个 Beacon 时，把这份清单与表内时隙的位和开放接收的帧逐一核对，然后清空。启动号未确认时，还须匹配标签回显，即 DATA 标签的前 8 B。仅当 DATA 中的确认位为 0 时，网关才回显。每个 Beacon 最多携带六个回显，等待最久优先。只要有客户端等待时隙超过 16 个 Beacon，最多携带一个。

载荷为 $`L`$ B 的 DATA 全长为 $`49+L`$ B。客户端在密封 DATA 时才取记录，因此收到 Beacon 后才就绪的记录也能发出。先发最新的记录，然后发尚未在途的最旧记录。采样提示从本 DATA 所在帧的起点按 7.5 s 的帧计。`1` 表示下一帧前就绪，`0` 表示未知，`255` 表示至少 255 帧。报头中的第二个标志位表示还有更旧的记录在等待。参见[启动号与密钥分离](../en/THREAT_MODEL.md#cryptographic-design)。

<a name="packet-layout"></a>

### 报文布局

多字节数值均为小端。每个报文以 28 B 报头开始。

| 偏移 | 长度 | 报头字段 | Beacon | DATA |
|---:|---:|---|---|---|
| 0 | 2 | 魔数 `0x4D4C` | | |
| 2 | 1 | 空口版本 | 9 | 9 |
| 3 | 1 | 报文类型 | Beacon | DATA |
| 4 | 1 | 保留，0 | | |
| 5 | 1 | 报头长度，28 | | |
| 6 | 2 | 网络 ID | | |
| 8 | 2 | 源 ID | 网关 | 客户端 |
| 10 | 2 | 目的 ID | 组 | 网关 |
| 12 | 4 | 网关会话 | | |
| 16 | 4 | 帧号，从 1 开始 | 跨度的第一帧 | 发送该 DATA 的帧 |
| 20 | 1 | 时隙 | 0 | 0 至 63：表内序号。128 至 157：开放时隙。158、159：预留开放时隙 |
| 21 | 1 | SF | 0 | 该 DATA 的 SF |
| 22 | 2 | 保留，0 | | |
| 24 | 2 | 调度版本，6 | | |
| 26 | 1 | 长度 | 正文，B | 载荷，B |
| 27 | 1 | 标志 | 0 | 位 0：启动已确认。位 1：还有更旧的记录 |

Beacon 正文是一个位串，高位在前，用零补齐到整字节，回显紧随其后。

| 位数 | 字段 |
|---:|---|
| 7 | 表内时隙数 $`n`$，0 至 64 |
| 4 | 跨度帧数 $`F-1`$ |
| 6 | 每个时隙的载荷上限 − 1，单位 B |
| 8 | `ackBack` |
| 7 | 被确认跨度的表内时隙数 $`m`$ |
| 5 | 确认的开放接收数 $`o`$ |
| 3 | 回显数 $`e`$ |
| $`9n`$ | 每个时隙的登记位置（7）和 SF − 7（2），按帧顺序 |
| $`n+F`$ | 每帧的每个时隙一个 1，帧末一个 0 |
| $`m`$ | 每个表内时隙一个确认位 |
| $`7o`$ | 每个被确认的开放 DATA 的登记位置，按接收顺序 |
| $`o+16`$，$`o=0`$ 时没有 | 被确认跨度每帧的每次接收一个 1，帧末一个 0 |
| $`72e`$ | 每个回显的序号（1 B：表内时隙，或 64 + 开放接收的编号）和 DATA 标签的前 8 B |

补齐位不为零、同一客户端在一帧中出现两次、一帧超过 32 个时隙或一帧放不进 7.5 s 时，接收方拒绝该 Beacon。正文之后是 16 B 纪元和 64 B 签名。DATA 报头之后是启动号（4 B）、声明的采样时间（1 B）、加密载荷和 16 B 标签。
[源代码](../../src/common/protocol/beacon_frame.h)

<a name="airtime-and-slot-budget"></a>

## 空口时间和时隙预算

$`L`$ 为送入 LoRa 调制解调器的字节数，$`s`$ 为扩频因子，$`B_{\mathrm{w}}`$ 为以 Hz 表示的带宽。
公式中的常数适用于 SF7 至 SF12（SX1261/2 数据手册第 6.1.4 节）。
[Semtech LoRa 计算器](https://www.semtech.com/design-support/lora-calculator)

```math
\begin{aligned}
T_{\mathrm{sym}}(s)&=\frac{2^{s}}{B_{\mathrm{w}}},\\
n_{\mathrm{code}}(L,s)
  &=\max\!\left(0,\left\lceil
     \frac{8L-4s+28+16\,u_{\mathrm{CRC}}-20\,u_{\mathrm{IH}}}
          {4\,(s-2\,u_{\mathrm{DE}})}
     \right\rceil\right),\\
T_{\mathrm{air}}(L,s)
  &=\bigl(n_{\mathrm{pre}}+n_{\mathrm{sync}}+n_0+c\,n_{\mathrm{code}}(L,s)\bigr)\,T_{\mathrm{sym}}(s).
\end{aligned}
```

| 符号 | 含义 | 取值 |
|---|---|---|
| $`u_{\mathrm{CRC}}`$、$`u_{\mathrm{IH}}`$、$`u_{\mathrm{DE}}`$ | 标志位，取 0 或 1：PHY CRC、隐式报头、低速率优化 | SF7 至 SF10 时为 1、0、0 |
| $`n_{\mathrm{pre}}`$、$`n_{\mathrm{sync}}`$、$`n_0`$ | 前导符号、固定同步符号、首批载荷符号 | 8、4.25、8 |
| $`c`$ | 每编码组符号数 | CR 4/5 时为 5 |
| $`B_{\mathrm{w}}`$ | 带宽 | 125 kHz |
| $`T_{\mathrm{B}}`$ | Beacon 的空口时间，$`T_{\mathrm{air}}(B,9)`$ | 一个时隙时 0.636 秒，237 B 时 1.168 秒 |
| $`T_{\mathrm{D}}(s,L)`$ | 载荷为 $`L`$ 字节的 DATA 的空口时间，$`T_{\mathrm{air}}(49+L,s)`$ | 32 B 时 0.144 至 0.862 秒 |

固件不使用 SF11 和 SF12。[空口时间引擎](RF_PROFILES.md#airtime-engine)

<a name="schedule-timing"></a>

### 日历时序

<img src="../research/figures/airtime.svg" alt="SF7 至 SF10 下空口时间与报文长度的关系" width="60%">

跨度的第一个时隙在 Beacon 结束后 340 ms 开始，后续各帧的第一个时隙在帧起点后 340 ms 开始。时隙长度为 $`\tau_i=T_{\mathrm{D}}(s_i,L)+188\ \mathrm{ms}`$，其中 $`L`$ 取公布的载荷上限。188 ms 包括 60 ms 发射窗口、40 ms CCM、20 ms 接收端交付、20 ms SF 切换和 48 ms 时钟余量：客户端可能以 240 s 前的 Beacon 计时，两个方向各按 100 ppm 计。即使 DATA 较短或缺席，下一时隙也按预留时长开始。

```math
T_{\mathrm{B}}\,[f=0]+\sum_{i\in\mathcal{S}_f}\tau_i+2\tau_{\mathrm{R}}+1020\ \mathrm{ms}\le T_{\mathrm{f}},
\qquad T_{\mathrm{f}}=7.5\ \mathrm{s}.
```

1020 ms 包括 Beacon 发射窗口 60 ms、第一时隙前 340 ms、帧尾 400 ms 和准备下一 Beacon 的 220 ms。$`\tau_{\mathrm{R}}`$ 为一个预留开放时隙的长度。这些是设计预算。[时序步骤](../en/EXPERIMENT_PROCEDURES.md#p3-check-slot-timing)

<a name="open-slots"></a>

### 开放时隙

从表内部分结束到帧尾之间，按 SF9 放入尽可能多的开放时隙，最多 32 个，向末尾对齐。每帧最后两个为*预留*时隙：时隙表从不占用，且各比其他开放时隙长 120 ms。没有收到当前 Beacon 的客户端不知道时隙表，只能使用这两个，在再次收到 Beacon 之前只用一次，距上一个 Beacon 不超过 240 s，且上一跨度不是 2 帧。

知道下次采样时间的客户端每个 Beacon 用一个开放时隙，其他客户端每帧用一个。连续 $`j`$ 次未获确认后，新记录先等待随机帧数，小于 $`2^{\min(j,3)}`$。时隙随机选取。两个客户端落入同一时隙时均丢失。

<a name="frame-grid"></a>

### 帧网格

网关在 7.5 s 网格上发 Beacon，从不早于上一跨度结束。限额很严时，跨度之后可有停顿，期间没有任何时隙。帧号计入所有网格点。网关重启后，须等待满长 Beacon 在限额下所需的最长跨度，且至少 15.160 s，因为旧时隙表可能仍在使用。[节拍与限额](RF_PROFILES.md#airtime-accounting)

<a name="frame-capacity"></a>

### 帧容量

**ANALYTICAL。** 由 [`model_span_frame.py`](../../tools/model_span_frame.py) 计算。PHY 为 125 kHz、CR 4/5、8 符号前导、显式报头和 CRC。载荷 32 B，第一帧含 237 B 的 Beacon，每帧含两个预留时隙。

| SF | DATA (ms) | 时隙 (ms) | 第一帧的表内时隙 | 后续每帧 |
|---|---:|---:|---:|---:|
| 7 | 143.616 | 331.616 | 11 | 14 |
| 8 | 256.512 | 444.512 | 8 | 11 |
| 9 | 472.064 | 660.064 | 5 | 7 |
| 10 | 862.208 | 1050.208 | 3 | 4 |

限额 1 % 时，含 64 个时隙的 Beacon 每 112.5 s 可发一次。自适应模式中，128 个客户端的每一个在 1 % 时于 19 个已发 Beacon 内、无限额时于 35 个内获得时隙。发射时间限制会拉长两个 Beacon 之间的时间，但不增加其个数。[证明（英文）](../research/README.md#bound-on-the-wait)

<a name="slot-selection"></a>

## 调度模式

默认为自适应模式（Adaptive Mode）。每次发 Beacon 前，网关依次尝试 2、3 直至 16 帧的跨度，计算发射时间限额能负担的最大时隙表并安排时隙。取第一个使所有已知样本都有时隙的跨度，若没有，则取每帧时隙最多的跨度。顺序为：

1. 等待超过 16 个 Beacon 的客户端，等待最久优先，可用跨度内所有帧。
2. 逐帧：沉默客户端的到期探测，然后是所声明样本在该帧之前就绪的客户端，按指数排序。沉默至少需要两次未答轮询和两次预期采样。距上次轮询达到沉默期的 15% 时探测。
3. 没有声明样本的客户端，按指数排序，各一次。
4. 还有更旧记录的客户端，依次轮流。
5. 尚未到探测时间的沉默客户端，网关最久未轮询者优先。

第 3 至 5 组取第一个放得下的帧。放不下的客户端被跳过，其自身发射时间限额不允许该时隙时也一样。

指数为 $`I_i=\sqrt{\hat\lambda_i}\,q_i\,d_i\,(A_i^2-z_i^2)`$。速率估计 $`\hat\lambda_i`$ 是相邻两条已接收记录之间每帧新增记录号的滑动平均。积压排空后，或采样时刻随机时，它可能远高于实际上报速率，之后的记录会使其回落。已知提示时 $`q_i`$ 为 0 或 1，否则为 $`1-e^{-\hat\lambda_i(k-p_i)}`$。$`k`$ 为当前帧，$`p_i`$ 为上次轮询，$`d_i`$ 为交付估计，$`A_i`$ 为网关收到最近一条已接收样本以来经过的帧数，$`z_i`$ 为待发样本的估计年龄。客户端的周期由两次声明的间隔和其间的记录数得出。

轮换模式（Rotation Mode）按登记表顺序分配连续表项，下一已发 Beacon 从下一项开始，跨度为满长 Beacon 在限额下所需的长度。两种模式使用同一空口、开放时隙与 SF 规则。

<a name="adaptation-and-recovery"></a>
<a name="sf-rule"></a>

## SF 与恢复

DATA 从 SF9 开始。网关用 DATA 的 SNR，EWMA 权重为 0.25。SF7 到 SF10 的门限为 −7.5、−10、−12.5、−15 dB。从 SNR 减去限制在 −1 至 +8 dB 的偏置。降低 SF 另需 1.5 dB 余量。每次收到应答，偏置减 0.05 dB。符合条件的未应答轮询在满跨度时加 0.10 dB，有余量时加 0.45 dB。仅在样本已到期且下一个 DATA 的启动号相同时计入。连续未应答超过两次时，按两次计。客户端错过 Beacon 也可能造成未应答。所有已知样本和所有没有已知样本的客户端均获得时隙，或跨度长于两帧时，视为有余量。在长跨度中，丢失的 DATA 要等到下一个 Beacon，其代价高于下一级 SF 的空口时间。为更旧记录分配的空时隙和开放时隙不计入。

每连续两次到期未答使下一个时隙升一级 SF，最高 SF10。沉默或从未应答的客户端沿用上次 SF，每第三次探测使用 SF10。通过认证的 DATA 计作应答，即使应用拒收记录。拒收时 ACK 位保持为 0，且已确认的客户端在下一帧即视为样本到期，时隙随下一个 Beacon 分配。未确认的客户端每次未收到 ACK 后等待更久，最长 16 帧，表内时隙和开放时隙分别计算，因此网关在拒收后按学习到的上报率而不是到期时间处理。

<a name="integration"></a>

## 集成

在受支持的 Heltec 板卡上运行 `Esp32Firmware`，在同一任务中调用其 `setup()` 和 `loop()`。
固定提交版本、编译选项、依赖版本和分区表。其他板卡需要自己的射频和闪存验证。
[ESP32 适配器](../../src/app/esp32_firmware.h) · [编译选项](CONFIGURATION.md#build-options)

1. 将客户端负载类型配置为 `application`，所有板卡使用相同的网络设置。记录头占用载荷上限中的 6 B，
   因此 32 B 上限为应用留出 26 B。默认启用记录交付。网关接收两种交付模式的客户端。
   [配置](CONFIGURATION.md#delivery-mode)
2. 定义带版本的二进制载荷，明确字节序、单位、采样时间和稳定的测量标识。在固件循环中用
   `Esp32Firmware::submitPayload` 提交。采样任务通过自己的同步缓冲区把字节交给该循环。
   客户端队列保存八条记录，每个时隙发送一条，最新的优先。用 `Esp32Firmware::setNextSampleAt` 告知下一个样本的时间，
   以板卡时钟的微秒计。0 表示未知。
   [载荷接口](../../src/app/payload_port.h)
3. 在网关调用 `setup()` 之前挂接 `RecordSink`。没有挂接时，网关在记录的元数据行写入串口日志后即确认该记录，
   测量值不保存。字节只在回调期间有效，应复制后使用。
4. 先按[接入应用](OPERATIONS.md#connect-an-application)中的各种情况在主机上测试接收端。
   板卡上的回调和闪存耗时未实测（NOT MEASURED）。[待做的台架工作（英文）](../agents/STATE.md)

| 提交结果 | 含义与处理 |
|---|---|
| `QUEUED` | 字节已复制。记录交付时闪存提交已确认。 |
| `BUSY` | 端口被占用、当前不能安全写闪存，或正在切换模式。保留样本并重试。 |
| `QUEUE_FULL` | 保留新样本或执行丢弃策略。FIFO 保留旧记录。 |
| `STORE_FAILED` | 报告存储故障。用同一测量标识处理不确定的提交。 |
| `TOO_LARGE`、`INVALID_BYTES` | 修正长度或缓冲区。空样本会被拒绝。 |
| `INACTIVE` | 检查角色、配置和待重启状态。FIFO 有效时，射频停用期间仍可提交。 |

只有 `QUEUED` 占用记录序号，因此同一样本可以反复重试。网关从这些序号学习上报速率。
放弃被拒绝的样本时，对该样本调用一次 `Esp32Firmware::skipSample`，序号留出一个空位。内置的周期采样器对每个被拒绝的样本都会调用它。
一段空位最多增长到 32,000 个序号，仍在 FIFO 中的序号不会再次使用。

`payloadResult()` 返回最近一次链路结果，不是某条提交记录的回执。

<a name="delivery-semantics"></a>

### 交付语义

网关统计四个阶段：收到报文（`rx_packets`）、验证报文（`authenticated`）、应用接收（`app_accepted`）
和持久保存（`app_persisted`）。

| 接收端结果 | ACK 位 | 含义 |
|---|---|---|
| `REFUSED` | 否 | 应用没有接收记录。该记录在以后的时隙中再次到来。 |
| `ACCEPTED` | 是 | 应用已接收记录。网关复位仍可能使其丢失。 |
| `PERSISTED` | 是 | 记录已持久保存。 |
| `DUPLICATE` | 是 | 此前已接收同一记录。若应用上一次拒收了该记录，网关此时把它计为已接收并已保存。 |

布尔型 `Receiver` 把 `true` 映射为 `ACCEPTED`，把 `false` 映射为 `REFUSED`。空口 v9 不向客户端说明记录是否持久保存。
需要这一含义的应用只在提交完成后返回 `PERSISTED`。
若提交对回调来说太慢：

1. 把记录复制到有界缓冲区，返回 `REFUSED`。
2. 在回调之外连同测量标识一起提交。
3. 同一测量标识再次到来时，仅在其提交已确认时返回 `DUPLICATE`，否则返回 `REFUSED`。

两种交付模式下，链路都会在之后的时隙中再次发送该记录，客户端应用无须重新提交。
只在 RAM 中的记录不要返回 `ACCEPTED`：重复过滤器随后会确认每次重复，而网关复位会丢失该记录。
回调在 DATA 时隙内运行，`worst_sink_us` 报告其最长耗时。

同一帧内，应用最多看到一次同一已认证的 DATA。从密封 DATA 到得知其结果，载荷不能改变（ERR-109）。
单样本交付时，链路在之后的时隙中重复发送该样本，直到获得 ACK。`MISSING` 和 `UNKNOWN` 不是最终结果：样本仍在等待，新样本得到 `BUSY`。
之后再提交的副本是一条新记录，会交付两次。客户端复位会丢失该样本；超出公布上限的样本以 `NOT_ADMITTED` 丢弃。记录交付时，FIFO 在复位后也会重复发送该记录。链路不提供客户端之间的顺序。

<a name="bounded-queue-and-duplicate-filter"></a>

### 有界队列与重复过滤

| [`PayloadQueue`](../../src/app/payload_queue.h) 策略 | 用途 | 队列满时 |
|---|---|---|
| `LATEST_VALUE` | 只需要最新值 | 新值替换等待中的值；链路中的值在其 DATA 密封之前也被替换（`superseded`） |
| `ORDERED` | 按顺序发送样本 | `REJECT_NEW` 返回 `QUEUE_FULL`；`DROP_OLDEST` 删除尚未在途的最旧样本，全部在途时删除最旧的样本（`evicted`） |
| `STORE_AND_FORWARD` | 样本须在客户端复位后保留 | 返回 `QUEUE_FULL`，全部记录保留在 `RecordStore` 中 |

默认固件在 `alora_fifo` 分区上运行 `STORE_AND_FORWARD`，容量八条，没有尝试次数上限。
因公布的上限较小而未被接纳的记录继续保留。样本以 `delivered`、`superseded`、`evicted`、`expired` 或
`not_admitted` 之一离开队列。`ORDERED` 和 `LATEST_VALUE` 需要 1–32 的尝试次数上限。

`RecordStore` 必须原子提交、保持记录顺序，并在调用失败后保持不变。一次 `update` 调用可删除任意一组记录并追加一条，
因此一个 Beacon 确认的全部记录在一次写入中离开闪存，位于仍在等待的较旧记录之后的也一样。下一条提交的记录可在同一次写入中占用其位置。
删除失败时每个帧周期重试一次。删除前断电可能使同一标识的记录重复（ERR-147）。
已存记录多于配置容量，或两条记录标识相同时，队列保持停用，存储内容不变，
因此应检查 `begin()` 的返回值。缩减容量之前，先恢复原容量并发送全部记录。
存储调用在固件循环中运行，必须在有界时间内返回。

自定义队列要求应用自行构建不含内置交付存储的 `FirmwareRuntime`，并在 `setup()` 之前调用 `attachQueue`。
`Esp32Firmware` 总是包含该存储，启用记录交付时，在其中挂接自定义队列会以 `delivery_queue_conflict` 停止启动。
队列缺少记录头时，以 `record_queue_required` 停止启动。

记录头由每次客户端启动时选定的 32 位流 ID 和 16 位序号组成，序号每 65,536 条记录回绕一次。
记录头位于加密载荷内。网关的 `RecordSink` 去掉记录头，把每条新记录提交一次，对重复记录返回 `DUPLICATE`。
过滤器在 RAM 中为每个客户端保留两个流，每个流 64 个序号。客户端可能先交付较新的记录。序号跳跃 64 个或更多后（例如长时间中断后），另一个窗口跟踪最新记录之后到达的较旧记录。较旧的记录从不移动主窗口。
序号为 16 位，因此跳跃超过其范围一半时会被视为更旧的记录。网关复位后，只有应用能识别重复记录。
应以网络、客户端 ID 和测量标识为键。

<a name="separate-application-output"></a>

### 独立的应用输出

`ApplicationRecordOutput` 是 `RecordSink` 的参考接收端，默认固件不使用。它通过应用的入队回调，
为每条记录写一行 ASCII 文本：

```text
ALORA1,client_id,stream_id,sequence,gateway_boot,client_boot,body_length,body_hex<LF>
```

数字为无符号十进制。`body_length` 为 0–58 字节，每字节两位小写十六进制。回调复制整行并返回 true，
或返回 false 且不接收任何内容。输出随后返回 `ACCEPTED` 或 `REFUSED`。网关复位可能在主机读取之前丢失已接收的行。
该数据流不要与诊断控制台共用。若 CSV 标识必须唯一，应在第 65,537 条记录之前启用新的流 ID。
[采集应用记录](OPERATIONS.md#collect-application-records)

<a name="board-reference"></a>

## 板卡参考

Heltec V3.4 使用 ESP32-S3、SX1262 和接在 UART0 上的 CP2102。电气参考为 V3.2 原理图。

| 功能 | GPIO |
|---|---|
| SX1262 NSS、SCK、MOSI、MISO、复位、BUSY、DIO1 | 8、9、10、11、12、13、14 |
| 显示屏 SDA、SCL、复位、Vext（低电平有效） | 17、18、21、36 |

DIO2 控制射频开关，DIO3 为 1.8 V TCXO 供电。PA 过流限制为 140 mA。板卡配置允许 902–928 MHz 和 −9 至 22 dBm。
[板卡配置](../../include/board_profile.h) ·
[Heltec 原理图](https://s.heltec.cn/download/WiFi_LoRa_32_V3/WiFi_LoRa_32_V3.2_Schematic_Diagram.pdf)
