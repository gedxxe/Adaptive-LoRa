# 协议与公式

[首页](../../README.zh-CN.md) · [烧录与现场测试](BENCH_RUNBOOK.md) · [编译选项](BUILD_OPTIONS.md) · [结果](PROGRESS.md) · [English](../en/SCHEDULED_LINK.md)

## 帧格式

![单射频上的控制帧、DATA 与重传顺序](../research/figures/adaptive-frame.svg)

固件只有一种空口配置，即空口 v7 与调度修订版 4，同一网络的所有板卡运行同一镜像。内层帧
使用小端编码，帧头 28 字节，整帧最多 96 字节。帧头包含网络、源地址、目的地址、发送方
boot ID、帧号、序号及调度版本。Gateway 广播控制帧，Client 向 Gateway 发送 Request 和
DATA。[安全封装](#secure-wire-v7)包裹每个内层帧。

| 帧 | 发送方 | 帧头之后的内层字段 |
|---|---|---|
| Beacon | Gateway | 周期 µs (u32)、节点数 (u8)，每个节点的 ID (u16) 和字节上限 (u8)。字节上限的第 7 位表示该位置以 SF10 发送 Request。 |
| Request | Client | Gateway boot ID (u32)、请求字节数 (u8)、本会话上次确认的帧号 (u32，无则填零) |
| Grant | Gateway | 节点数 (u8)，每项为授权字节数 (u8)、Client boot ID (u32) 和 DATA SF (u8) |
| DATA | Client | Gateway boot ID (u32)，随后是授权的应用字节 |
| ACK 位图 | Gateway | 节点数、接收和重传位图（各 u8），随后是各位置的 Client boot ID (u32)，未确认填零 |

Grant 空项长度为 `0xFF`，boot ID 和 SF 为零。解码器检查长度、版本、网络、目的地址和
载荷布局。运行时核对当前帧、会话 ID、Grant 和接收窗口。Beacon、Grant 和位图使用控制 SF。Request
使用控制 SF；若客户端的 DATA SF 为 SF10，或网关为长期无请求的位置开放 SF10 请求时隙，则使用
SF10（ADR-070）。DATA 首传与重传使用授权 SF。认证帧头中的空口版本和调度版本使调度不同的镜像无法加入网络。`0.3.0`
之前的版本还提供空口 v1、v2、v3、v5 和 v6 对照镜像，保留在 Git 标签 `v0.2.0-alpha.7`
中（ADR-056）。

<a name="airtime-and-slot-budget"></a>

## 空口时间和时隙预算

$\lambda$ 是送入 LoRa 调制器的字节数，不含调制器添加的物理层头和 CRC。
$\sigma$ 为扩频因子，$\beta$ 为以 Hz 表示的带宽。
[Semtech LoRa 计算器](https://www.semtech.com/design-support/lora-calculator)

```math
\begin{aligned}
\tau_{\mathrm{sym}}(\sigma)&=\frac{2^\sigma}{\beta},\\
\nu_{\mathrm{coded}}(\lambda,\sigma)
  &=\max\!\left(0,\left\lceil
     \frac{\kappa\lambda-\alpha\sigma+\zeta_0+
        \zeta_{\mathrm{CRC}}\iota_{\mathrm{CRC}}-
        \zeta_{\mathrm{IH}}\iota_{\mathrm{IH}}}
      {\alpha(\sigma-\mu\iota_{\mathrm{DE}})}
     \right\rceil\right).
\end{aligned}
```

```math
\begin{aligned}
\nu_{\mathrm{sym}}(\lambda,\sigma)
  &= \pi+\psi+\xi+\gamma\nu_{\mathrm{coded}}(\lambda,\sigma),\\
\tau_{\mathrm{air}}(\lambda,\sigma)
  &= \nu_{\mathrm{sym}}(\lambda,\sigma)\,\tau_{\mathrm{sym}}(\sigma).
\end{aligned}
```

| 符号 | 含义 | 当前设置或公式系数 |
|---|---|---|
| $\kappa$、$\alpha$、$\mu$ | 每字节比特数、SF 系数、低速率优化分母修正量 | 8、4、2 |
| $\zeta_0$、$\zeta_{\mathrm{CRC}}$、$\zeta_{\mathrm{IH}}$ | 分子中的基准、CRC 及隐式头系数 | 28、16、20 |
| $\iota_{\mathrm{CRC}}$、$\iota_{\mathrm{IH}}$、$\iota_{\mathrm{DE}}$ | CRC、隐式头、低速率优化标志 | 当前 SF 范围采用 1、0、0 |
| $\pi$、$\psi$、$\xi$ | 配置的前导符号、固定同步后缀、基础载荷符号 | 8、4.25、8 |
| $\gamma$ | 每编码组符号数，即编码率的分母 | CR 4/5 时为 5 |
| $\beta$、$\sigma_{\mathrm{ctrl}}$、$\sigma_\iota$ | 带宽、共用控制 SF、各 Client 的 DATA SF | 125 kHz、SF9、SF7–SF10 |
| $\sigma_{\mathrm{R},\iota}$ | 名单位置 $\iota$ 的 Request SF | $\max(\sigma_{\mathrm{ctrl}},\sigma_\iota)$，无请求的位置为 SF10 |

$\Omega$ 为信标公告的名单，$\nu_\Omega=|\Omega|$ 包含有请求窗口的空闲节点。预留时取
$\Theta=\Omega$，$\lambda_\iota$ 为载荷上限；实际调度时 $\Theta$ 只包含获授权节点，
$\lambda_\iota$ 为授权长度。$\Theta^\star$ 由 $\Theta$ 内最多 $\varkappa$ 个最长时隙组成。

```math
\begin{aligned}
\eta &= \eta_{\mathrm{header}}+\eta_{\mathrm{session}}+\eta_{\mathrm{tag}},\\
\tau_{\mathrm{slot},\iota}
   &=\tau_{\mathrm{air}}(\lambda_\iota+\eta,\sigma_\iota)+\delta,\\
\tau_{\mathrm{data}}&=\sum_{\iota\in\Theta}\tau_{\mathrm{slot},\iota},\\
\tau_{\mathrm{retry}}&=\sum_{\iota\in\Theta^\star}\tau_{\mathrm{slot},\iota}.
\end{aligned}
```

```math
\begin{aligned}
\tau_{\mathrm{requests}} &= \delta_{\mathrm{request}}+\sum_{\iota\in\Omega}(\tau_{\mathrm{R},\iota}+\delta)+\delta,\\
\tau_{\mathrm{bitmaps}} &= (\varrho+1)\tau_{\mathrm{A}} + \delta_{\mathrm{first}}
    +\varrho(\delta_{\mathrm{before}}+\delta_{\mathrm{after}})\\
    &\quad+\delta_{\mathrm{last}}+\delta_{\mathrm{close}},\\
\tau_{\mathrm{ctrl}} &= \tau_{\mathrm{B}}+\tau_{\mathrm{requests}}
    +\tau_{\mathrm{G}}+\tau_{\mathrm{bitmaps}}+2\delta_{\mathrm{signed}}.
\end{aligned}
```

```math
\tau_{\mathrm{ctrl}}+\tau_{\mathrm{data}}+
\varrho\,\tau_{\mathrm{retry}}+\tau_{\mathrm{tail}}
\le \tau_{\mathrm{frame}}.
```

$\tau_{\mathrm{B}}$、$\tau_{\mathrm{G}}$、$\tau_{\mathrm{A}}$ 分别为控制 SF 下的 Beacon、Grant
和位图空口时间，$\tau_{\mathrm{R},\iota}$ 为位置 $\iota$ 在 $\sigma_{\mathrm{R},\iota}$ 下的 Request 空口时间，按[安全封装](#secure-wire-v7)
的完整空口长度计算。$\tau_{\mathrm{requests}}$ 包含请求窗口及它们与 Grant 前的间隔。
$\tau_{\mathrm{bitmaps}}$ 包含所有反馈帧、首次 DATA 前的间隔、重传轮次前后的间隔、最后
一帧反馈前的间隔及尾部保护时间。各间隔见[时序预算](#schedule-timing)。Gateway 先核对
不等式再预留更高 SF，试用较低 SF 时保留此前的额度。

| 符号 | 含义 | 取值 |
|---|---|---|
| $\eta_{\mathrm{header}}$、$\eta_{\mathrm{session}}$、$\eta_{\mathrm{tag}}$ | 帧头、DATA 中的 Gateway boot ID、DATA 认证标签 | 28 B、4 B、16 B |
| $\nu_\Omega$、$\lambda_\iota$ | 每帧客户端数、单节点载荷上限 | 最多 8 个。上限在配置时设定为 1 至 64 B（内层编码上限），默认 32 B。 |
| $\varrho$、$\varkappa$ | 重传轮数、每轮共享重传槽 | 3 轮、最多 4 槽 |
| $\delta$、$\tau_{\mathrm{tail}}$、$\tau_{\mathrm{frame}}$ | Request 与 DATA 时隙保护、帧尾预留、超帧周期 | 160 ms、300 ms、15 s |

**网关启动与重启。** 新的网关会话先监听 $\tau_{\mathrm{frame}}+\delta$，再发送第一个信标。复位后网关
无法得知此前公布的时隙表，而客户端会沿用该时隙表直至其结束。客户端在最后一次接收信标后的
$\tau_{\mathrm{frame}}+\delta$ 之内，也会把新会话的信标视为过期。这段 15.16 秒的等待使重启不会与
旧时隙表冲突，并使第一个新信标即可被接收。等待期间可刷新显示屏。

**信标格点（ADR-069）。** 会话的第 $\phi$ 帧对应格点 $L_\phi=L_1+(\phi-1)\tau_{\mathrm{frame}}$。
即使因空口预算推迟或没有可容纳的分组，帧号仍在每个格点递增，因此帧号度量会话时间。网关在
$L_\phi$ 之前 220 毫秒完成签名，并在其后 60 毫秒内开始发送。客户端根据同一会话中最后接受的
信标 $\phi_0$ 预测信标 $\phi$ 的起始时间，仅当满足下式时接受：

```math
\left|t_\phi-\bigl(t_{\phi_0}+(\phi-\phi_0)\tau_{\mathrm{frame}}\bigr)\right|
\le \varepsilon_0+\rho\,(\phi-\phi_0)\tau_{\mathrm{frame}},
```

其中 $\varepsilon_0=80$ 毫秒（发射偏差与接收时间戳），$\rho=100$ ppm 为假定的时钟误差，尚未实测。
该检查在验签之前进行。因此，事后重放的漏收信标最多使客户端时隙表偏移上述界限（ERR-103）。
一小时内未接受任何信标时，锚点失效，较大的时钟误差不会使客户端更长时间无法入网。
信标从不早于其格点开始，因此尚未被 Grant 确认的锚点，在同一会话较新的帧比锚点预测提前超过上述界限开始时让位于该帧：
这种锚点来自过期副本，例如复位后的第一个信标。替换了锚点的信标，以及复位后属于下限所在会话的第一个信标，只用于建立锚点；
客户端在下一个信标落在格点上之后再发送 Request（ADR-079，ERR-119）。

<a name="schedule-timing"></a>

### 调度时序

Heltec 网关对 Beacon 的封装耗时实测为 121.595 毫秒。签名预算在实测值上加 50% 余量，再按
40 毫秒向上取整为 200 毫秒。客户端验签预算为 300 毫秒，超过两倍实测签名时间，仍需实板验证。

| 时序参数 | 调度修订版 3 和 4 |
|---|---:|
| 换频提前量 | 20 毫秒 |
| 信标在格点前完成签名的提前量 | 220 毫秒 |
| 信标在格点后的发射窗口 | 60 毫秒 |
| 信标新鲜度界限 $\varepsilon_0+\rho\,\Delta t$ | 80 毫秒 + 100 ppm |
| Request 与 DATA 发射窗口 $\delta_{\mathrm{tx}}$ | 60 毫秒 |
| Request 与 DATA 时隙保护 $\delta$ | 160 毫秒 |
| 接收半窗口 $\delta_{\mathrm{rx}}$ | 80 毫秒 |
| 签名 Beacon、Grant 和 ACK 发射窗口 | 220 毫秒 |
| 预算中签名帧完成的最大延迟 $\delta_{\mathrm{signed}}$ | 240 毫秒 |
| Beacon 或 Grant 实际完成后 $\delta_{\mathrm{request}}$ 与 $\delta_{\mathrm{first}}$ | 340 毫秒 |
| ACK 预计完成后 $\delta_{\mathrm{after}}$ 与 $\delta_{\mathrm{close}}$ | 580 毫秒 |
| 位图前保护 $\delta_{\mathrm{before}}$ 与 $\delta_{\mathrm{last}}$ | 160 毫秒 |
| 帧尾预留 $\tau_{\mathrm{tail}}$ | 300 毫秒 |

Request 与首次 DATA 时隙以 Beacon 或 Grant 的实际完成时间为基准。重试采用固定的 ACK 调度，
必须同时预留 ACK 延迟、客户端验签和换频时间。准入计算包含完整时序及四个反馈窗口。接收端按
报文所载轮次检查反馈窗口。报文通过认证后，客户端按射频完成时间跳过已到期的轮次，再应用位图。
错过位图时不推断重试时隙。

设时隙起点为 $t_s$，允许发射的时长为 $\Delta_{\mathrm{tx}}$。无线适配器在准备好报文后检查
$t<t_s+\Delta_{\mathrm{tx}}$，并在准备好射频开关后再次检查。调度的 SET_TX 禁用 RadioLib
在 SPI 传输前后的隐式 GPIO 等待。驱动通过终止 IRQ 或现有软件超时处理完成状态。
若超过时限则跳过时隙；发出命令前发现 BUSY 则返回错误。此检查约束软件发出命令的时刻，
SPI 服务耗时和射频切换仍需实测。SX1262 另有硬件
发射超时。即使主循环在软件超时后才轮询，只要 IRQ 在原窗口内捕获，且芯片报告 TX_DONE 且无
超时标志，驱动仍确认该次发射完成。实际切换时间和时钟漂移仍待测量。
[无线设置](../../include/radio_config.h) · [空口时间与长度](../../src/common/protocol/multiclient_protocol.h) ·
[时隙安排](../../src/common/protocol/multiclient_protocol.cpp)

<a name="frame-capacity"></a>

### 帧容量

32 B 时，最大同 SF 分组的预留按 $\tau_{\mathrm{used}}$ 的各项拆分如下，单位为秒。签名网关控制包括信标、
Grant 和四个位图。最后一列包含全部保护间隔、处理时间预算和帧尾预留。

| DATA SF | 每帧客户端数 | 预留 | 签名网关控制 | Request | 首次 DATA | 重传 DATA | 保护、处理与帧尾预留 |
|---|---:|---:|---:|---:|---:|---:|---:|
| SF7 | 3 | 13.648 | 3.713 | 1.232 | 0.431 | 1.293 | 6.980 |
| SF8 | 2 | 12.664 | 3.611 | 0.821 | 0.513 | 1.539 | 6.180 |
| SF9 | 2 | 14.225 | 3.611 | 0.821 | 0.903 | 2.710 | 6.180 |
| SF10 | 1 | 12.994 | 3.426 | 0.739 | 0.862 | 2.587 | 5.380 |

首次 DATA 仅占各预留的 3–7%。第四个 SF7 客户端需要 15.597 秒。分组大小主要由保护间隔和处理时间
预算决定，而非载荷长度，因此[研究计划](PROGRESS.md#extended-client-capacity)中待测的签名、验签和
射频切换时间决定分组可扩大到多少。这些数值由公开的各项公式计算得出。[模型](../../tools/model_multiclient.py)
和主机测试得到与固件相同的预留时间。

BW125 下 SF10 每个符号 8.192 ms，无需低速率优化。最长的 DATA 报文为 SF10 下 112 B，用时
1.108 s，在 2 s 驱动时限内。SF11 和 SF12 需要低速率优化，不在固件的 DATA SF 范围内；`include/lora_airtime.h`
中的空口时间计算覆盖它们及 SX1262 的全部参数，且对调度物理层而言 `airAtSf` 等于上述闭式公式。
[区域射频配置](RF_PROFILES.md#airtime-engine) Beacon、Request、
Grant 和 ACK 位图都用 SF9 发送。DATA 时隙双方切换到授权 SF，反馈时返回 SF9。控制接收中断后，
客户端等待新的有效信标和 Grant。提高 DATA SF 只延伸 DATA 链路。
[RadioLib SF 范围](https://github.com/jgromes/RadioLib/blob/7.8.1/src/modules/SX126x/SX126x_config.cpp) ·
[RadioLib 低速率优化选择](https://github.com/jgromes/RadioLib/blob/7.8.1/src/modules/SX126x/SX126x_commands.cpp)

**接入规则。** 在有占空比限制的区域配置下，只有预算容得下分组的 Beacon、Grant 和四个位图时网关才开始一帧；只有预算容得下
Request 和四次 DATA 尝试时客户端才发送 Request。在每小时 1 % 的 `ID_920_923` 下，三个 SF7 客户端的一帧需要 3.713 秒网关发射，
因此帧率由预算决定，而不是由 15 秒超帧决定。[调度可行性](RF_PROFILES.md#schedule-feasibility)

<a name="rotating-schedule"></a>

## 轮换调度

![一台网关按空口预算轮换分组，每帧服务一组](../research/figures/rotation.svg)

网关凭据记录列出登记表：最多 128 个客户端密钥，对应依次可用的 ID，跳过网关 ID。网关为 1 且登记满
128 个时，客户端 ID 为 2–129。每帧只广播当前名单，为选中的每个客户端分别安排 Request 和 DATA。
网络 ID、网关启动 ID 和帧 ID 联合标识当前组。接收新的信标后，旧授权失效。

[选择器](../../src/common/protocol/multiclient_protocol.cpp)取能满足时限的最长连续名单，按载荷上限和期望、
预留两者中更高的 DATA SF 计算。预算包含信标、Request、Grant、首轮 DATA、最长的合格重试时隙、
反馈和保护时间。放不下的节点排在下一组首位。构建时检查单个客户端以最大载荷和 SF10 也能独占一帧，
因此任何登记位置都不会使轮换停止。每轮到达表尾后从头开始。
仅当网关在规定窗口内完成信标发送时游标才前移，因此错过发射窗口的信标会让同一组在下一帧仍排在首位（ERR-120）。未入组或漏收信标的客户端保留待发送样本，下次收到包含自身 ID 的信标时可请求发送。锁定前，`LATEST_VALUE` 可用新样本替换旧样本。保留历史需使用有序队列，跨重启还需持久存储。

该轮换为出厂规则。自调度修订版 4 起，信标可以列出任意一组按 ID 递增排列的已登记客户端，不再限于连续名单，
客户端接受这样的分组（ADR-075）。编译选项 `ADAPTIVE_LORA_SCHEDULER=1` 选择[新鲜度规则](../research/FRESHNESS_SCHEDULING.md)：
网关按信息年龄的期望降幅对登记位置排序，需求从哪些轮询带来 Request、哪些 Request 以 DATA 结束中学习，
并在分组仍通过同一帧预留时依次加入。等待达到当前轮换帧数两倍的位置优先，等待最久者排在最前。同一网关会话内，取区间内最大轮换帧数 W，N 个登记位置的轮询间隔上限为 2 × W + N − 1 次。只计网关按时完成信标发送的轮次。此上限仅适用于入组机会，占空比等待、漏收和 ACK 丢失仍可能延迟交付。分组选择的复杂度为 O(N log N + N·G²)（G ≤ 8），每个位置保存 32 字节历史。
ADR 状态按
客户端 ID 索引。只有列出该位置的信标在网关的发送完成窗口内完成时，才计入该位置的空闲时间、试用期限和 SF10 Request 保持期。
网关在开启本轮 Request 时隙之前处理试用到期。网关重启会清空这些易失状态。

| 登记节点数 | 全部 SF7 | 全部 SF8 | 全部 SF9 | 全部 SF10 | 依次混合 SF7–SF10 |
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

计算采用 32 B 载荷与连续调度。每个登记位置都会轮到，缺席的客户端也会延长一轮。成功交付还需双向
SF9 控制以及成功的 DATA 时隙。SF10 DATA 无法扩大 SF9 控制链路的覆盖。[模型结果](PROGRESS.md#secure-rotation-experiment)
给出共享干扰下的交付间隔。

<a name="adaptation-and-recovery"></a>

## 自适应与恢复

下图说明默认的 SF 策略及三种 ADR 规则。

<img src="../research/figures/adaptive-algorithm-adr.png" alt="Gateway SF 策略，包括会话恢复、近期丢包窗口、降档失败回退和确认。" width="480">

[符号与算子](#algorithm-notation)

[算法 1（网关调度）](../../README.zh-CN.md#algorithm-1-gateway-scheduling)
说明网关如何选择并服务分组。[算法 2（客户端交付）](../../README.zh-CN.md#algorithm-2-client-delivery)
展示客户端如何按匹配的 Grant 和反馈发送数据。两份算法中，$\phi$ 为帧 ID，
$\phi_{\mathrm{ack}}$ 为同一网关会话中最后收到 ACK 的帧，$\Gamma$ 为有效
Grant。$\Omega$ 为当前名单，$\nu_\iota$ 为客户端 $\iota$ 已获调度机会的计数，
$\iota_0$ 为名单中的首个位置。$\kappa_\iota$ 为 Request 挑战值。第 $\vartheta=0$ 轮为首传。
$\Theta_\vartheta$ 是本轮有权发送的 Client 集合，$\Xi$ 累计记录已接受的 Client，
$\Pi_\vartheta$ 从已获授权但 DATA 仍未到达的 Client 中选出最多 $\varkappa$ 个。
$\epsilon_\vartheta$ 表示本地 Client 有权发送。位图缺失或无效时，两集合为空。
只有已获授权但 DATA 未到达时才安排重试。应用拒收的报文不进入重试集合。
网关接收 DATA 时检查帧、会话、载荷长度、时序和 CCM 标签。

设当前时刻为 $\tau$，计划发射时刻为 $\tau_{\iota,\vartheta}$，预计完成时刻为
$\widehat{\tau}$，实际接收完成时刻为 $\tau_{\mathrm{rx}}$。发送和接收窗口以及
SNR 更新公式如下。

```math
\begin{aligned}
0 &\le \tau-\tau_{\iota,\vartheta}<\delta_{\mathrm{tx}},\\
-\delta_{\mathrm{rx}} &\le \tau_{\mathrm{rx}}-\widehat{\tau}<\delta_{\mathrm{rx}},\\
\overline{\upsilon}_\iota^{\mathrm{next}}
   &=(1-\omega)\overline{\upsilon}_\iota+\omega\upsilon_\iota.
\end{aligned}
```

$\delta_{\mathrm{tx}}$ 和 $\delta_{\mathrm{rx}}$ 见[时序预算](#schedule-timing)，$\omega=1/4$。
当前 SF 首次有效的首传 SNR 样本 $\upsilon_\iota$ 用于初始化滤波。尝试降低 SF 时，可以保留较高
SF 所需的时隙，以便回退。

下表列出 SF 策略的计数参数。计数以该客户端自己的调度机会为单位，轮换时一次机会即登记表的一轮。
ACK 回执归属于当前 Gateway 会话。

| 符号 | 含义 | 当前值 |
|---|---|---:|
| $\nu_{\mathrm{obs}}$、$\nu_{\mathrm{up}}$ | 有效记录窗口长度和申请升档所需的首传失败次数 | 3、2 |
| $\nu_{\mathrm{idle}}$ | 距上一个有效 Request 的机会数，达到时释放较高 SF 额度。网关未能发出的 Grant 不计入。 | 4 |
| $\nu_{\mathrm{lock}}$、$\nu_{\mathrm{probe}}$ | 锁定或尝试降档所需的连续首传成功次数 | 3、6 |
| $\nu_{\mathrm{ack}}$、$\nu_{\mathrm{cool}}$ | 试用期限和恢复失败后的冷却期 | 6、6 |
| $\nu_{\mathrm{hold}}$ | 降档等待期要求的首传成功次数 | 8 |
| $\nu_{\mathrm{fresh}}$ | 会话首次交付前，Request 余量低于 $M_{\mathrm{down}}$ 或缺失时开始爬升所需的丢失次数（`freshMisses`） | 1 |

$\epsilon_\iota^{\mathrm{fail}}$ 表示首传失败，即使重传后来成功也计入。
$\alpha_\iota$ 表示最新 Request 回报了已记录交付的帧，并确认对应 SF。
$\nu_\iota^{\mathrm{first}}$ 为连续首传成功次数，包含当前有效记录。
$\phi_\iota^{\mathrm{req}}$ 和 $\phi_\iota^{\mathrm{del}}$ 是上次 Request 和交付帧，
$\sigma_\iota^{\mathrm{del}}$ 是该次交付所用 SF。
$\sigma_\iota^{\mathrm{want}}$、$\sigma_\iota^{\mathrm{res}}$、
$\sigma_\iota^{\mathrm{mem}}$ 和 $\sigma_\iota^{\mathrm{back}}$ 依次表示目标、预留、记忆及回退 SF。
$h_\iota$ 是回退后剩余等待次数，$\theta_{\sigma_\iota-1}$ 是交付窗口规则试用低一级 SF 的 SNR 门限。

设 $r_\sigma=x_{\mathrm{req}}+b_\sigma-\vartheta_\sigma$ 为本次 Request
换算到已分配 DATA SF $\sigma$ 的 SNR 余量。同 SF 重传成功时，或完全未收到
DATA 且有效的 Request 余量满足 $r_\sigma<M_{\mathrm{up}}$ 时，丢包指示 $e$ 为 1，
仅有首传窗观测时 $e$ 为 0。三种规则均在已分配 SF 上维护独立的窗口
$\boldsymbol{\chi}_\iota$。伪代码中 $q_\iota$ 表示首传接收窗有效，
$m_\iota=1$ 表示此时也没有收到 DATA。符合条件的 DATA 交付记零。缺席、应用拒收、首传窗未观测或存在本地故障的记录
不进入该窗口。

```math
\begin{aligned}
\boldsymbol{\xi}^{\mathrm{loss}}_\iota
  &\gets \mathrm{Tail}_{\nu_{\mathrm{obs}}}
  \bigl(\boldsymbol{\xi}^{\mathrm{loss}}_\iota\mathbin{\|}e\bigr),
  & e=1 &\;\land\; \sum_j\xi^{\mathrm{loss}}_{\iota,j}\ge\nu_{\mathrm{up}},\\
\boldsymbol{\chi}_\iota
  &\gets \mathrm{Tail}_{\nu_{\mathrm{obs}}}
  \bigl(\boldsymbol{\chi}_\iota\mathbin{\|}m_\iota\bigr),
  & m_\iota=1 &\;\land\; \sum_j\chi_{\iota,j}\ge\nu_{\mathrm{up}}.
\end{aligned}
```

第一行给出常规升档规则。常规规则保持原 SF 时，第二行也可申请升档。两种触发条件都进入
同一个限时试用流程。下一次 Grant 核对完整名单的空口预算。已获授权的候选 SF 若首传丢失
且最终仍未收到 DATA，则再升一级。有效 Request 的回执若匹配试用开始后在候选 SF 接收的 DATA，
处理 Request 时即确认试用，后续帧时序故障不影响该确认。预算不足、最高 SF 仍全丢或回执超时均会回退并释放额外预留。
失败后经过 $\nu_{\mathrm{cool}}$ 次机会可再次尝试。连续两次有效丢失后，从首次丢失算起第二次机会即获得
高一级 SF。窗口中间若有一次成功则再等一次机会。即使后来没有有效记录，回执期限仍有效。

连续三次首传成功且有同一 SF 的 ACK 回执后锁定，预算受限而分配较低 SF 时也适用。
锁定后记录已确认的 SF，并释放为回退保留的较高额度。锁定且等待期结束后，若连续六次首传成功且平滑 SNR
达到要求，可试用低一级（SF7 至少 −3.5 dB，SF8 至少 −6 dB，SF9 至少 −8.5 dB）。
试用期间首传失败即回退。若试用始于机会 $\nu_{\mathrm{probe}}$，在 $\nu_{\mathrm{ack}}$ 次机会后
的有效记录处理中仍无匹配回执，也会回退。即使期间记录缺失或被排除，未确认的试用也会在下一次机会开始时
结束。回退后需八次首传成功才再次考虑降档。

Client 只有在收到有效位图授权时才重传。Gateway 只有在下一轮开始前及时处理位图发送完成事件，
才打开重传时隙。保留四帧累计 ACK，允许补确认。Gateway 分别核对每个 Client 的首传窗口
是否已按授权 SF 开启 RX，以及窗口内是否发生本地无线故障。ACK 或重传时序异常，或其他
节点的接收故障，仍保留该节点已观测的首传丢失，用于限时搜索。时序异常仍不参与常规余量和稳定性判断。
Beacon 过期后 Client 停止按时隙发射，并返回控制 SF 搜索。准备 Grant 时距某个 Client
上次 Request 达四次机会，Gateway 释放其较高 SF 的预留。相同 boot ID 的 Client 返回时，
Gateway 按当前预算重新申请由 ACK 回执或后续锁定记住的 SF。如果最近收到的 DATA 使用了更高
SF，但仍没有 ACK 回执，也可按相同期限和预算试用该 SF。预算不足时可能分配较低 SF。
降档试用锁定前，保留此前的恢复 SF。Client boot ID 改变或 Gateway 启动新会话时清除该记录。
同步无线调用仍可能超出软件时序窗口。[LaTeX 源文件](../research/figures/adaptive-algorithm.tex) · [运行时代码](../../src/app/multiclient_link.cpp) · [已知时序风险](../en/ERROR_LOG.md)

**会话起始（ADR-060）。** 轮换时每次评估相隔一轮，因此策略缩短会话的首次爬升。若本组预算限制了试用的 Grant，
由于下一组按目标 SF 组建，试用保持该 SF、不进入冷却期，直到期限。会话首次交付之前，若 Request 余量低于 $M_{\mathrm{down}}$
或缺失，$\nu_{\mathrm{fresh}}$ 次有效丢失即开始爬升；由于更低的 SF 从未交付成功，Request 余量未确认的 SF10 丢失会让试用保持
到期限。余量充足时仍需 $\nu_{\mathrm{up}}$ 次丢失，单次随机丢包不会提高 SF。若 Request 只在网关为长期无请求位置开放的
SF10 请求时隙中到达，且该会话尚未交付，则直接开始 SF10 试用：其 SF9 Request 在两个轮次内都未到达，而 DATA 比 Request
更长。已在进行的爬升直接升到 SF10，并重新计算期限。否则这类客户端在首次交付前约需六个自身轮次，在满载 128 个客户端的
网络中超过 400 帧（ADR-078，ERR-117）。仅仅因为没有样本而沉默的客户端也会获得该时隙。SNR 与 SF 无关，因此若提升时隙中的
Request 的 SNR 比 SF9 下限高出下调余量（−12.5 + 4 = −8.5 dB），它在 SF9 时隙中同样能到达；这类会话保持原 SF（ADR-081，ERR-121）。
这些规则都不使用未标定的 Request 到 DATA 的 SNR 偏移来选择 SF。

**编译选项。** 三个可选标志用于对照实验：`ADAPTIVE_LORA_REQUEST_SF_START`、`ADAPTIVE_LORA_EARLY_DOWNSHIFT` 和
`ADAPTIVE_LORA_SF10_RETRY`。默认镜像均不启用。[编译选项](BUILD_OPTIONS.md)

<a name="loss-cause-aware-adr"></a>

### 按丢包情况调整

#### 卡尔曼估计器

[代码](../../src/app/adr_policy.cpp)跟踪 SNR 电平 $s$（dB）及其变化趋势 $\dot{s}$（dB／有效报告）。观测 $y_k$ 优先使用 SF9 Request 的 SNR。只有已接收 DATA 的 SNR 时，减去各 SF 暂定偏移 $b_\sigma$，统一到 Request 的观测尺度。

```math
\begin{aligned}
\boldsymbol{x}_k &= [s_k,\dot{s}_k]^{\mathsf T},
& F&=\begin{bmatrix}1&1\\0&1\end{bmatrix},
& H&=\begin{bmatrix}1&0\end{bmatrix},\\
Q&=\begin{bmatrix}q_s&0\\0&q_{\dot{s}}\end{bmatrix},
& R&=r,\\
\boldsymbol{x}_k^- &= F\boldsymbol{x}_{k-1},
& P_k^-&=FP_{k-1}F^{\mathsf T}+Q,\\
e_k&=y_k-H\boldsymbol{x}_k^-,
& \omega_k&=HP_k^-H^{\mathsf T}+R,\\
K_k&=P_k^-H^{\mathsf T}/\omega_k,
& \boldsymbol{x}_k&=\boldsymbol{x}_k^-+K_k e_k,\\
P_k&=(I-K_kH)P_k^-,
& \widehat{x}&=HF\boldsymbol{x}_k,\\
\sigma_x^2&=H(FP_kF^{\mathsf T}+Q)H^{\mathsf T},
& m_\sigma&=\widehat{x}+b_\sigma-\vartheta_\sigma-z\sigma_x .
\end{aligned}
```

$P$ 为状态协方差，$Q$ 为过程噪声，$R$ 为测量方差，$K_k$ 对新息 $e_k$ 加权。首个有限观测初始化电平、零趋势和对角协方差 $(r,p_{\dot s,0})$。某次有效报告没有有限的 SNR 时，采用先验 $\boldsymbol{x}_k^-,P_k^-$，跳过测量校正。缺席和排除的报告不推进滤波。实现将趋势方差与开方前的预测方差下限设为零。目前没有专门的异常值剔除。

滤波按有效报告预测下一步。活动组以外的节点不消耗滤波步数。重启或空闲重置会丢弃旧估计。参数尚未按实际秒数校准。若改用实际时间，需把 $F_{12}=\Delta t$ 改为秒，配套推导 $Q(\Delta t)$ 并用采集数据重新校准。裕量只用于可选的 ADR 策略，切换仍需通过时隙预算、试用和回执检查。默认继续使用交付窗口策略，可用 `ADAPTIVE_LORA_ADR_RULE` 选择规则。[编译选项](BUILD_OPTIONS.md)

`MARGIN_EWMA` 跟踪指数加权均值与方差。有效报告缺少有限 SNR 时保留估计值。

RSSI 描述接收包的强度。RSSI 低但交付正常时可继续使用当前 SF；RSSI 高也可能同时出现
低 SNR 和丢包。固件记录 RSSI、SNR 与交付结果供诊断，单个 RSSI 读数无法触发试用。

余量估计优先使用已验证的 SF9 Request SNR，缺失时使用已接受的 DATA SNR。
[AdrParams](../../src/app/adr_policy.h) 中每个 SF 的偏移量定义为 DATA SNR 减去 Request SNR，
初值为零。估计器使用统一的 Request SNR 尺度，切换 SF 时保留状态，更换会话或离线状态到期后重新估计。
同时保存两种 SNR 以便后续标定偏移。

| 参数 | 初始实验设置 |
|---|---|
| SF7/8/9/10 的暂定 SNR 门限 $\vartheta_\sigma$ | −7.5 / −10 / −12.5 / −15 dB。后续用各 SF 实测的 50% 交付门限替换。 |
| 余量 $m_\sigma=\widehat{x}+b_\sigma-\vartheta_\sigma-z\sigma_x$ | $\widehat{x}$ 为预测 SNR，$b_\sigma$ 为偏移，$\sigma_x$ 为预测标准差，$z=1$ |
| 丢包分数 $S\gets\rho S+w$ | $\rho=0.75$。符合条件的全丢加 1.0，同 SF 重传成功加 0.4，$e=0$ 时加 0。 |
| 根据余量提高 DATA SF | 要求 $e=1$、$S\geq S_{\mathrm{up}}=1.5$，且 $m_\sigma<M_{\mathrm{up}}=0$ dB。限时搜索使用独立的丢失窗口。 |
| 试用较低 DATA SF | 延续锁定和回执规则，连续六次首传成功且 $m_{\sigma-1}\geq4$ dB。保留回退、等待和回执超时处理。 |
| 估计器 | EWMA 权重为 0.25。Kalman 的水平和趋势过程方差为 0.16 和 0.01，测量方差为 1.0，初始趋势方差为 0.25。每条有效记录为一个时间步。 |

Gateway 的 `V3_LINK_SAMPLE` 包含 `node_id`、`class`、`snr_req`、`snr_data`、`level`、`slope`、
`sigma`、`margin`、`score`、`decision`、`rule` 和 `params_version`。余量对应已分配的 SF，升档分数在
清空前记录，缺失值为 `N/A`。`LOST_ALL` 表示已分配机会均未成功交付。`params_version=6` 下，
`PRIMARY_MISS` 表示首传窗已观测且未收到 DATA，但整体时序无法支持全丢分类。`adr=loss_unconfirmed`
表示没有收到 DATA，且 Request 余量未满足条件。`step_up` 和 `recovery_probe` 开始试用，
`recovery_next` 请求下一候选 SF。`recovery_wait_ack` 表示已收到 DATA 并等待匹配回执，
`recovery_confirmed` 表示回执验证成功。`recovery_budget` 与 `recovery_failed` 表示回退。
`recovery_retry` 只在启用 `ADAPTIVE_LORA_SF10_RETRY` 时出现。`recovery_cooldown` 表示失败后的等待期。
`ADR_PROBE` 的 `result=expired` 表示试用在两次评估之间达到期限。`ABSENT` 表示在已监听的请求阶段
未收到有效 Request。`EXCLUDED` 对应本地时序问题或应用拒收。这两类均不更新估计器或分数。
另外两类为 `OK_FIRST` 和 `RESCUED_SAME_SF`。离线解析器兼容旧日志，并跳过时序无效、应用拒收和缺席记录。

所有升档仍需通过完整名单的空口预算检查。即使 Gateway 收到了 Request，Grant 丢失也会造成
所有 DATA 缺席。低余量可以支持升档判断，但不足以确定丢失原因。归因前应对照 Client 的发射日志。

从零开始，连续 $n$ 次相同权重的分数为 $S_n=w(1-\rho^n)/(1-\rho)$。按现有设置，
在余量条件也满足时，两次符合条件的全丢或连续十次重传成功即可达到 $S_{\mathrm{up}}$。
编译时检查 $S_{\mathrm{up}}(1-\rho)<w_{\mathrm{loss}}$，确保分数可以达到门限。
余量与权重仍须现场标定。[定种子模拟器](../../tools/adr_sim.py) 的 `--policy-snr-shift-db`
可单独调整策略门限，同时保持假定信道不变。

<a name="secure-wire-v7"></a>

## 安全空口 v7

空口 v7 保护无线传输报文。测试板在专用 `alora_nvs` 分区中以明文存储凭据。同一网络的所有板卡使用
同一代次的私有凭据，日常固件更新继续使用该代次。[烧录与配置](BENCH_RUNBOOK.md#provision-a-new-network)

标准固件在各已配置的客户端自动排入合成样本。仅应用载荷的构建等待应用提交或手工 `probe`，两者采用
相同的空口规则。已验签的 Beacon 提供时序参考。客户端有待发载荷且轮到本组时才申请时隙。上次已验证的
Grant 或位图的时间单独记录。

射频缓冲区上限为 237 B，内层仍使用 28 B 帧头和 96 B 总长限制。内层长度字段只计入安全尾部之前的报文体。

| 报文 | 完整空口字节数 | 保护方式 |
|---|---:|---|
| Beacon | $113+3n$ | P-256 签名和 128 位网关启动纪元 |
| Request | 69 | 128 位客户端挑战值和截断为 128 位的 HMAC-SHA-256 |
| Grant | $93+18n$ | P-256 签名，每个名单位置包含 96 位挑战回显 |
| DATA | $48+\lambda$ | AES-128-CCM 和 128 位标签 |
| ACK 位图 | $95+4n$ | P-256 签名 |

$n$ 为名单节点数，$\lambda$ 为应用载荷字节数。$n=8$ 时 Grant 的编码上限为 237 B。32 B 配置按空口预算选取更小的分组。ACK 表示接收回调接受报文，数据库持久化需要独立确认。

网关在记录 Request 前验证逐客户端 MAC。客户端用预置网关公钥验证控制帧。签名覆盖可见路由帧头、类型、调度、帧编号、发送方启动 ID 与载荷，并绑定凭据代次和完整网关纪元。被攻破的客户端可以冒充自身，但无法签署网关报文或冒充其他客户端。

客户端验签后将新纪元的 Beacon 作为待确认调度。每次发送 Request 前生成 128 位挑战值。只有及时收到匹配帧、客户端启动 ID、请求载荷大小并回显 96 位挑战的有效 Grant 才确认新纪元并发送 DATA，此前会保留已确认的交付状态。当前会话或已确认会话的 Beacon 必须落在该会话的[格点](#airtime-and-slot-budget)上，因此事后重放的录制信标最多使客户端时隙表偏移新鲜度界限（ERR-103）。当前会话失去信号后，其他会话的录制信标仍可能引发 Request；对未确认会话的 Request 按 1 至 16 个周期退避（ERR-105）。录制的 Grant 缺少本次挑战回显。收到匹配的 Grant 后，客户端验证当前会话、帧和轮次的反馈。本地未能启动发射时，可通过已签名的重试授权恢复。确认交付仍需要客户端已启动 DATA 发射。同一事务中的重复认证 DATA 最多调用一次应用回调。

启用无线前，用 ESP32-S3 启动熵源为 Mbed TLS CTR-DRBG 播种；若种子中某字节连续重复九次，或某个值占据一半长度，射频保持关闭（ADR-073）。网关签名使用确定性 ECDSA（RFC 6979）。网关每次启动或帧计数回绕时生成新的 128 位纪元和下一个会话号，会话号在首个信标之前保存到 `alora_ses`，并作为网关启动 ID 发送。客户端保存其确认过的最高会话号，在任一方复位后仍拒收较早会话的信标（ADR-071）。HKDF-SHA-256 用凭据代次派生请求 MAC 密钥，用凭据代次、网关纪元和完整挑战值派生 DATA 密钥，两种用途的标签不同。DATA 的内层帧头作为认证附加数据。13 字节 nonce 使用帧头第 12–23 字节及 v7 域字节。新帧改变 nonce，新握手在熵源和 HKDF 正常的条件下产生新密钥。重传复用缓存的密文和标签，报文收发无需写入闪存更新计数器。

管理员离线导入凭据。运行时不写入或修复持久凭据。角色记录和密钥记录位于专用 `alora_nvs` 分区的 `alora_v7cfg` 和 `alora_sec` 命名空间，会话顺序位于 `alora_ses`。Arduino 内核启动时只初始化并可能格式化默认 `nvs` 分区，因此该分区的故障不会擦除凭据（ERR-023、ADR-057）。记录缺失、读取故障、配置不一致或熵源失败时，射频保持关闭。恢复有效旧凭据后通过新握手更新会话密钥，但完整闪存回退可能恢复已撤销的信任材料，因此恢复后应给所有活动板重新分配凭据及代次。Secure Boot、闪存／NVS 加密及回退控制均未启用，仍需单独验收（[威胁模型](../en/THREAT_MODEL.md#esp32-s3-platform-security)）。射频干扰、流量元数据和网关被攻破属于剩余风险。

<a name="algorithm-notation"></a>

## 协议伪代码符号

| 算法 | 符号 | 含义 |
|---|---|---|
| 2 | $\iota,\beta,\Delta,\upsilon_\iota$ | 客户端位置、已验证的 Beacon、待发载荷和名单载荷上限。 |
| 2 | $\Phi_{\rm beacon},\Delta_{\rm head}$ | 验证 Beacon 签名、时序和会话下限，并读取端口上的待发载荷。 |
| 2 | $\Phi_{\rm turn},\Phi_{\rm air}$ | 确认该 Beacon 允许本客户端发起 Request，且有待发数据、未处于退避期。为 Request 和 DATA 预留最坏空口时间。 |
| 2 | $\Gamma,\Gamma_{\rm rx}$ | 发送经认证的 Request。仅接收会话、帧号、客户端启动标识、长度、挑战值与时序均匹配的签名 Grant。确认会话并尝试保存提高后的下限。$\Gamma=\bot$ 表示没有匹配的 Grant。 |
| 2 | $\vartheta,\varrho,\Pi_{-1},\Phi_{\rm tx}$ | 轮次编号、最后一轮（3）、首传时隙许可及有条件发射。后续传输需要签名重试授权和有效时隙；重试复用已密封的 DATA。 |
| 2 | $\varphi_\vartheta,\epsilon$ | 本轮是否发起 DATA 发射及本次交换是否已发起过 DATA 发射。 |
| 2 | $\Pi_{\rm rx},\Xi_\vartheta,\Pi_\vartheta,\chi_\vartheta$ | 验证签名、会话、帧号、轮次、时序及位图字段，返回已确认位置、重试位置和有效标志。无有效反馈时返回两个空集和假标志。 |
| 2 | $\bot,\Phi_{\rm N},\Phi_{\rm A},\Phi_{\rm M},\Phi_{\rm U}$ | 待发且尚无最终结果，以及 `NOT_ADMITTED`、`ACCEPTED`、`MISSING` 和 `UNKNOWN`。内置记录模式下，`ACCEPTED` 后才尝试持久删除队首；删除失败时保留队首。 |
| 3 | $\Sigma,\Sigma',\varsigma_\iota$ | 当前及更新后的 ADR 状态、该客户端已提交的轮询机会计数。 |
| 3 | $\Sigma_{\rm exp},\Sigma_{\rm receipt},\varrho_\iota$ | 名单提交时检查试探是否到期。处理 Request 时应用本会话已接收 DATA 对应的回执，必要时从空闲状态恢复。$\varrho_\iota$ 指当前 Request 的上下文。 |
| 3 | $\zeta_\iota,\Phi_{\rm R},\sigma_\iota$ | 时隙观测、应用拒收及获准的 DATA SF。$\bot$ 表示缺席或排除的观测。 |
| 3 | $\Sigma_{\rm review},\xi_\iota$ | 按已选 ADR 规则评估有效观测，返回更新后的状态及动作，包括保持、试探和回退。[ADR 规则](#adaptation-and-recovery) |

<a name="integration-prompt"></a>
<a name="integration"></a>

出厂镜像默认使用内置持久客户端队列及网关 `RecordSink`。记录模式在现有
v7 帧头中使用经认证的配置版本 `0x0100`。传统模式使用零，双方仅接受与本机配置一致的值。
帧头长度、调度版本、射频参数和重试时隙保持不变。若网关公布的载荷上限较小，
出厂持久队列继续保留队首，等待之后的兼容轮次，不按固定尝试次数过期。
[交付模式](CONFIGURATION.md#delivery-mode)

## 集成

在受支持的 Heltec 板卡上使用 `Esp32Firmware`，在同一协作循环中调用
`setup()` 和 `loop()`。采集、载荷编码和数据保存由应用负责。固定
Adaptive-LoRa 的提交版本，保留构建选项、依赖版本、链接设置和分区表。
移植到其他板卡时，需要重新验证射频和闪存。
[ESP32 适配器](../../src/app/esp32_firmware.h) · [构建选项](BUILD_OPTIONS.md)

1. 将客户端负载配置为 `application`，由应用提供样本。两端的空口版本、
   调度版本、交付模式和网络配置必须匹配。有效的空白 `alora_fifo`
   分区默认启用记录交付。记录头占 6 B，32 B 上限可容纳 26 B 应用数据。
   选定载荷前，应核查上报周期、SF 分布、占空比和最差客户端的交付间隔。
   [配置](CONFIGURATION.md#delivery-mode) · [容量模型](../../tools/model_multiclient.py)
2. 二进制载荷应明确版本、字节序、单位、采样时间和稳定的测量标识。
   采样任务通过应用自己的同步缓冲区交接数据，再由固件循环调用
   `Esp32Firmware::submitPayload`。内置 FIFO 最多保存八条记录，每轮只交付
   队首。错过轮询或等待空口预算时，样本继续排队。
   [载荷接口](../../src/app/payload_port.h)
3. 在网关调用 `setup()` 前挂接 `RecordSink`。默认接收端只接收诊断元数据。
   应用要保存实测数据，应在回调有效期内复制字节。[交付语义](#delivery-semantics)
4. 先在主机验证提交成功后 ACK 丢失、存储拒收或变慢、队列满及两端分别和共同
   重启。检查 FIFO 顺序，每个测量标识只保存一次。B11 在目标板上测量回调
   和闪存耗时。在目标项目交接中记录提交版本、构建选项、交付模式、载荷格式
   和时隙预算。[代理交接](../agents/INTEGRATION_PROMPT.md)

| 提交结果 | 应用处理 |
|---|---|
| `QUEUED` | 字节已复制，内置持久 FIFO 已确认本地提交。远端接收需单独跟踪。 |
| `BUSY` | 保留样本并在后续循环重试。可能是传统待发槽被占用、等待安全写入窗口或正在切换模式。 |
| `QUEUE_FULL` | 在上游保留新样本或执行明确的丢弃策略。持久 FIFO 保留旧记录。 |
| `STORE_FAILED` | 报告存储故障，使用同一测量标识处理不确定的提交结果。 |
| `TOO_LARGE` / `INVALID_BYTES` | 修正编码长度或缓冲区。 |
| `INACTIVE` | 检查角色、配置和待重启状态。无线电故障时，有效的内置 FIFO 仍可保存数据。 |

`payloadResult()` 是最近一次链路结果，不是逐条 FIFO 提交的回执。
`NOT_ADMITTED` 表示客户端已进入名单但样本超过该轮通告的载荷上限。

<a name="delivery-semantics"></a>

### 交付语义

固件分别报告四个阶段：射频接收（`rx_packets`）、认证接收（`authenticated`）、应用接收（`app_accepted`）和持久保存（`app_persisted`）。网关应用可以通过 `PayloadPort::Sink` 应答，返回 `REFUSED`、`ACCEPTED`、`PERSISTED` 或 `DUPLICATE`。布尔型 `Receiver` 仍然可用：`true` 等于 `ACCEPTED`，`false` 等于 `REFUSED`。`ACCEPTED`、`PERSISTED` 和 `DUPLICATE` 会置位 ACK，因此客户端的 `ACCEPTED` 表示网关应用已接收样本。只有应用能报告 `PERSISTED`，且只有网关可见：v7 空口不把持久化结果传回客户端。若应用要求 ACK 等同于持久保存，则对未能保存的数据返回拒收。回调在 DATA 时隙内运行，链路把最长耗时记为 `worst_sink_us`；存储若需在回调外提交，先复制到有界缓冲区，提交前返回 `REFUSED`，确认提交后对重发返回 `DUPLICATE`。仅入缓冲区就返回 `ACCEPTED` 的数据可能在网关重启时丢失。字节只在回调期间有效。[运行](OPERATIONS.md)

链路为每个客户端保留一个样本，并在一帧内发送。帧内重试需收到授权该重试槽的认证反馈。传统模式由应用处理未确认结果；出厂记录模式会在后续轮次重送同一队首，直至收到 ACK。从宣告其长度的 Request 发出起到该轮结束，样本处于锁定状态；在此之前，交出该样本的队列可通过 `PayloadPort::replace` 换入更新的值（ERR-109）。同一帧内，网关已收到的 DATA 重传计为重复，不再交付。

### 有界队列与重复过滤

`PayloadQueue`（`src/app/payload_queue.h`）是位于链路之前的可选有界队列。启动时拒绝未知的队列策略或溢出规则。恢复时若存在重复的（流标识，序号），队列保持停用，存储内容不变。提交前应检查 `begin()` 的返回值。应用选择策略：

| 策略 | 用途 | 队列满时 |
|---|---|---|
| `LATEST_VALUE` | 只关心最新值的遥测 | 新值替换等待中的值（`superseded`）；在 Request 锁定前，也替换链路中的值（ERR-109） |
| `ORDERED` | 按顺序发送历史样本 | `REJECT_NEW` 返回 `QUEUE_FULL`；`DROP_OLDEST` 删除链路未持有的最老样本（`evicted`） |
| `STORE_AND_FORWARD` | 必须跨客户端重启保留的样本 | 返回 `QUEUE_FULL`；重试期间队首记录保留在应用的 `RecordStore` 中 |

`RecordStore::load` 按 FIFO 顺序复制缓冲区能容纳的记录，可返回复制条数或总积压量。启动时多读取一个记录位置，两种适配器均能检测超限。若积压量超过配置容量，初始化失败并保留所有记录。先恢复原容量并排空队列，再缩减容量。

`submit` 立即复制字节，调用者可以马上复用缓冲区。每个样本只经由一个计数器离开队列：`delivered`、`superseded`、`evicted`、达到尝试上限的 `expired` 或 `not_admitted`。存储失败返回 `STORE_FAILED` 或计入 `store_errors`。队列从不写 NVS。出厂运行时拥有内部闪存 `RecordStore`；不使用该内置后端的自定义运行时可在启动前通过 `FirmwareRuntime::attachQueue` 挂接已初始化的自定义队列，其存储必须按 FIFO 顺序原子提交。向出厂 `Esp32Firmware` 再挂接第二个客户端队列会与内置配置冲突。

删除持久队首失败时，队列保留该记录并暂停提交后续记录。每帧周期最多重试一次删除，成功后才增加最终结果计数。
存储调用失败时必须保持 FIFO 原状，并在协作循环内按有界时间返回。若删除前断电，启动后可能重发同一标识的记录（ERR-147）。

启用 `recordHeader` 后，队列在每个样本前加 6 字节：客户端每次启动时选定的 32 位流 ID 和会回绕的 16 位序号。它们位于加密的 DATA 载荷内，v7 空口格式不变。网关上的 `RecordSink` 去掉记录头，把每条新记录连同流 ID 和序号交给应用一次；重复记录返回 `DUPLICATE`，不再交付。其 `RecordFilter` 在内存中为每个客户端保留两个流，每个流有 32 个序号的窗口。序号在同一流内每 65,536 个值回绕。应用持久去重应以配置网络、客户端 ID 和应用测量标识为键。即使应用在重启后重新提交，也应保留测量标识和采样时间。

借助 AI 编程代理规划集成时，可从[集成提示词](../agents/INTEGRATION_PROMPT.md)开始。

## 板卡参考

Heltec V3.4 使用 ESP32-S3、SX1262 和 CP2102 UART0，以 V3.2 原理图为电气核对参考。
GPIO 8–14 依次为 NSS、SCK、MOSI、MISO、复位、BUSY 和 DIO1。DIO2 控制射频开关，
DIO3 给 1.8 V TCXO 供电。显示连接 SDA 17、SCL 18、复位 21 和低电平启用的 Vext 36。
部署配置文件在板卡的 902–928 MHz 频段和 −9 至 22 dBm 范围内设定频率和发射功率，并指定进一步约束两者的区域射频配置；
没有区域配置时固件不发射。PA 过流限制为 140 mA。走测前核实实板性能和射频版本。[区域射频配置](RF_PROFILES.md)
[板卡配置](../../include/board_profile.h) ·
[Heltec 原理图](https://s.heltec.cn/download/WiFi_LoRa_32_V3/WiFi_LoRa_32_V3.2_Schematic_Diagram.pdf)
