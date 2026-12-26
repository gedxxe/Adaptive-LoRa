# 协议与公式

[首页](../../README.zh-CN.md) · [配置](CONFIGURATION.md) · [区域射频配置](RF_PROFILES.md) · [烧录与现场测试](BENCH_RUNBOOK.md) · [研究报告（英文）](../research/README.md) · [English](../en/SCHEDULED_LINK.md)

本页定义空口 v7 与调度修订版 4，这是固件唯一的空口配置。数值取自源码，或由下列公式计算。
射频时序和通信距离均未实测（NOT MEASURED）。

<a name="wire-format"></a>

## 帧格式

![单射频上的控制帧、DATA 与重传顺序](../research/figures/adaptive-frame.svg)

一帧为 15 秒的 TDMA 帧，包含一个 Beacon、名单中每个位置的一个 Request 时隙、一个 Grant、
每个获授权客户端的一个首传 DATA 时隙，以及四个 ACK 位图和其间的三轮重传。这是预留的最大内容：没有有效 Request 时，网关只发送 Beacon；只有 DATA 缺失时才使用重传时隙。
每个报文由最多 96 B 的内层帧和[安全字段](#secure-wire-v7)组成。所有整数字段为小端序。

| 偏移 | 长度 | 帧头字段 |
|---:|---:|---|
| 0 | 2 | 魔数 `0x4D4C` |
| 2 | 1 | 空口版本，7 |
| 3 | 1 | 报文类型 |
| 4 | 1 | 保留，0 |
| 5 | 1 | 帧头长度，28 |
| 6 | 2 | 网络 ID |
| 8 | 2 | 源 ID |
| 10 | 2 | 目的 ID：网关控制帧为 `0xFFFF`，Request 和 DATA 为网关 ID |
| 12 | 4 | 发送方 boot ID：网关为会话号，客户端为随机非零值 |
| 16 | 4 | 帧号 |
| 20 | 2 | 序号：Beacon 和 Grant 为 0，Request 和 DATA 为帧号的低 16 位，位图为轮次 0–3 |
| 22 | 2 | 交付模式：记录交付为 `0x0100`，单样本交付为 0 |
| 24 | 2 | 调度版本，4 |
| 26 | 1 | 报文体长度，不含安全字段 |
| 27 | 1 | 保留，0 |

| 帧 | 类型 | 发送方 | 28 B 帧头之后的报文体 |
|---|---:|---|---|
| Beacon | `0x10` | 网关 | 周期 µs（u32）、名单数量（u8），每个客户端的节点 ID（u16）和字节上限（u8）。字节上限的第 7 位表示该位置以 SF10 发送 Request。 |
| Request | `0x13` | 客户端 | 网关 boot ID（u32）、请求字节数（u8）、本会话上次获 ACK 的帧号（u32，无则为零） |
| Grant | `0x14` | 网关 | 数量（u8），每个位置的授权字节数（u8）、客户端 boot ID（u32）和 DATA SF（u8）。空位置的长度为 `0xFF`，boot ID 和 SF 为 0。 |
| DATA | `0x11` | 客户端 | 网关 boot ID（u32），随后是授权的应用字节 |
| ACK 位图 | `0x12` | 网关 | 数量、接收掩码和重传掩码（各 u8），随后每个位置一个客户端 boot ID（u32），未接收 DATA 时为零 |

编解码器拒收长度、版本、网络、目的地址、保留字节或报文体有误的帧，以及源 ID 不在 1–65534 内的帧。
链路随后检查发送方是否为网关或名单中的客户端，并检查会话、帧号、
Grant 和接收窗口。[编解码器](../../src/common/protocol/multiclient_protocol.cpp)

<a name="secure-wire-v7"></a>

## 安全空口 v7

| 报文 | 空口字节数 | 保护方式 |
|---|---:|---|
| Beacon | $`113+3\,\lvert\mathcal{S}_k\rvert`$ | 128 位随机会话标识、P-256 签名 |
| Request | 69 | 128 位客户端挑战值、截断为 128 位的 HMAC-SHA-256 |
| Grant | $`93+18\,\lvert\mathcal{S}_k\rvert`$ | 每个位置包含挑战值的前 96 位、P-256 签名 |
| DATA | $`48+\ell_i`$ | AES-128-CCM，128 位标签 |
| ACK 位图 | $`95+4\,\lvert\mathcal{S}_k\rvert`$ | P-256 签名 |

$`\lvert\mathcal{S}_k\rvert`$ 为名单数量，$`\ell_i`$ 为应用字节数。最大的报文是八个位置的
Grant，237 B。网关会话是网关的一次启动，或 32 位帧号的一轮计数。每个会话使用新的标识。

**密钥。** 运营方配置 128 位凭据代次、网关签名密钥及其公钥，以及每个客户端的 128 位密钥。
固件从不生成或修复这些凭据。持有某个客户端密钥者可以用该客户端的 ID 提交记录，
但不能签署网关控制帧，也不能冒充其他客户端。

**网关控制帧。** 签名覆盖凭据代次、会话标识和签名之前的全部报文字节。
签名采用基于 SHA-256 的确定性 ECDSA（RFC 6979）。

**Request。** HKDF-SHA-256 以凭据代次为盐，从客户端密钥派生 MAC 密钥。
MAC 覆盖会话标识、内层帧和新的随机挑战值。

**DATA。** HKDF-SHA-256 以凭据代次、会话标识和挑战值为盐，用另一个标签从客户端密钥派生 DATA 密钥。
28 B 帧头为附加认证数据。13 字节 nonce 由帧头第 12–23 字节（boot ID、帧号、序号、交付模式）
和字节 7 组成。重传复用缓存的密文和标签。随机源正常时，每个新 Request 都有新的挑战值，
因此也有新的 DATA 密钥。
[CCM](https://csrc.nist.gov/pubs/sp/800/38/c/upd1/final) · [HKDF](https://datatracker.ietf.org/doc/html/rfc5869)

**会话确认。** 未知会话的 Beacon 通过验签后，客户端得到暂定时隙表。只有及时收到的 Grant 重复了其最新挑战值的
96 位，并与帧号、boot ID 和请求长度一致时，客户端才确认该会话。在此之前客户端不发送 DATA，并保留前一会话的状态。

**重放。** 网关在首个 Beacon 之前保存递增的会话号。客户端拒收低于其已确认最高值的会话，并把该下限写入闪存。
写入失败时下限只保留在 RAM 中，客户端报告 `floor_write_failed`（ADR-071）。在同一会话内，
Beacon 必须落在[帧网格](#frame-grid)上。当前会话失去信号后，不低于下限的其他会话的录制 Beacon 仍可能引发 Request。
对未确认会话的 Request 按 1 至 16 个周期退避（ERR-105）。

**随机源。** 射频启动前，CTR-DRBG 由 ESP32-S3 熵源播种。种子中某字节连续重复九次，
或某个值占一半以上时，射频保持关闭（ADR-073）。

**限制。** 凭据以明文保存在闪存中。Secure Boot、闪存加密和回退保护均未启用。
恢复旧闪存镜像可能带回已撤销的凭据，因此恢复后每块活动板卡都需要新的凭据代次。
干扰、流量元数据和被攻破的网关不在保护范围内。
[威胁模型（英文）](../en/THREAT_MODEL.md) · [实现](../../src/app/secure_link.cpp)

<a name="airtime-and-slot-budget"></a>

## 空口时间和时隙预算

每个符号在所有现行页面中只有一个含义。$`L`$ 为送入 LoRa 调制解调器的字节数，$`s`$ 为扩频因子，
$`B`$ 为以 Hz 表示的带宽。公式中的常数适用于 SF7 至 SF12（SX1261/2 数据手册第 6.1.4 节）。
[Semtech LoRa 计算器](https://www.semtech.com/design-support/lora-calculator)

```math
\begin{aligned}
T_{\mathrm{sym}}(s)&=\frac{2^{s}}{B},\\
n_{\mathrm{code}}(L,s)
  &=\max\!\left(0,\left\lceil
     \frac{8L-4s+28+16\,u_{\mathrm{CRC}}-20\,u_{\mathrm{IH}}}
          {4\,(s-2\,u_{\mathrm{DE}})}
     \right\rceil\right).
\end{aligned}
```

```math
\begin{aligned}
n_{\mathrm{sym}}(L,s)
  &= n_{\mathrm{pre}}+n_{\mathrm{sync}}+n_0+c\,n_{\mathrm{code}}(L,s),\\
T_{\mathrm{air}}(L,s)
  &= n_{\mathrm{sym}}(L,s)\,T_{\mathrm{sym}}(s).
\end{aligned}
```

| 符号 | 含义 | 取值 |
|---|---|---|
| $`u_{\mathrm{CRC}}`$、$`u_{\mathrm{IH}}`$、$`u_{\mathrm{DE}}`$ | 标志位，取 0 或 1：PHY CRC、隐式帧头、低速率优化 | SF7–SF10 时为 1、0、0 |
| $`n_{\mathrm{pre}}`$、$`n_{\mathrm{sync}}`$、$`n_0`$ | 配置的前导符号、固定同步符号、首批载荷符号 | 8、4.25、8 |
| $`c`$ | 每编码组符号数 | CR 4/5 时为 5 |
| $`B`$、$`s_{\mathrm{c}}`$、$`s_i`$ | 带宽、控制 SF、客户端 $`i`$ 的 DATA SF | 125 kHz、SF9、SF7–SF10 |
| $`s_i^{\mathrm{R}}`$ | 名单位置 $`i`$ 的 Request SF | $`\max(s_{\mathrm{c}},s_i)`$，[静默位置](#rotating-schedule)为 SF10 |
| $`\mathcal{S}_k`$、$`\mathcal{G}_k`$、$`\mathcal{G}_k^{*}`$ | 第 $`k`$ 帧的名单、其中获授权的客户端、$`\mathcal{G}_k`$ 中最长的 $`G_{\mathrm{r}}`$ 个时隙 | 最多 8、8 和 4 个位置 |
| $`\ell_i`$ | 预留时为载荷上限，运行时为授权字节数 | 1–64 B，默认上限 32 B |
| $`L_{\mathrm{hdr}}`$、$`L_{\mathrm{sess}}`$、$`L_{\mathrm{tag}}`$ | 帧头、DATA 中的网关 boot ID、认证标签 | 28 B、4 B、16 B |
| $`N_{\mathrm{r}}`$、$`G_{\mathrm{r}}`$ | 重传轮数、每轮重传时隙数 | 3、4 |
| $`T_{\mathrm{B}}`$、$`T_{\mathrm{G}}`$、$`T_{\mathrm{A}}`$、$`T_{\mathrm{R},i}`$ | 一个 Beacon、Grant、位图及 $`s_i^{\mathrm{R}}`$ 下 Request 的空口时间 | 按[安全空口 v7](#secure-wire-v7) 的长度计算 |
| $`\delta`$、$`T_{\mathrm{tail}}`$、$`T_{\mathrm{frame}}`$ | 时隙保护、帧尾预留、帧周期 | 160 ms、300 ms、15 s |

![SF7 至 SF10 下单个报文的空口时间与长度](../research/figures/airtime.svg)

```math
\begin{aligned}
L_{\mathrm{o}} &= L_{\mathrm{hdr}}+L_{\mathrm{sess}}+L_{\mathrm{tag}},\\
T_{\mathrm{slot},i} &= T_{\mathrm{air}}(\ell_i+L_{\mathrm{o}},\,s_i)+\delta,\\
T_{\mathrm{data}} &= \sum_{i\in\mathcal{G}_k}T_{\mathrm{slot},i},\\
T_{\mathrm{retry}} &= \sum_{i\in\mathcal{G}_k^{*}}T_{\mathrm{slot},i}.
\end{aligned}
```

```math
\begin{aligned}
T_{\mathrm{req}} &= \delta_{\mathrm{req}}
    +\sum_{i\in\mathcal{S}_k}(T_{\mathrm{R},i}+\delta)+\delta,\\
T_{\mathrm{fb}} &= (N_{\mathrm{r}}+1)\,T_{\mathrm{A}}+\delta_{\mathrm{first}}
    +N_{\mathrm{r}}(\delta_{\mathrm{before}}+\delta_{\mathrm{after}})
    +\delta_{\mathrm{last}}+\delta_{\mathrm{close}},\\
T_{\mathrm{ctrl}} &= T_{\mathrm{B}}+T_{\mathrm{req}}+T_{\mathrm{G}}
    +T_{\mathrm{fb}}+2\,\delta_{\mathrm{sign}}.
\end{aligned}
```

```math
T_{\mathrm{res}}=T_{\mathrm{ctrl}}+T_{\mathrm{data}}
+N_{\mathrm{r}}\,T_{\mathrm{retry}}+T_{\mathrm{tail}}
\le T_{\mathrm{frame}}.
```

$`T_{\mathrm{req}}`$ 包含 Request 时隙及其间隔，$`T_{\mathrm{fb}}`$ 包含四个位图及其间隔。预留时取
$`\mathcal{G}_k=\mathcal{S}_k`$ 和载荷上限，因此覆盖每轮都重传最长时隙的情况。
网关在公布名单之前以及预留更高 DATA SF 之前检查该不等式。

固件不使用 SF11 和 SF12。最长的 DATA 报文为 SF10 下 112 B，用时 1.108 s，在驱动的 2 s 发射时限内。
[空口时间计算](RF_PROFILES.md#airtime-engine)

<a name="schedule-timing"></a>

### 调度时序

| 时序参数 | 取值 |
|---|---:|
| 换频提前量 | 20 ms |
| Beacon 在网格点之前的签名提前量 | 220 ms |
| Beacon 在网格点之后的发射窗口 | 60 ms |
| Request 与 DATA 发射窗口 $`\delta_{\mathrm{tx}}`$ | 60 ms |
| Request 与 DATA 时隙保护 $`\delta`$ | 160 ms |
| 接收半窗口 $`\delta_{\mathrm{rx}}`$ | 80 ms |
| Grant 与位图的发射窗口，含签名 | 220 ms |
| 签名控制帧相对标称时间的最晚完成时间 $`\delta_{\mathrm{sign}}`$ | 240 ms |
| Beacon 或 Grant 实际结束后的间隔 $`\delta_{\mathrm{req}}`$ 与 $`\delta_{\mathrm{first}}`$ | 340 ms |
| 位图标称结束后的间隔 $`\delta_{\mathrm{after}}`$ 与 $`\delta_{\mathrm{close}}`$ | 580 ms |
| 位图之前的间隔 $`\delta_{\mathrm{before}}`$ 与 $`\delta_{\mathrm{last}}`$ | 160 ms |
| 帧尾预留 $`T_{\mathrm{tail}}`$ | 300 ms |

Request 时隙从实测的 Beacon 结束时间算起，首传 DATA 时隙从实测的 Grant 结束时间算起。
重传时隙按位图的标称时间安排，因此其间隔也覆盖迟到的位图。客户端按报文所载轮次的窗口检查位图，
从不由错过的位图推断重传时隙。

设当前时间为 $`t`$，第 $`a`$ 次发射的起点为 $`t_{i,a}`$，预计完成时间为 $`\hat{t}_{\mathrm{rx}}`$，
实际完成时间为 $`t_{\mathrm{rx}}`$。前两行给出发射窗口和接收窗口，第三行以 $`\alpha=1/4`$ 对 DATA SNR
$`y_i^{\mathrm{D}}`$ 滤波。当前 SF 下首传的第一个有限样本用于初始化滤波。

```math
\begin{aligned}
0 &\le t-t_{i,a}<\delta_{\mathrm{tx}},\\
-\delta_{\mathrm{rx}} &\le t_{\mathrm{rx}}-\hat{t}_{\mathrm{rx}}<\delta_{\mathrm{rx}},\\
\bar{y}_i^{\mathrm{D}}
   &\gets(1-\alpha)\,\bar{y}_i^{\mathrm{D}}+\alpha\,y_i^{\mathrm{D}}.
\end{aligned}
```

驱动在装入报文前、切换射频通路前和 SET_TX 前检查发射窗口。迟到的报文不发送。SET_TX 时 BUSY 若为高电平，
驱动返回错误而不等待。SPI 时间、射频切换、换频时间和时钟漂移均未实测（NOT MEASURED）。
[各保护时间的推导](RF_PROFILES.md#timing-budget)

<a name="frame-grid"></a>

### 帧网格

帧网格是同一网关会话中间隔 15 秒的帧起始时间。第 $`k`$ 帧对应网格点
$`t^{\mathrm{L}}_k=t^{\mathrm{L}}_1+(k-1)\,T_{\mathrm{frame}}`$。即使网关在某点没有发送 Beacon，
例如空口时间限值不允许，帧号也在该点递增。以本会话中最后接受的 Beacon $`k_0`$ 为参考，
客户端仅在满足下式时接受 Beacon $`k`$：

```math
\left|t_k-\bigl(t_{k_0}+(k-k_0)\,T_{\mathrm{frame}}\bigr)\right|
\le \varepsilon_0+\rho\,(k-k_0)\,T_{\mathrm{frame}},
```

其中 $`\varepsilon_0=80`$ ms，$`\rho=100`$ ppm 为假定的相对时钟误差，尚未实测（NOT MEASURED）。
该检查在验签之前进行。事后重放的录制 Beacon 最多使时隙表偏移该界限（ERR-103）。
一小时内未接受 Beacon 时，参考 $`k_0`$ 失效。串口日志把被拒收的 Beacon 记为 `beacon_off_lattice`。

Beacon 从不早于其网格点开始。因此，未经 Grant 确认的参考会让位于起始时间提前超过界限的较新帧。
替换之后，以及复位后收到已存会话的首个 Beacon 时，客户端只把该 Beacon 用作时间参考（参考 Beacon），
在后续落在同一网格上的 Beacon 之后再发送 Request（ADR-079）。

新的网关会话在首个 Beacon 之前监听 $`T_{\mathrm{frame}}+\delta`$ = 15.16 秒。客户端在最后接受 Beacon 后的同样时间内，
把新会话的 Beacon 视为过期。因此，网关复位前公布的时隙表在新时隙表开始之前结束。

<a name="frame-capacity"></a>

### 帧容量

下表拆分单一 DATA SF、32 B 上限时最大分组的 $`T_{\mathrm{res}}`$，单位为秒。
网关控制包括 Beacon、Grant 和四个位图。

| DATA SF | 每帧客户端数 | 预留 | 签名网关控制 | Request | 首传 DATA | 重传 DATA | 保护、处理与帧尾预留 |
|---|---:|---:|---:|---:|---:|---:|---:|
| SF7 | 3 | 13.648 | 3.713 | 1.232 | 0.431 | 1.293 | 6.980 |
| SF8 | 2 | 12.664 | 3.611 | 0.821 | 0.513 | 1.539 | 6.180 |
| SF9 | 2 | 14.225 | 3.611 | 0.821 | 0.903 | 2.710 | 6.180 |
| SF10 | 1 | 12.994 | 3.426 | 0.739 | 0.862 | 2.587 | 5.380 |

首传 DATA 占各预留的 3–7%。第四个 SF7 客户端需要 15.597 秒。三个 SF7 客户端时，包含全部重传的所有报文用时 6.668 秒，
保护、处理与帧尾预留用时 6.980 秒。分组能扩大到多少取决于签名、验签和收发切换的实测时间。
[模型](../../tools/model_multiclient.py)和主机测试得到与固件相同的预留时间。

在占空比限制下，只有限值容得下分组的 Beacon、Grant 和四个位图时，网关才发送 Beacon。
只有限值容得下均按 SF10 计算的 Request 和四次 DATA 尝试时，客户端才发送 Request。两项检查都另加 2 秒发射看门狗时间。
[调度可行性](RF_PROFILES.md#schedule-feasibility)

<a name="rotating-schedule"></a>

## 轮换调度

![一台网关按空口预算轮换分组，每帧服务一组](../research/figures/rotation.svg)

登记表包含 1–128 个客户端，ID 连续并跳过网关 ID。网关为 1 且登记表满时，客户端 ID 为 2–129。
已发送帧指网关按时完成 Beacon 的帧。已发送帧列出某客户端，即为对该客户端的一次轮询。

**轮换模式**按 ID 顺序取载荷上限下能放入一帧的最长连续登记位置。每个位置按期望 DATA SF 与预留 DATA SF 中较高者计算。
下一组从第一个未放入的位置开始，到登记表末尾时一轮结束。只有 Beacon 按时完成时游标才移动，
因此错过发射窗口后，下一帧仍从同一位置开始（ERR-120）。分组会重新选择，SF 改变时可能不同。构建期检查证明，一个 64 B、SF10 的客户端可独占一帧。

**新鲜度模式**（`ADAPTIVE_LORA_SCHEDULER=1`）先选取等待达到轮换帧数两倍的位置，等待最久者在前。
然后按年龄平方的期望降幅指标加入其他位置，只要分组仍满足同一预留。在同一网关会话内，
轮询间隔最多为 $`2W+N-1`$ 个已发送帧，其中 $`N`$ 为登记位置数，$`W`$ 为该区间内最大的轮换帧数。
该上限约束轮询之间的时间，不约束接收记录之间的时间。
每组最多 $`G=8`$ 个客户端时，一次选择的复杂度为 $`O(N\log N+N\,G)`$。[算法 1 与结果（英文）](../research/README.md)

Beacon 可以按 ID 递增顺序列出任意已登记客户端。客户端接受两种模式的分组，因此只有网关的构建不同（ADR-075）。

连续两次轮询都没有有效 Request 时，该位置为静默位置，网关以 SF10 开放其 Request 时隙。
Request 在该时隙到达后，时隙在八次轮询内保持 SF10，供 SF 规则找到 DATA SF（ADR-070）。

| 登记客户端数 | 全部 SF7 | 全部 SF8 | 全部 SF9 | 全部 SF10 | 依次混合 SF7–SF10 |
|---:|---:|---:|---:|---:|---:|
| 1 | 15 秒 | 15 秒 | 15 秒 | 15 秒 | 15 秒 |
| 4 | 30 秒 | 30 秒 | 30 秒 | 60 秒 | 45 秒 |
| 8 | 45 秒 | 60 秒 | 60 秒 | 120 秒 | 75 秒 |
| 16 | 90 秒 | 120 秒 | 120 秒 | 240 秒 | 135 秒 |
| 32 | 165 秒 | 240 秒 | 240 秒 | 480 秒 | 255 秒 |
| 63 | 315 秒 | 480 秒 | 480 秒 | 945 秒 | 480 秒 |
| 64 | 330 秒 | 480 秒 | 480 秒 | 960 秒 | 495 秒 |
| 70 | 360 秒 | 525 秒 | 525 秒 | 1,050 秒 | 540 秒 |
| 84 | 420 秒 | 630 秒 | 630 秒 | 1,260 秒 | 645 秒 |
| 96 | 480 秒 | 720 秒 | 720 秒 | 1,440 秒 | 735 秒 |
| 128 | 645 秒 | 960 秒 | 960 秒 | 1,920 秒 | 975 秒 |

上表给出 32 B 上限、没有跳过帧时一轮的时长。只有 SF10 客户端使用 SF10 Request。静默位置增加 SF10 Request 时，
32 B 下单一 DATA SF 的分组不变，但混合分组可能变小：全部 Request 为 SF10 时，128 个客户端的混合轮次为 1,440 秒，而不是 975 秒。
缺席的客户端仍会被轮询。交付还需要下行的 SF9 控制帧，
因此 SF10 DATA 不会扩大 Beacon 的覆盖范围。
[控制与 DATA 覆盖](RF_PROFILES.md#control-and-data-coverage)

<a name="adaptation-and-recovery"></a>

## 自适应与恢复

<img src="../research/figures/adaptive-algorithm-adr.png" alt="算法 3。网关的默认 DATA SF 规则：近期丢包提高 SF，锁定且 SNR 足够时试用较低 SF，试用失败则回退。" width="480">

算法 3 是单个客户端 DATA SF 的默认规则。$`a=0`$ 为首传，$`a=1,\dots,N_{\mathrm{r}}`$ 为重传轮次。
首传成功指应用接收了第 0 次发射的 DATA。所有计数以该客户端的轮询为单位。
[符号与步骤](#algorithm-notation) · [源码](../../src/app/adr_policy.cpp)

| 符号 | 含义 | 取值 |
|---|---|---:|
| $`N_{\mathrm{obs}}`$、$`N_{\mathrm{up}}`$ | 报告窗口长度、窗口中启动升 SF 试用的丢失次数 | 3、2 |
| $`N_{\mathrm{lock}}`$、$`N_{\mathrm{probe}}`$ | 锁定和降 SF 试用所需的连续首传成功次数 | 3、6 |
| $`N_{\mathrm{ack}}`$、$`N_{\mathrm{cool}}`$ | 试用期限、升 SF 试用失败后的等待 | 6、6 |
| $`N_{\mathrm{hold}}`$ | 回退后再次试用较低 SF 之前的首传成功次数 | 8 |
| $`N_{\mathrm{idle}}`$ | 距上次有效 Request 的轮询次数，达到时重置状态 | 4 |
| $`N_{\mathrm{fresh}}`$ | 会话首次接收 DATA 之前启动试用的丢失次数 | 1 |
| $`s_i^{\mathrm{want}}`$、$`s_i^{\mathrm{res}}`$、$`s_i^{\mathrm{mem}}`$、$`s_i^{\mathrm{back}}`$ | 期望、预留、记忆和回退 SF | SF7–SF10 |
| $`s_i^{\mathrm{del}}`$、$`k_i^{\mathrm{req}}`$、$`k_i^{\mathrm{del}}`$ | 上次接收的 DATA 的 SF、上次 Request 和接收 DATA 的轮询 | |
| $`N_i^{\mathrm{first}}`$、$`N_i^{\mathrm{hold}}`$ | 当前连续首传成功次数、剩余等待次数 | |
| $`\Gamma^{\mathrm{probe}}_{s_i-1}`$ | 试用 SF7、SF8 或 SF9 所需的滤波后 DATA SNR | −3.5、−6、−8.5 dB |

**丢失证据。** $`M^{\mathrm{R}}_s=y^{\mathrm{R}}+b_s-\Gamma_s`$ 为当前 Request SNR 在 DATA SF $`s`$ 下的余量。
重传成功，或没有收到 DATA 且 $`M^{\mathrm{R}}_s<M_{\mathrm{up}}`$ 时，指示量 $`e`$ 为 1。
本地故障使网关只观测到首传时隙时，$`e`$ 为 0。
网关在首传时隙内处于接收状态但没有接收到 DATA 时，指示量 $`e^{\mathrm{miss}}`$ 为 1。
缺席、应用拒收以及该时隙内的本地射频故障不产生报告。

```math
\begin{aligned}
\mathbf{e}_i^{\mathrm{loss}}
  &\gets \mathrm{Tail}_{N_{\mathrm{obs}}}
  \bigl(\mathbf{e}_i^{\mathrm{loss}}\mathbin{\|}e\bigr),
  & e=1 &\;\land\; \sum_j e^{\mathrm{loss}}_{i,j}\ge N_{\mathrm{up}},\\
\mathbf{e}_i^{\mathrm{miss}}
  &\gets \mathrm{Tail}_{N_{\mathrm{obs}}}
  \bigl(\mathbf{e}_i^{\mathrm{miss}}\mathbin{\|}e^{\mathrm{miss}}\bigr),
  & e^{\mathrm{miss}}=1 &\;\land\; \sum_j e^{\mathrm{miss}}_{i,j}\ge N_{\mathrm{up}}.
\end{aligned}
```

**升 SF。** 任一条件都会以高一级 SF 启动试用。整个名单的预留仍能放入一帧时，下一个 Grant 使用该 SF。
在试用 SF 下轮询而没有接收 DATA 时，试用再升一级。Request 确认了在试用 SF 下接收的 DATA 时，试用得到确认，
这一确认称为回执。分组没有余地时，客户端保持较低的授权 SF，试用等待，因为下一组按期望 SF 计算。
在 SF10 下出现这样的轮询或到达期限时，试用回退。

**锁定。** 连续三次首传成功且有同一 SF 的回执时锁定。锁定保存 $`s_i^{\mathrm{mem}}`$，并释放更高的预留。
较高 SF 的回执也会提高 $`s_i^{\mathrm{mem}}`$。

**降 SF。** 锁定且等待期结束后，若有六次首传成功和当前 SF 的回执，且滤波后的 SNR 不低于 $`\Gamma^{\mathrm{probe}}_{s_i-1}`$，
则以低一级 SF 启动试用。较低 SF 锁定之前保留较高的预留。首传失败或期限内没有回执时回退。

**空闲。** 连续 $`N_{\mathrm{idle}}`$ 次轮询没有有效 Request 时，网关丢弃样本和较高的预留。
同一 boot ID 的客户端返回时从记忆的 SF 开始；若上次接收的 DATA 使用了更高 SF，则从该 SF 的试用开始。
新的客户端 boot ID 或网关会话清除全部状态。

**会话开始。** 会话首次接收 DATA 之前，若 Request 余量低于 $`M_{\mathrm{down}}`$ 或缺失，一次丢失即启动试用。
此时，Request 余量未确认的 SF10 丢失使试用保持到期限。Request 在静默位置的 SF10 时隙中到达时，
启动 SF10 试用或把进行中的试用移到 SF10，除非其 SNR 不低于 −8.5 dB。这样的 Request 在 SF9 下也能到达
（ADR-060、ADR-078、ADR-081）。

**重传。** 网关只向已有 Grant 而 DATA 尚未到达的客户端授权重传，每轮最多四个。只有位图按时完成时才开放时隙。
每个位图重复列出所有已接收的位置，因此后面的位图可以确认较早的 DATA。

<a name="loss-cause-aware-adr"></a>

### 按丢包情况调整

`ADAPTIVE_LORA_ADR_RULE` 可选择两种余量规则之一。它们替换上面的第一个条件和降 SF 的 SNR 条件。
第二个条件、预留、回执和回退保持不变。

#### 卡尔曼估计器

`MARGIN_KALMAN` 跟踪 SNR 电平 $`\mu`$（dB）及其每份报告 $`\nu`$ 的斜率 $`\dot{\mu}`$（dB）。
观测 $`y_\nu`$ 为 Request SNR。没有该值时，使用 DATA SNR 减去偏移 $`b_s`$。

```math
\begin{aligned}
\boldsymbol{\theta}_\nu &= [\mu_\nu,\dot{\mu}_\nu]^{\mathsf T},
& \mathbf{F}&=\begin{bmatrix}1&1\\0&1\end{bmatrix},
& \mathbf{H}&=\begin{bmatrix}1&0\end{bmatrix},\\
\mathbf{Q}&=\begin{bmatrix}\sigma_\mu^2&0\\0&\sigma_{\dot\mu}^2\end{bmatrix},
& \boldsymbol{\theta}_\nu^- &= \mathbf{F}\boldsymbol{\theta}_{\nu-1},
& \mathbf{P}_\nu^-&=\mathbf{F}\mathbf{P}_{\nu-1}\mathbf{F}^{\mathsf T}+\mathbf{Q},\\
\tilde{y}_\nu&=y_\nu-\mathbf{H}\boldsymbol{\theta}_\nu^-,
& S_\nu&=\mathbf{H}\mathbf{P}_\nu^-\mathbf{H}^{\mathsf T}+\sigma_y^2,
& \mathbf{K}_\nu&=\mathbf{P}_\nu^-\mathbf{H}^{\mathsf T}/S_\nu,\\
\boldsymbol{\theta}_\nu&=\boldsymbol{\theta}_\nu^-+\mathbf{K}_\nu\tilde{y}_\nu,
& \mathbf{P}_\nu&=(\mathbf{I}-\mathbf{K}_\nu\mathbf{H})\mathbf{P}_\nu^-,
& \hat{y}&=\mathbf{H}\mathbf{F}\boldsymbol{\theta}_\nu,\\
\sigma_{\hat{y}}^2&=\mathbf{H}(\mathbf{F}\mathbf{P}_\nu\mathbf{F}^{\mathsf T}+\mathbf{Q})\mathbf{H}^{\mathsf T},
& M_s&=\hat{y}+b_s-\Gamma_s-c_\sigma\sigma_{\hat{y}} .
\end{aligned}
```

$`\mathbf{P}`$ 为状态协方差，$`\mathbf{Q}`$ 为过程噪声，$`\sigma_y^2`$ 为测量方差，$`\mathbf{K}_\nu`$ 为增益。
首个有限样本设定电平、零斜率和对角协方差 $`(\sigma_y^2,P_{\dot\mu,0})`$。报告没有有限 SNR 时保留预测值。
缺席和排除的报告不推进滤波。一步对应一份报告，而不是固定时间。滤波器不剔除异常值。

`MARGIN_EWMA` 取 $`r=y_\nu-\mu`$，再计算 $`\mu\gets\mu+\alpha r`$ 和
$`\sigma^2\gets(1-\alpha)(\sigma^2+\alpha r^2)`$，不含斜率。没有有限 SNR 的报告不改变任何值。

| 量 | 暂定值 |
|---|---|
| SF7、SF8、SF9、SF10 的 SNR 门限 $`\Gamma_s`$ | −7.5、−10、−12.5、−15 dB |
| 偏移 $`b_s`$，DATA SNR 减 Request SNR | 0 dB |
| 余量 $`M_s=\hat{y}+b_s-\Gamma_s-c_\sigma\sigma_{\hat{y}}`$ | $`c_\sigma=1`$ |
| 证据 $`E\gets\gamma E+\beta`$ | $`\gamma=0.75`$；$`e=1`$ 的全部丢失时 $`\beta=1.0`$，重传成功时 0.4，否则 0 |
| 升 SF | $`e=1`$、$`E\ge E_{\mathrm{up}}=1.5`$ 且 $`M_s<M_{\mathrm{up}}=0`$ dB |
| 试用较低 SF | 锁定、回执、六次首传成功且 $`M_{s-1}\ge M_{\mathrm{down}}=4`$ dB |
| EWMA | $`\alpha=0.25`$ |
| 卡尔曼 | $`\sigma_\mu^2=0.16`$、$`\sigma_{\dot\mu}^2=0.01`$、$`\sigma_y^2=1.0`$、$`P_{\dot\mu,0}=0.25`$ |

从零开始，$`n`$ 次相同权重给出 $`E_n=\beta\,(1-\gamma^n)/(1-\gamma)`$。连续两次全部丢失或十次重传成功后，
证据超过 $`E_{\mathrm{up}}`$。所有数值都没有用现场数据标定。RSSI 只记录，不启动试用。

每行 `V3_LINK_SAMPLE` 报告一个名单位置。`class` 为 `OK_FIRST`、`RESCUED_SAME_SF`、`LOST_ALL`、
`PRIMARY_MISS`（只观测了首传时隙）、`ABSENT`（没有有效 Request）或 `EXCLUDED`（本地时序故障或应用拒收）。
缺失的数值为 `N/A`。字段 `adr` 给出动作：

| `adr` 值 | 含义 |
|---|---|
| `step_up`、`recovery_probe` | 由第一个或第二个条件启动升 SF 试用 |
| `recovery_next` | 试用再升一级 SF |
| `recovery_wait_ack`、`recovery_confirmed` | DATA 已到达而回执未到；回执已到达 |
| `recovery_budget` | 授权 SF 低于试用 SF。试用等待，或在期限时以 `decision=rollback` 结束。 |
| `recovery_retry` | SF10 丢失后保持试用，用于会话开始或启用 `ADAPTIVE_LORA_SF10_RETRY` 时 |
| `recovery_failed`、`recovery_cooldown` | 试用已回退；新试用必须等待 |
| `loss_unconfirmed` | 没有收到 DATA，且 Request 余量不能解释丢失 |
| `probe_lower`、`rollback`、`probe_no_receipt` | 降 SF 试用开始；因首传失败而结束；因没有回执而结束 |
| `budget_limited` | 帧内没有余地，授权 SF 与期望 SF 不同 |
| `timing_invalid`、`rx_window_unobserved` | 网关错过自身时隙表，或在某时隙内没有监听。这不是无线丢失，也不产生报告。 |
| `absent`、`app_refused` | 没有收到有效 Request；应用拒收 DATA |
| `locked`、`locked_within_budget` | SF 已锁定；锁定在低于期望 SF 的授权 SF 上，该 SF 成为期望 SF |
| `ceiling` | 丢失情况要求更高的 SF，但 DATA SF 已是 SF10。锁定解除。 |
| `observe`、`primary_loss` | 没有动作；首传时隙没有收到 DATA，且后续时隙没有全部观测到 |
| `fixed_sf` | 该构建只授权 SF7 |

`margin` 针对授权的 SF。`score` 为新试用清零之前的值。默认规则下两者均为 `N/A`。

`ADR_PROBE` 的 `result=expired` 表示试用在两份报告之间结束。网关无法区分 Grant 丢失与 DATA 丢失。
判断原因前应对照客户端日志。

<a name="algorithm-notation"></a>

## 协议伪代码符号

[算法 1](../../README.zh-CN.md#algorithm-1-gateway-scheduling)使用[研究报告（英文）](../research/README.md)的符号。
[算法 2](../../README.zh-CN.md#algorithm-2-client-delivery)和算法 3 调用以下步骤：

| 算法 | 步骤或名称 | 含义 |
|---|---|---|
| 2 | `ReceiveBeacon` | 通过帧网格、会话和签名检查后接受 Beacon。 |
| 2 | `MyTurn` | Beacon 列出本客户端，有待发载荷，且该 Beacon 不是[参考 Beacon](#frame-grid)（ADR-079）。 |
| 2 | `PendingPayload` | 从端口读取待发载荷 $`D`$。记录交付时其长度包含 6 B 记录头。`LATEST_VALUE` 队列在 Request 之前可以替换它，因此在收到 Beacon 时和到达 Request 时隙时各检查一次长度。 |
| 2 | `SlotOpen` | 在发射窗口内到达 Request 时隙，且没有未确认会话的退避。 |
| 2 | `ReserveAirtime` | 空口时间限值容得下 SF10 的一次 Request 和 $`N_{\mathrm{r}}+1`$ 次 DATA，另加 2 秒发射看门狗时间。 |
| 2 | `RequestGrant` | 在时隙内发送 Request。仅在会话、帧号、客户端 boot ID、长度和挑战值均一致时，接受及时到达的签名 Grant。确认会话并尝试保存提高后的下限。 |
| 2 | `SendData` | 第 0 轮使用首传 DATA 时隙。之后的轮次需要重传授权和有效时隙，并复用已密封的字节。返回值说明发射是否开始。 |
| 2 | `ReceiveBitmap` | 返回接收集合 $`\mathcal{A}`$、重传集合 $`\mathcal{R}`$ 和有效标志 $`v`$。本轮没有有效位图时两个集合为空，$`v=0`$，下一轮不能重传。 |
| 2 | `PENDING` | 没有发送 DATA。这不是最终结果，载荷等待之后的帧。 |
| 2 | `NOT_ADMITTED` | $`D`$ 大于 Beacon 中的字节上限。默认固件的 FIFO 保留该记录。 |
| 2 | `ACCEPTED` | DATA 已发送，且有效位图列出本客户端。记录交付时队列随后删除首条记录，删除失败则保留。 |
| 2 | `MISSING` | DATA 已发送，第 $`N_{\mathrm{r}}`$ 轮的有效位图未列出本客户端。被应用拒收的 DATA 也归入此结果。 |
| 2 | `UNKNOWN` | DATA 已发送，但没有收到第 $`N_{\mathrm{r}}`$ 轮的有效位图，即使更早的位图有效。 |
| 3 | `ExpireTrial`、`ApplyReceipt` | 轮询开始时结束过期的试用。Request 到达时应用其回执和空闲规则。 |
| 3 | `StartTrial`、`Rollback` | 改变 $`s_i^{\mathrm{want}}`$ 并保留原 SF。回退时恢复原 SF，开始等待期；升 SF 试用失败时还开始等待 $`N_{\mathrm{cool}}`$。 |
| 3 | $`o_i`$ | 轮询结果：首传成功、重传成功、丢失，或缺席与排除。 |
| 3 | $`N_i^{\mathrm{need}}`$ | 启动试用的丢失次数：会话首次接收 DATA 之前，Request 余量低于 $`M_{\mathrm{down}}`$ 或缺失时为 $`N_{\mathrm{fresh}}`$，否则为 $`N_{\mathrm{up}}`$。 |

<a name="integration-prompt"></a>
<a name="integration"></a>

## 集成

在受支持的 Heltec 板卡上运行 `Esp32Firmware`，在同一任务中调用其 `setup()` 和 `loop()`。
固定提交版本、编译选项、依赖版本和分区表。其他板卡需要自己的射频和闪存验证。
[ESP32 适配器](../../src/app/esp32_firmware.h) · [编译选项](CONFIGURATION.md#build-options)

1. 将客户端负载类型配置为 `application`，所有板卡使用相同的交付模式和网络设置。默认启用记录交付，
   占用载荷上限中的 6 B，因此 32 B 上限为应用留出 26 B。[配置](CONFIGURATION.md#delivery-mode)
2. 定义带版本的二进制载荷，明确字节序、单位、采样时间和稳定的测量标识。在固件循环中用
   `Esp32Firmware::submitPayload` 提交。采样任务通过自己的同步缓冲区把字节交给该循环。
   客户端 FIFO 保存八条记录，每次轮询可发送一条。
   [载荷接口](../../src/app/payload_port.h)
3. 在网关调用 `setup()` 之前挂接 `RecordSink`。默认固件只在记录交付启用时接受它。没有挂接时，网关在记录的元数据行写入串口日志后即确认该记录，
   测量值不保存。字节只在回调期间有效，应复制后使用。
4. 先在主机上测试接收端：提交后 ACK 丢失、存储拒收或变慢、队列已满，以及两端分别和同时复位。
   板卡上的回调和闪存耗时未实测（NOT MEASURED）。
   [待做的台架工作（英文）](../agents/STATE.md) · [代理交接](OPERATIONS.md)

| 提交结果 | 含义与处理 |
|---|---|
| `QUEUED` | 字节已复制。记录交付时闪存提交已确认。 |
| `BUSY` | 端口被占用、当前不能安全写闪存，或正在切换模式。保留样本并重试。 |
| `QUEUE_FULL` | 保留新样本或执行丢弃策略。FIFO 保留旧记录。 |
| `STORE_FAILED` | 报告存储故障。用同一测量标识处理不确定的提交。 |
| `TOO_LARGE`、`INVALID_BYTES` | 修正长度或缓冲区。 |
| `INACTIVE` | 检查角色、配置和待重启状态。FIFO 有效时，射频停用期间仍可提交。 |

`payloadResult()` 返回最近一次链路结果，不是某条提交记录的回执。

<a name="delivery-semantics"></a>

### 交付语义

网关统计四个阶段：收到报文（`rx_packets`）、验证报文（`authenticated`）、应用接收（`app_accepted`）
和持久保存（`app_persisted`）。

| 接收端结果 | ACK 位 | 含义 |
|---|---|---|
| `REFUSED` | 否 | 应用没有接收记录。链路在本帧内不再提交该记录。 |
| `ACCEPTED` | 是 | 应用已接收记录。网关复位仍可能使其丢失。 |
| `PERSISTED` | 是 | 记录已持久保存。 |
| `DUPLICATE` | 是 | 此前已接收同一记录。 |

布尔型 `Receiver` 把 `true` 映射为 `ACCEPTED`，把 `false` 映射为 `REFUSED`。空口 v7 不向客户端说明记录是否持久保存。
需要这一含义的应用只在提交完成后返回 `PERSISTED`。
若提交对回调来说太慢：

1. 把记录复制到有界缓冲区，返回 `REFUSED`。
2. 在回调之外连同测量标识一起提交。
3. 同一测量标识再次到来时，仅在其提交已确认时返回 `DUPLICATE`，否则返回 `REFUSED`。

记录交付会在之后的轮询中再次提交该记录。单样本交付时，客户端应用须自行重新提交。
只在 RAM 中的记录不要返回 `ACCEPTED`：重复过滤器随后会确认每次重复，而网关复位会丢失该记录。
回调在 DATA 时隙内运行，`worst_sink_us` 报告其最长耗时。

同一帧内，应用最多看到一次同一已认证的 DATA。从 Request 到该次交换结束，载荷不能改变（ERR-109）。
单样本交付时，由应用处理未确认的结果。记录交付时，FIFO 在之后的轮询中（包括复位后）再次提交同一记录，
直到获得 ACK。链路不提供客户端之间的顺序。

<a name="bounded-queue-and-duplicate-filter"></a>

### 有界队列与重复过滤

| [`PayloadQueue`](../../src/app/payload_queue.h) 策略 | 用途 | 队列满时 |
|---|---|---|
| `LATEST_VALUE` | 只需要最新值 | 新值替换等待中的值；链路中的值在其 Request 之前也被替换（`superseded`） |
| `ORDERED` | 按顺序发送样本 | `REJECT_NEW` 返回 `QUEUE_FULL`；`DROP_OLDEST` 删除链路未持有的最旧样本（`evicted`） |
| `STORE_AND_FORWARD` | 样本须在客户端复位后保留 | 返回 `QUEUE_FULL`，全部记录保留在 `RecordStore` 中 |

默认固件在 `alora_fifo` 分区上运行 `STORE_AND_FORWARD`，容量八条，没有尝试次数上限。
因公布的上限较小而未被接纳的记录继续保留。样本以 `delivered`、`superseded`、`evicted`、`expired` 或
`not_admitted` 之一离开队列。`ORDERED` 和 `LATEST_VALUE` 需要 1–32 的尝试次数上限。

`RecordStore` 必须原子提交、保持 FIFO 顺序，并在调用失败后保持不变。删除首条记录失败时，队列暂停后续记录，
每个帧周期重试一次。删除前断电可能使同一标识的记录重复（ERR-147）。
已存记录多于配置容量，或两条记录标识相同时，队列保持停用，存储内容不变，
因此应检查 `begin()` 的返回值。缩减容量之前，先恢复原容量并发送全部记录。
存储调用在固件循环中运行，必须在有界时间内返回。

自定义队列要求应用自行构建不含内置交付存储的 `FirmwareRuntime`，并在 `setup()` 之前调用 `attachQueue`。
`Esp32Firmware` 总是包含该存储，其中的自定义队列会使启动停止：记录交付启用时原因为 `delivery_queue_conflict`，
关闭时为 `delivery_adapter_requires_on`。

记录头由每次客户端启动时选定的 32 位流 ID 和 16 位序号组成，序号每 65,536 条记录回绕一次。
记录头位于加密载荷内。网关的 `RecordSink` 去掉记录头，把每条新记录提交一次，对重复记录返回 `DUPLICATE`。
其过滤器在 RAM 中为每个客户端保留两个流，每个流 32 个序号，并拒收早于该窗口的记录。网关复位后只有应用能识别重复记录，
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
