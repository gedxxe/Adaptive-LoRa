# Adaptive-LoRa

*Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway*

[English](README.md) · [研究报告（英文）](docs/research/README.md) · [安装与现场测试](docs/zh-CN/BENCH_RUNBOOK.md)

如果只用一部半双工 LoRa 射频组成低成本网关，不使用多通道集中器，能否收集最多 128 个客户端的工业遥测数据？这个问题是本项目的出发点。设计借鉴了面向信息年龄的 Max-Weight 调度（[Kadota 等，2018](https://doi.org/10.1109/TNET.2018.2873606)）、随机更新到达下的信息年龄研究（[Kadota 和 Modiano，2021](https://doi.org/10.1109/TMC.2019.2959774)），以及考虑硬件约束的 LoRa 调度（[LoRaHART](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)）。调度算法可以在论文中成立，却仍留下一个实际问题：当报文丢失、设备重启时，这样一台网关能否及时收到最弱链路上的读数？我们希望用真实硬件在工业现场回答它。

**思路。** 许多传感器板卡（称为客户端）共用一个无线信道。两块板卡同时发送时，两个报文都可能丢失。因此网关给每个客户端分配一小段专用的发送时间，称为*时隙*，这就是时分多址（TDMA）。网关与客户端使用同一种低成本 ESP32-S3 板卡，唯一的射频在同一时刻只能发送或接收。

1. 网关发送一个签名报文，即 *Beacon*。它列出接下来 15 至 240 秒内哪些客户端可以发送、何时发送、使用哪个扩频因子（SF）。SF 越高，距离越远，发送时间也越长。Beacon 还确认自上一个 Beacon 以来收到的读数。
2. 列出的每个客户端在自己的时隙内用一个加密报文应答，其中包含一条读数，并说明下一条读数何时就绪。
3. 网关根据这些时间和允许的发射时间比例选择*跨度*，即下一个 Beacon 覆盖的时间：2 至 32 帧，每帧 7.5 秒。

每帧末尾对没有时隙的客户端开放。自适应模式下，每第 3 帧（许多客户端静默时每帧）有一个 SF10 时隙，供收不到 Beacon 的客户端使用。除此之外没有其他报文。

![一台单射频网关、最多 128 个客户端和两种报文](docs/research/figures/adaptive-architecture.svg)

**结果概要（`MODEL`）。** 我们把本调度与*固定日历*比较：日历中每个客户端有自己的时隙，没有确认，客户端盲目重复发送。日历针对每个场景调优，并事先知道链路和上报周期。本调度只有一套设置，这些信息须自行学习。

- **联合扰动下（计划 8），日历的数据更新鲜。** 本调度的读数年龄平均为日历的 1.66 倍。40 个场景中它只在 2 个胜出。
- **在稳定网络中（计划 7），本调度的数据更新鲜，** 平均新鲜 3 至 9 %。条件是 64 或 128 个客户端，且允许的发射时间不低于 1 %，128 个客户端时为 0.7 %。

[两项结果以及各设计占优的情况](#main-result)

> **状态：研究原型。** 所有结果均来自计算、模型和主机测试。通信距离、射频时序、能耗和空口交付均为 NOT MEASURED。一台网关只服务一个信道，研究采用 32 B 的读数。

**开始。** [两板测试](docs/zh-CN/BENCH_RUNBOOK.md) · [不用板卡重复表格](#how-to-start) · [研究报告（英文）](docs/research/README.md) · [协议](docs/zh-CN/SCHEDULED_LINK.md)

## 本研究的贡献

1. **网关只用一个普通半双工射频的点对多点 LoRa**，最多 128 个客户端，无需集中器。一个签名 Beacon 安排并确认多个帧，客户端每条读数只需一个报文。固件和模型共用报文长度、时隙表、SF 和空口时间的代码，网关日志可以在主机上回放。
2. **长度跟随发射时间限制的 TDMA 调度。** 许多地区只允许射频在很小的时间比例内发射。每次发送 Beacon 前，网关寻找不超过一分钟、空口时间负担得起且能服务所有已知到期读数的跨度。如果没有，就在时隙数与距离下次 Beacon 的时间之间权衡。若不重复表项时没有跨度能服务全部读数，表项可以重复。128 个客户端、载荷上限 32 B 时，客户端在 1 % 限制下最多经过 31 个已发 Beacon 就得到时隙，或在开放时隙中被网关收到通过认证的 DATA。无限制时上界为 73 个。若网关没有撤销任何跨度，则分别为 21 和 35 个（[命题 3 的条件（英文）](docs/research/README.md#bound-on-the-wait)）。
3. **限制的代价。** 报告计算一个 Beacon 能负担多少时隙，证明等待时间的上界，并在信道模型下为每个客户端每帧最多发送一个报文的调度给出数据年龄下界。该下界不计网关的发射限额。周期性读数、持续供电且限制为 1 % 或更宽时，数据年龄比该下界的数值估计高 5 至 8 %（`MODEL`，[种子不同（英文）](docs/research/README.md#cost-and-service)）。空口 v9 在三个包含 Beacon 丢失、弱链路或断电的场景中高 7 至 15 %。
4. **本调度在哪里占优。** 一张以限制和客户端数为坐标的图表明，这种带确认和采样时刻声明的调度在哪里比不带它们的日历或 ALOHA 数据更新鲜，在哪里不是。

下一步是两板测试，然后是工业现场试验。[步骤（英文）](docs/research/README.md#11-from-the-model-to-an-industrial-trial)

各组成部分单独来看都是已知的，例如根据上报需求为每一轮计算调度周期（[Low-Power Wireless Bus，2012](https://doi.org/10.1145/2426656.2426658)）、单个 LoRa 射频的 TDMA（[Ngo 等，2026](https://doi.org/10.3390/s26144381)）、一次应答给出节点的全部时隙（[Haxhibeqiri 等，2019](https://doi.org/10.1109/JIOT.2018.2878942)）、重复的授权（[Jiang 等，2007](https://doi.org/10.1109/WICOM.2007.710)）以及成组确认（[LoRaHART，2025](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)）。在一次有针对性的检索（不是系统综述）中，我们没有找到根据剩余空口时间和已声明读数计算每个 Beacon 跨度的 LoRa 网络。[与最接近工作的比较（英文）](docs/research/README.md#what-is-new)

## 空口 v10 和 v11 的新内容

空口 v10 针对空口 v9 落后的情况增加了五个部分（[决策（英文）](docs/en/DECISIONS.md#adr-120--wire-v10-a-compact-list-a-rescue-slot-and-weighed-losses)）。它们都不是新的想法，报告说明了[各自的来源（英文）](docs/research/README.md#recovery-lists-and-losses)。

| 情况 | 调度现在的做法 |
|---|---|
| 许多客户端每分钟上报，Beacon 已满 | 名单用一位表示一个客户端。名单中的客户端共用一个周期或轮流发送，网关和客户端计算出相同的时隙。 |
| 信号强但报文丢失 | 这类丢失对提高 SF 的影响较小 |
| 三条已声明的读数没有到达，且没有任何时隙得到应答 | 网关撤销该跨度的未应答记录，最多连续两次 |
| 读数时刻随机 | 频繁上报的客户端得到重复时隙，较少上报的使用开放部分 |
| 客户端收不到 SF9 Beacon | 超过 8 分钟未收到 Beacon 后可用 SF10 救援时隙。无时钟估计时上限为 40 分钟，有估计时最长 4 小时。 |

空口 v11 的 Beacon 说明救援时隙多久出现一次，以及客户端使用它的概率。[决策（英文）](docs/en/DECISIONS.md#adr-122--the-beacon-tells-the-rule-of-the-rescue-slot)

在 40 个联合扰动开发场景中，队列只保留一条最新记录时，v11 的平均数据年龄比 v10 低 33 %（比值 0.666 [0.615, 0.728]）。在 Plan 7 的 21 个稳定场景中，所有场景与 v10 的差距都在 1 % 以内（平均比值 1.000 [1.000, 1.001]）。使用默认的八条记录队列时，收益小得多。较早的引擎在全部 40 个联合扰动场景中得到 0.937 [0.906, 0.972]。使用最终引擎和 24 个配对开发种子时，P12-L0 的 v11 数据更旧，比值为 1.175 [1.096, 1.259]。队列只保留一条记录时，网关空口占用限制低于 1 %，v11 的数据比调优后的固定日程更旧，比值为 1.351 [1.234, 1.494]。限制达到或超过 1 %，v11 的数据更年轻，比值为 0.915 [0.852, 0.981]。以上为开发结果（`MODEL`）。

另一次主机状态机试验使用全部 24 个配对种子。网关重启后，最初 2,400 s 内 v11 与 v10 的比值为 1.028 [0.991, 1.090]，2,400 至 6,000 s 内为 1.034 [1.003, 1.088]。24 个种子中仍有 1 个发生 v11 Beacon 冲突。空口性能未测量（NOT MEASURED）。确认性研究仍待开展。[空口 v11 的结果（英文）](docs/research/README.md#wire-v11-development-results)

## 帧

![按比例绘制的空口 v11 跨度和帧](docs/research/figures/adaptive-frame.svg)

两次验证成功的 Beacon 之间，每条读数最多尝试一次。队列根据[交付设置](docs/zh-CN/CONFIGURATION.md#delivery-mode)保留未确认的读数。读数为 32 B 时，计算得出 SF7 至 SF10 每帧最多 16、12、7 或 4 个时隙。[协议](docs/zh-CN/SCHEDULED_LINK.md)

<a name="main-result"></a>

## 主要结果

年龄指最新收到的读数自采集以来经过的时间，除以该客户端的上报周期。对周期性读数，稳定运行时平均值最低为 0.5。
各表为本调度的年龄除以另一设计的年龄。小于 1 表示本调度的数据更新鲜，粗体表示另一设计更好。

- **日历的数据更新鲜：** 联合扰动时。每次只改变一个条件时还有：16 个客户端；128 个客户端且限制为 0.5 %；全部 128 个每分钟上报；一半或全部客户端每分钟上报且限制为 0.5 %；读数时刻随机；限制严格且链路较弱或有遮挡；干扰使报文全部丢失；接收门限高 3 dB 的多数场景。
- **本调度的数据更新鲜：** 链路稳定、五分之一的客户端每分钟上报时，64 个客户端在每个测试的限制下，128 个从 0.7 % 起。以下情况也是如此：全部每 15 分钟上报；限制为 1 % 或更宽时，一半客户端或全部 64 个每分钟上报；只有报文丢失。
- **很旧的读数**在日历中较少：计划 7 的 123 个场景中有 93 个，日历的读数超过两个周期的时间更少。

### 联合扰动，计划 8

同一次运行中，链路漂移，接收机需要更强的信号，突发干扰占用信道，并额外丢失 Beacon。20 个随机网络有 32 至 128 个客户端，各运行两次：丢失率不随报文长度变化，以及随报文长度增大。共 40 个场景，每个 24 个种子（`MODEL`）。

| 本调度与调优的日历 | 场景数 | 年龄之比 | 95 % 区间 |
|---|---:|---:|---:|
| 预设的比较：64 或 128 个客户端，丢失率随长度增大 | 10 | **1.637** | 1.380 至 1.941 |
| 全部场景 | 40 | **1.664** | 1.469 至 1.884 |

逐个场景按同时置信区间比较，本调度 2 个胜出、34 个落后、4 个未定。本调度的读数在 23.2 % 的时间内超过两个周期，日历为 21.0 %，这一差别未定。
[方法和全部场景（英文）](docs/research/README.md#joint-disturbances-plan-8)

### 每次改变一个条件，计划 7

[计划](tools/v10_study.py)在运行前提交：123 个场景、40 个种子、45,040 次运行。其 33 项检验全部得到支持（`MODEL`），其中 8 项表明该日历更好。规则在种子 1 至 20 上开发，在种子 9900 至 9939 上确认，场景相同。
123 个场景中，本调度在 73 个中更新鲜，日历在 40 个中更新鲜，10 个未定。

![空口 v10 与调优日历、ALOHA 和理想载波侦听的年龄之比随限制的变化](docs/research/figures/adaptive-results-v10.svg)

ALOHA 的客户端不用时隙发送。它与日历一样没有确认，盲目重复发送，并在每个场景中采用最佳设置。

| 对比设计，客户端数 | 0.5 % | 0.7 % | 1 % | 2 % | 5 % | 10 % | 无限制 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 调优的日历，16 | **1.020** | **1.024** | **1.023** | **1.023** | **1.021** | **1.019** | **1.018** |
| 调优的日历，64 | 0.990 | 0.980 | 0.972 | 0.971 | 0.969 | 0.967 | 0.966 |
| 调优的日历，128 | **1.063** | 0.929 | 0.914 | 0.908 | 0.909 | 0.911 | 0.911 |
| ALOHA，16 | 0.937 | 0.963 | 0.985 | 0.965 | 0.990 | 0.981 | 0.980 |
| ALOHA，64 | 0.789 | 0.816 | 0.818 | 0.801 | 0.798 | 0.796 | 0.795 |
| ALOHA，128 | 0.721 | 0.639 | 0.620 | 0.608 | 0.606 | 0.607 | 0.607 |

上表中每个客户端以 20 % 的概率每 60 秒上报，否则每 900 秒上报。链路稳定，余量 3 dB，没有干扰。其他条件如下，前五行为 64 和 128 个客户端：

| 条件 | 与日历的年龄之比 |
|---|---:|
| 所有客户端每 900 秒上报 | 0.95 至 0.98 |
| 一半客户端每 60 秒上报，1 % 或更宽 | 0.83 至 0.94 |
| 一半客户端每 60 秒上报，0.5 % | **1.05 和 1.17** |
| 全部 64 个客户端每 60 秒上报，1 % 或更宽 | 0.82 至 0.90 |
| 全部 128 个客户端每 60 秒上报 | **1.40 至 1.63** |
| 丢失 DATA、丢失 Beacon，或有 6 dB 捕获的干扰 | 0.95（平均） |
| 无捕获的干扰 | **1.03** |
| 读数时刻随机 | **1.01** |
| 弱链路或 Beacon 丢失加遮挡，限制严格 | **1.04** |
| 接收门限高 3 dB | **1.09** |
| 链路漂移 | 1.02，未定（0.98 至 1.07） |

- **很旧的读数。** 在按限制列出的表中，128 个客户端时，日历有 0.42 % 的时间数据超过两个周期，自适应调度为 0.56 %。
- **发射时间。** 第一张表中，自适应调度的客户端发射时间是日历的 0.23 至 0.60 倍。侦听时间未计入。
- **更好的参考设计。** 还知道全部采样时刻的日历数据更新鲜，比值为 1.05。每个客户端都能完美侦听到其他客户端的 ALOHA 也更新鲜，比值为 1.04。
- **与上一版本空口 v9 相比，** 第一张表中数据新鲜 1 %，一半或全部客户端每 60 秒上报时新鲜 25 %。123 个场景中 v9 在 2 个中更新鲜，最多相差 1 %。
- **没有检验的场景。** 29 个场景没有针对日历的检验，[报告（英文）](docs/research/README.md#hypotheses)列出了它们。

[全部结果（英文）](docs/research/README.md#9-results)

## 固件现状

没有板卡运行过当前状态的固件。它由主机测试检查：固件在 PC 上编译，射频为模拟。第 094 次迭代的审查改变了运维人员会看到的以下行为：

- **样本。** 闪存忙时，内置采样器会再次提交样本。如果下一个样本先到期，则放弃旧样本，并由 `SAMPLE_LOST` 报告。队列已满时仍拒绝新样本。
  网关上的应用可以永久拒收一条记录，使它不再阻塞队列。
- **磨损的闪存。** 队列跳过无法写入的扇区，并报告 `DELIVERY_SECTOR`。损坏的旧扇区不再使板卡无法运行。
- **射频重启。** 沉默的客户端或网关每小时重复一次射频重启，因为接收机可能停止工作而不报错。连续两次发送失败也会重启射频。网关保留会话和已知的客户端状态。
- **更换板卡。** 有[更换故障客户端的步骤](docs/zh-CN/OPERATIONS.md#replace-a-defective-client-board)，其中包括在网关上按 RESET。
- **两块板使用同一镜像。** 安装工具在镜像旁的文件中记录每个镜像所属的板卡，并拒绝第二块板。如果仍有两块板共用一个镜像，网关用 `lower_boots` 报告启动号较低的报文。它不能发现所有这类情况。

[运行](docs/zh-CN/OPERATIONS.md) · [测试状态（英文）](docs/en/ASSURANCE.md#status)

<a name="mode-comparison"></a>

## 两种模式

两种模式采用相同的报文格式和安全机制。它们选择表内时隙的方式不同，开放时隙、下次采样提示和未应答轮询的校正规则也有区别。

![八个客户端在轮换模式与自适应模式下的时隙表示例](docs/research/figures/adaptive-slots.svg)

| | 自适应模式（Adaptive Mode，默认） | 轮换模式（Rotation Mode） |
|---|---|---|
| 下一批客户端 | 先是等待超过 16 个 Beacon 者，再是到期探测和到期样本，然后是无已知样本的客户端、较旧记录和其他探测 | 登记表中的下一批 |
| 跨度 | 2 至 32 帧，条目可以重复 | 2 至 16 帧，每个客户端一个时隙 |
| 是否使用声明的样本时间 | 是 | 否 |
| 时隙放不进本帧 | 尝试其他候选项。到期样本可移到后续帧 | 使用下一帧 |
| 名单 | 表项无法满足需求时使用 | 否，也没有救援时隙 |
| 客户端保持沉默 | 探测逐渐减少 | 每次循环一个时隙 |
| 适用情况 | 正常运行 | 作为比较的基线 |
| 构建 | `heltec_wifi_lora_32_V3_secure` | `heltec_rotation` |

## 算法

[符号与推导（英文）](docs/research/README.md#5-adaptive-schedule) · [LaTeX 源文件](docs/research/figures/adaptive-algorithm.tex)

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="算法 1。在发射时间限制内选择跨度及其时隙表，发送 Beacon，并从每个时隙学习。" width="560">

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="算法 2。检查 Beacon，读取确认，使用自己的时隙或开放时隙，先发送最新的记录。" width="560">

<img src="docs/research/figures/adaptive-algorithm-adr.png" alt="算法 3。平滑 SNR，依据未获应答的轮询校正门限，选择校正后 SNR 允许的最低 SF。" width="560">

<img src="docs/research/figures/adaptive-algorithm-turns.png" alt="算法 4。先安排表项的时隙，再让名单成员按登记顺序轮流使用各帧的剩余空间。" width="560">

<a name="how-to-start"></a>

## 开始使用

使用两块 902–928 MHz 版本的 Heltec WiFi LoRa 32 V3.4 板卡、两根天线和两根 USB-C 数据线。按[安装与现场测试](docs/zh-CN/BENCH_RUNBOOK.md)中的顺序操作：

1. 上电前接好天线，并确认当地允许的射频设置。
2. 安装 PlatformIO 和主机工具，识别两个串口，构建 `heltec_wifi_lora_32_V3_secure` 并上传到两块板。
3. 使用同一代凭据配置一台网关和一个客户端。复位两块板，检查配置，采集首次 DATA 交付及其 ACK。

重复研究结果不需要板卡。最后一条命令由运行记录输出计划 7 的表格，需要 Python 3.9 或更新版本，不需要其他软件包：

```sh
git clone https://github.com/gedxxe/Adaptive-LoRa.git
cd Adaptive-LoRa
python -m tools.v10_tables
```

[全部命令（英文）](docs/research/EXPERIMENTS.md)

## 限制

- 一台网关只服务一个信道。网关故障时网络停止，客户端保留记录直到网关恢复。
- 周期性读数的平均年龄不可能低于半个上报周期。
- 签名、加密和射频切换的时间预算是设计值，须由板卡验证。
- 客户端复位后的第一个报文是在没有证据表明网关在线的情况下发送的。[威胁模型](docs/zh-CN/THREAT_MODEL.md)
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

较早格式（空口 v7）的报告见提交 [`07bd457`](https://github.com/gedxxe/Adaptive-LoRa/blob/07bd457/docs/research/README.md)。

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
