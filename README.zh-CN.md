# Adaptive-LoRa

*Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway*

[English](README.md) · [研究报告（英文）](docs/research/README.md) · [安装与现场测试](docs/zh-CN/BENCH_RUNBOOK.md)

Adaptive-LoRa 是一套研究用固件：在一个 LoRa 网络中，由一台网关收集最多 128 块传感器板卡（称为客户端）的读数。网关与客户端是同一种 ESP32-S3 板卡，只有单个半双工收发器，同一时刻只能发送或接收，也只能工作在一个信道和一个扩频因子（SF）上。另一种方案是多通道集中器，它能同时接收多个信道和多个 SF。本项目研究的是，用调度把报文错开之后，一个普通收发器能做到什么程度，尤其是在报文丢失、链路较弱、设备重启时，读数能否保持新鲜。

> **状态：研究原型。** 所有结果均来自计算、模型和主机测试。主机测试是指固件在 PC 上运行，射频由软件模拟。
> 没有板卡运行过当前固件。通信距离、射频时序、能耗和空口交付均未测量（NOT MEASURED）。

设计借鉴了面向信息年龄的 Max-Weight 调度（[Kadota 等，2018](https://doi.org/10.1109/TNET.2018.2873606)）、它在随机到达下的扩展（[Kadota 和 Modiano，2021](https://doi.org/10.1109/TMC.2019.2959774)），以及考虑硬件约束的 LoRa 调度（[LoRaHART](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)）。

## 工作原理

两个客户端同时发送时，两个报文都可能丢失。因此网关给每个客户端分配一小段专用的发送时间，称为*时隙*，这就是时分多址（TDMA）。时间划分为 7.5 s 的帧，空口上只有两种报文。

![一台单射频网关、最多 128 个客户端和两种报文](docs/research/figures/adaptive-architecture.svg)

网关以 SF9 发送经过签名的 *Beacon*，其中列出接下来可以发送的客户端、各自的时隙和 SF。SF 越高，能接收的信号越弱，但占用信道的时间也越长。同一个 Beacon 还携带对上一个 Beacon 之后收到的 DATA 的确认。被列出的客户端在自己的时隙内用一个加密的 DATA 报文应答，报文携带一条读数，并说明下一条读数何时就绪。

一个 Beacon 覆盖的时间称为*跨度*，长度为 2 至 32 帧，即 15 至 240 s。许多地区只允许射频在很小的时间比例内发射，例如 1 %，而 Beacon 是网关发送的开销最大的报文。跨度长可以节省空口时间，但确认会推迟，对变化的反应也会变慢。所以网关在每次发送 Beacon 之前，先寻找一个较短的跨度，要求空口时间负担得起，并且能服务所有已知到期的读数。如果找不到，就在时隙数量与距下一个 Beacon 的时间之间权衡。

![按比例绘制的空口 v11 跨度和帧](docs/research/figures/adaptive-frame.svg)

每帧末尾向没有时隙的客户端开放，例如刚启动的客户端或上报时刻随机的客户端。在默认的自适应模式下，如果跨度已经结束，且客户端超过 8 min 没有收到 Beacon，还可以使用 SF10 的*救援时隙*。使用期限为最后一个 Beacon 之后 40 min，客户端已测得时钟偏差时最长 4 h。救援时隙每 3 帧出现一次，沉默的客户端较多时每帧出现一次，客户端以最后收到的 Beacon 所说明的为准。这一说明是当前报文格式（空口 v11）引入的。如果许多客户端每分钟都要上报，逐个列出时隙的表放不下，Beacon 就用一个比特表示一个客户端，所有板卡再由这份名单算出相同的时隙。

默认情况下，客户端在闪存中最多保存八条读数，每条都保留到得到确认为止。新读数优先发送，但已存储的读数会定期轮到发送机会，不会一直被搁置。只需要最新值的应用可以使用容量为一条的队列（[`LATEST_VALUE`](docs/zh-CN/SCHEDULED_LINK.md#bounded-queue-and-duplicate-filter)），这样不会把时隙花在旧读数上。

报文、时隙时间，以及[救援](docs/zh-CN/SCHEDULED_LINK.md#rescue-slot)和重复尝试的确切条件，见[协议](docs/zh-CN/SCHEDULED_LINK.md)。各项规则的推导和四个算法见[报告（英文）](docs/research/README.md#5-adaptive-schedule)。

## 新意所在

本设计的每个组成部分单独来看都是已知的。已有的工作包括：根据上报需求为每一轮计算调度周期（[Low-Power Wireless Bus，2012](https://doi.org/10.1145/2426656.2426658)）、用单个 LoRa 射频实现 TDMA（[Ngo 等，2026](https://doi.org/10.3390/s26144381)）、用一次应答给出节点的全部时隙（[Haxhibeqiri 等，2019](https://doi.org/10.1109/JIOT.2018.2878942)）、重复的授权（[Jiang 等，2007](https://doi.org/10.1109/WICOM.2007.710)），以及一次确认一组报文（[LoRaHART，2025](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)）。本项目的贡献在于把它们结合到一个普通收发器上：网关根据剩余的空口时间和客户端已声明的读数，计算每个 Beacon 的跨度。我们没有找到这样做的 LoRa 网络，不过所做的是有针对性的检索，不是系统综述。[与最接近工作的比较（英文）](docs/research/README.md#what-is-new)

报告还推导了发射时间限制在时隙数量、等待时间和数据年龄上的代价。128 个客户端、载荷上限 32 B、限制为 1 % 时，客户端最多经过 31 个已发送的 Beacon 就会分到时隙，或在开放时隙中被网关收到。条件是在同一网关会话内，各跨度完整执行，并且搜索范围完整。这一上界不保证交付（`ANALYTICAL`，[全部条件（英文）](docs/research/README.md#bound-on-the-wait)）。

固件和模型编译同一份代码来计算报文长度、时隙表、SF 和空口时间。因此可以把真实网关的日志放到 PC 上回放，检查板卡选出的时隙。

<a name="main-result"></a>

## 结果

主要指标是数据的*年龄*：最新收到的读数自采集以来经过的时间，除以该客户端的上报周期。下表为空口 v11 的平均年龄除以另一设计的平均年龄，小于 1 表示空口 v11 的数据更新鲜。

参照设计之一是上一版格式，即空口 v10，另一个是*固定时隙表*：每个客户端有永久的时隙，没有确认，报文盲目重复发送。固定时隙表针对每个网络单独调优，并且事先知道链路和上报周期。本调度对所有网络只有一套设置，链路和周期都要自行学习。

受扰网络是 40 个模型场景，各有 32 至 128 个客户端。其中链路漂移、接收机需要更强的信号、干扰成串出现、额外丢失 Beacon，这些情况同时发生。稳定网络中没有这些扰动。“限制”指网关允许发射的时间比例。

| 参照设计 | 网络 | 年龄之比，95 % 区间 | 空口 v11 |
|---|---|---:|---|
| **存储八条读数（默认）** | | | |
| 空口 v10 | 受扰 | 0.397 [0.359, 0.444] | 更好 |
| 采用 v11 队列规则的空口 v10 | 受扰 | 0.640 [0.590, 0.701] | 更好 |
| 固定时隙表 | 受扰，限制为 1 % 或更宽 | 1.048 [0.984, 1.121] | 未显示差异 |
| 固定时隙表 | 受扰，限制低于 1 % | 1.768 [1.498, 2.111] | 更差 |
| 固定时隙表 | 全部受扰网络 | 1.397 [1.210, 1.632] | 更差 |
| **只保留最新读数** | | | |
| 空口 v10 | 受扰 | 0.665 [0.609, 0.730] | 更好 |
| 空口 v10 | 稳定 | 1.000 [1.000, 1.001] | 全部 21 个场景相差不超过 1 % |
| 固定时隙表 | 受扰，限制为 1 % 或更宽 | 0.937 [0.868, 1.009] | 未显示差异 |
| 固定时隙表 | 受扰，限制低于 1 % | 1.322 [1.199, 1.461] | 更差 |
| 固定时隙表 | 全部受扰网络 | 1.132 [1.028, 1.249] | 更差 |

各行均为仿真结果（`MODEL`）。40 个场景由 20 组网络参数构成，每组采用两种报文长度影响丢失率的假设。比值是配对运行的几何平均，运行中板卡不重启。存储八条读数的各行使用 24 个专为这次评判保留的随机种子。其余各行使用四个开发种子，证据较弱，其中按限制所作的划分是探索性的。[条件（英文）](docs/research/README.md#wire-v11-development-results) 所有各行中，规则都是在这 40 个场景上开发的，所以本表不能说明它在从未见过的网络中表现如何。

<!-- plan-9-result: replace the next paragraph with the result when the run is complete -->
> **针对未见过网络的研究（计划 9）正在运行。** 它在新的网络中把冻结的空口 v11 与固定时隙表和空口 v10 比较，场景和判定规则在运行前已经确定。

与空口 v10 相比，使用默认队列时，受扰网络中的数据年龄为其 0.397 倍，所产生读数的送达比例为其 1.053 [1.031, 1.078] 倍。v10 采用同样的队列规则后，两项改善都会缩小：年龄之比为 0.640，送达比例之比为 1.010 [0.996, 1.026]，未显示差异。改善也不均匀：限制为 1 % 或更宽时，数据最新鲜的那一半客户端，其数据年龄是空口 v10 中这一半的 1.126 [1.010, 1.301] 倍。两种设计各自排序，因此两边的一半可能是不同的客户端。

与固定时隙表相比，结果取决于发射时间限制。在限制低于 1 % 的模型场景中，网关每隔几分钟才能发送一个 Beacon，客户端漏收一个，就失去表中分配的时隙。固定时隙表不需要这样的报文，此时它的数据更新鲜，我们试过的各种空口 v11 规划方案都没有消除这一差距。限制为 1 % 或更宽时，区间包含 1，在这些场景中未显示差异。两者的队列作出的承诺也不同：固定时隙表在发送之后就可以丢弃读数，而本调度把读数保留到得到确认为止。

稳定网络中只用空口 v10 与固定时隙表作过比较。只保留最新读数时，空口 v11 在这些场景中与 v10 相差不超过 1 %。五分之一的客户端每 60 s 上报、其余每 900 s 上报时，v10 的数据年龄平均比固定时隙表低 3 至 9 %。这适用于 64 个客户端且所测限制为 1 % 或更宽，以及 128 个客户端且所测限制为 0.7 % 或更宽的场景。16 个客户端时固定时隙表更好，128 个客户端且限制为 0.5 % 或全部每分钟上报时也是如此。采样时刻随机时，以及限制较严且链路较弱，或 Beacon 丢失并伴有遮挡时，同样是固定时隙表更好（[全部场景（英文）](docs/research/README.md#where-the-result-ends)）。即使平均值对本调度有利，很旧的数据也可能在固定时隙表中更少见：在该研究的 123 个场景中，有 93 个场景里固定时隙表的数据超过两个上报周期的时间更短。

已存储读数的轮次是有代价的。与采用这条规则之前的空口 v11 相比，在同样的八条队列下，四个客户端、限制为 1 %、丢失 20 % 的 Beacon 时，数据年龄平均为 1.237 倍，最差为 1.448 倍。21 个稳定场景中平均为 1.064 倍，最差为 1.252 倍（`MODEL`，开发种子）。在运行这一版规则之前，已经为两个平均值设定了限值 1.03 和 1.01，规则都没有达到。没有轮次时，满队列中的旧读数一直等待，最新读数因此保持新鲜。

以前，如果上报周期太短，客户端的空口时间不允许在两个常规报文之间再发一个，中断造成的满队列就会一直排满。现在只要时隙表不拥挤，规划器就在空口时间允许的范围内，把这类客户端的时隙尽量排得紧凑。修复的测试采用单个客户端、1 % 的限制，SF7 时每 30 s 上报，或 SF9 时每 60 s 上报。中断 10 min 之后，分别从第 30 min 或第 60 min 起观察一小时。80 次运行中有 80 次，队列在每个 10 min 内都曾降到至多一条，此前 80 次中只有 25 次（`HOST_SM`）。上表的运行早于这项修复。修复在受扰网络中未显示平均年龄有变化，比值为 0.994 [0.985, 1.001]（`MODEL`）。

[全部结果和方法（英文）](docs/research/README.md#9-results) · [各项结论及其证据（英文）](docs/research/CLAIMS.md)

### 较早的格式

从空口 v9 起，一个 Beacon 可以覆盖多个帧。空口 v10 增加了名单和救援时隙，并减弱了对丢包的反应。在[每次只加一种扰动（英文）](docs/research/README.md#plan-7-results-on-the-development-grid)的研究中，123 个场景里 v10 有 73 个比固定时隙表新鲜，40 个更旧，10 个未定。[多种扰动同时出现（英文）](docs/research/README.md#joint-disturbances-plan-8)时它落后，年龄之比为 1.664 [1.469, 1.884]，空口 v11 就是为此而设计的（均为 `MODEL`）。

<a name="limits"></a>

## 已知限制

空口性能尚无任何实测证明。签名、加密和射频切换的时间预算是设计值，须由板卡验证。首先进行[两板测试](docs/zh-CN/BENCH_RUNBOOK.md)，然后是更多客户端的试验，最后是[工业现场试验（英文）](docs/research/README.md#11-from-the-model-to-an-industrial-trial)。

一些客户端会为其他客户端付出代价。在一个 SF 混合、限制为 1 %、Beacon 和 DATA 各丢失 10 % 的模型网络中有 96 个客户端，一半每 60 s 上报，另一半每 300 s 上报。采用上述修复后，后一半的数据年龄为修复前的 1.156 [1.088, 1.227] 倍，在新的种子上为 1.101 [1.059, 1.144] 倍（`MODEL`）。这个缺陷[尚未解决（英文）](docs/en/ERROR_LOG.md#err-293---neighbours-pay-for-the-drain-in-mixed-networks)。网络拥挤时，队列也可能一直排满。

恢复可能很慢。在 0.35 % 这样很严的限制下，个别客户端在故障或网关重启后可能沉默数小时（`HOST_SM`）。重启后的网关会监听仍在使用旧救援时隙的客户端，但只有一个这样的客户端时，如果救援时隙每帧出现，有 44.8 % 的重启没有听到任何报文，如果每 3 帧出现一次，则为 76.0 %（`HOST_SM`）。此时网关的 Beacon 与这些报文可能在一段时间内冲突。[运行限制](docs/zh-CN/OPERATIONS.md#limits-that-remain)

一台网关只服务一个信道。网关故障时网络停止，客户端按队列容量保留读数，直到网关恢复。队列已满时拒绝新读数。内置采样器把其中最新的一条留在 RAM 中，复位后丢失。

得到确认不等于已经存储。确认表示网关已经处理完这条读数：应用接受了它，早已收到过它，或者永久拒收。客户端随后删除自己的副本。暂时拒收不会得到确认，读数会再次发送。持久存储是应用的任务。[交付语义](docs/zh-CN/SCHEDULED_LINK.md#delivery-semantics)

客户端复位后发送第一个报文时，并没有证据表明它听到的网关当前在线（[威胁模型](docs/zh-CN/THREAT_MODEL.md)）。固件会拒绝无效的射频配置，但这不能证明某个现场合规。

研究采用 32 B 的载荷，其中读数为 26 B。客户端侦听消耗的能量未计入。

<a name="how-to-start"></a>

## 开始使用

空口测试需要两块 902–928 MHz 版本的 Heltec WiFi LoRa 32 V3.4 板卡、两根天线和两根 USB-C 数据线。详细步骤见[安装与现场测试](docs/zh-CN/BENCH_RUNBOOK.md)，概要如下：

1. 上电前接好天线，并确认现场允许的射频设置。
2. 安装 PlatformIO 和主机工具，构建 `heltec_wifi_lora_32_V3_secure` 并上传到两块板。
3. 使用同一代凭据，把一块板配置为网关，另一块配置为客户端。复位两块板，检查首批 DATA 报文是否送达并得到确认。

重复研究结果不需要板卡。下面最后一条命令由运行记录输出空口 v10 研究的表格，需要 Python 3.10 或更新版本，不需要其他软件包：

```sh
git clone https://github.com/gedxxe/Adaptive-LoRa.git
cd Adaptive-LoRa
python -m tools.v10_tables
```

其他结果（包括空口 v11）的命令见[重复实验的说明（英文）](docs/research/EXPERIMENTS.md)。

<a name="mode-comparison"></a>

### 两种模式

固件有两种模式，报文格式和安全机制相同。自适应模式（Adaptive Mode）即上文所述，是默认构建。轮换模式（Rotation Mode，`heltec_rotation`）按登记表的顺序给每个客户端一个时隙，不使用声明的读数时间、名单和救援时隙，在板卡测试中作为比较的基线。[两种模式的规则](docs/zh-CN/SCHEDULED_LINK.md#slot-selection)

![八个客户端在轮换模式与自适应模式下的时隙表示例](docs/research/figures/adaptive-slots.svg)

## 延伸阅读

| 页面 | 内容 |
|---|---|
| [研究报告（英文）](docs/research/README.md) | 设计、证明、实验、结果和有效性威胁 |
| [协议](docs/zh-CN/SCHEDULED_LINK.md) | 报文、时隙时间、时隙选择、交付 |
| [配置](docs/zh-CN/CONFIGURATION.md)和[射频配置](docs/zh-CN/RF_PROFILES.md) | 设置、构建选项、地区限值 |
| [运行](docs/zh-CN/OPERATIONS.md) | 状态行、故障、[更换板卡](docs/zh-CN/OPERATIONS.md#replace-a-defective-client-board)、连接应用 |
| [测试状态（英文）](docs/en/ASSURANCE.md) | 哪些已经测试，哪些没有 |
| [AGENTS.md（英文）](AGENTS.md) | 贡献者和 AI 代理的规则 |

固件及其测试在 `src`、`include` 和 `test` 中，模型、实验和台架工具在 `tools` 中，运行记录在 `logs` 中。较早的空口 v7 的报告见提交 [`07bd457`](https://github.com/gedxxe/Adaptive-LoRa/blob/07bd457/docs/research/README.md)。

## 引用与许可

作者：I Gede Bagus Jayendra（[ORCID](https://orcid.org/0009-0003-5797-5538)），缩写为 I. G. B. Jayendra。

| 使用的内容 | 引用条目 |
|---|---|
| 固件、工具，或用它们得到的结果 | 下方的 `adaptive_lora` |
| [报告](docs/research/README.md)中的数值、图、证明或设计 | [BibTeX](CITATION.bib) 或 [RIS](CITATION.ris) 中的 `adaptive_lora_report` |
| 论文 | 尚未发表，发表后在此添加条目。 |

```bibtex
@misc{adaptive_lora,
  author       = {Jayendra, I Gede Bagus},
  title        = {{Adaptive-LoRa: Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway}},
  year         = {2026},
  month        = dec,
  howpublished = {Software, version 0.4.0-alpha.1},
  url          = {https://github.com/gedxxe/Adaptive-LoRa}
}
```

```text
TY  - COMP
AU  - Jayendra, I Gede Bagus
TI  - Adaptive-LoRa: Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway
PY  - 2026
DA  - 2026/12/27
ET  - 0.4.0-alpha.1
UR  - https://github.com/gedxxe/Adaptive-LoRa
ER  -
```

同一版本号对应多个状态，因此还须注明提交。`git rev-parse HEAD` 会输出提交哈希。在 BibTeX 中添加
`note = {Commit <hash>}`，在 RIS 中添加 `N1  - Commit <hash>`，并给出链接
`https://github.com/gedxxe/Adaptive-LoRa/tree/<hash>`。其他工具可读取 [CITATION.cff](CITATION.cff)。

副本和修改版必须按 [GPL-3.0-only](LICENSE) 保留版权信息和[声明](NOTICE)。该许可证[不能强制要求](https://www.gnu.org/licenses/gpl-faq.html#RequireCitation)在论文中引用。我们请求您引用。

[第三方条款](THIRD_PARTY.md) · [安全策略](SECURITY.md)
