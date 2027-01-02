# Adaptive-LoRa

*Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway*

[English](README.md) · [研究报告（英文）](docs/research/README.md) · [安装与现场测试](docs/zh-CN/BENCH_RUNBOOK.md) · [在另一台电脑上继续（英文）](docs/agents/README.md#continue-on-another-computer)

Adaptive-LoRa 是一套 LoRa 研究固件。一台网关从登记表中的客户端收集读数，登记表最多可容纳 128 个客户端。网关与客户端使用相同的 ESP32-S3 板卡。网关只有一个半双工收发器，同一时刻只能在一个信道上以一种扩频因子（SF）发送或接收，因此由网关安排各客户端的发送时间。

一台网关与一个客户端在近距离连续交付读数 6 h，并在单独的复位试验中恢复通信（`BENCH`）。这验证了该板卡组合在测试条件下的交付与恢复。通信距离、能耗、天线端射频时序、多客户端网络，以及与静态 TDMA 的空口比较均未测量（NOT MEASURED）。[板卡运行记录（英文）](docs/en/BUILD_MEMORY.md#iteration-104-board-runs)

**多种扰动同时出现时，经调优的静态 TDMA 能保持更新鲜的读数。** 在验证性模型研究中，当前报文格式（空口 v11）的数据年龄是经调优的静态 TDMA 的 1.813 倍。同一研究还比较了空口 v10，v11 的读数比 v10 新鲜。[结果](#main-result)

## 工作原理

两个客户端同时发送时，两个报文都可能丢失。网关给客户端分配短暂的发送窗口，称为*时隙*，让它们轮流使用信道。这就是时分多址（TDMA）。时隙位于长度为 7.5 s 的帧内，网关可以一次安排多帧。

![一台单射频网关、最多 128 个客户端和两种报文](docs/research/figures/adaptive-architecture.svg)

网关以 SF9 广播经过签名的 *Beacon*，分配时隙并指定各客户端所用的 SF，同时确认上一个 Beacon 之后收到的 DATA。SF 越高，接收机能收到的信号越弱，但报文占用信道的时间也越长。客户端在自己的时隙发送一条加密的 DATA 报文，其中包含一条读数和下一条读数就绪的时间。

一个 Beacon 覆盖的 2 至 32 帧称为*跨度*，时长为 15 至 240 s。延长 Beacon 的发送间隔可节省网关的空口时间，但也会推迟确认和调整时隙的时机。发送前，网关在八帧以内寻找满足空口时间限额、又能服务所有已知到期读数的最短跨度。如果找不到，就在可用时隙数和距下一个 Beacon 的时间之间权衡。逐项列出时隙的表无法满足需求时，Beacon 也可以发送一份紧凑名单，由各块板卡据此算出时隙。

![空口 v11 在没有空口时间限额和限额为 1 % 时的跨度和帧，两部分的时间比例不同](docs/research/figures/adaptive-frame.svg)

每帧末尾设有开放时隙，供尚未分到时隙的客户端使用。在自适应模式下，一直漏收 Beacon 的客户端还可按时序和空口时间规则使用 SF10 的*救援时隙*。救援时隙何时可用，以客户端最后一次收到的 Beacon 为准。[开放时隙和救援时隙](docs/zh-CN/SCHEDULED_LINK.md#rescue-slot)

默认的闪存队列最多存八条记录，队列中的记录会保留到得到确认为止。新样本优先发送，旧记录也会定期在救援时隙之外获得发送机会。只需要最新读数的应用可以选用容量为一条的队列。[`LATEST_VALUE` 和队列规则](docs/zh-CN/SCHEDULED_LINK.md#bounded-queue-and-duplicate-filter)

固件和模型用同一份代码计算报文长度、时隙表、SF 和空口时间。回放网关日志可以验证板卡和主机选出的时隙是否一致。研究报告给出了调度算法、等待分配时隙的理论上界，以及与既有工作的比较。[调度规则（英文）](docs/research/README.md#5-adaptive-schedule) · [等待上界（英文）](docs/research/README.md#bound-on-the-wait) · [既有工作（英文）](docs/research/README.md#what-is-new)

<a name="main-result"></a>

## 结果

计划 9 将空口 v11 与*静态 TDMA* 比较。静态 TDMA 在运行前分配固定时隙，根据初始链路和上报周期为各个网络分别调优。v11 对所有网络采用同一规则，在运行中学习这些信息。静态 TDMA 可以不等确认就重复发送，也可以在发出后丢弃读数。代码和存档日志把这个基线称为 calendar。

验证性研究（`MODEL`）覆盖 20 个此前未见的网络，每个网络有 40 至 128 个客户端，使用 24 个配对种子。链路漂移、接收门限提高、突发干扰和额外的 Beacon 丢失同时发生。场景、种子和判定规则在运行前已确定。同一网络内，客户端与网关的空口时间限额相同。

数据年龄是从最新收到的读数采集时算起的时间，以该客户端的上报周期为单位。表中是配对年龄之比的几何平均，每个网络权重相同。比值大于 1 表示空口 v11 的数据更旧。

| 队列 | 参照设计 | 网络 | 年龄之比，95 % 区间 |
|---|---|---|---:|
| 八条读数（默认） | 经调优的静态 TDMA | 全部 20 个 | **1.813 [1.742, 1.886]** |
| 八条读数 | 经调优的静态 TDMA | 网关限额为 1 % 或更宽 | **1.703 [1.545, 1.876]** |
| 只保留最新读数 | 经调优的静态 TDMA | 全部 20 个 | 1.451 [1.360, 1.549] |
| 八条读数 | 采用相同规划器和队列规则的空口 v10 | 全部 20 个 | 0.519 [0.486, 0.554] |

采用默认队列时，v11 在 18 个网络中的数据比静态 TDMA 更旧，另两个网络的结果未定。v11 送达 45.3 % 的读数，静态 TDMA 则为 58.7 %。送达时的平均年龄分别为 481 s 和 64 s。只保留最新读数时，v11 在两个网络中更新鲜，在 14 个网络中更旧，其余四个未定。[计划 9 完整结果及区间（英文）](docs/research/README.md#wire-v11-in-unseen-networks-plan-9)

弱链路会影响时隙的使用。客户端漏收 Beacon，就用不上这次跨度分配给它的时隙。在模型中，静态 TDMA 的客户端收到同步 Beacon 后，最长还能沿用原时隙 2 h。验证性研究衡量的是多种因素的综合影响，后续开发试验发现 SF9 Beacon 丢失和救援时隙冲突各造成了一部分差距。[后续试验记录（英文）](logs/test/iteration-095-weak-client-cause.md)

稳定网络中的差距较小，哪种设计更好取决于网络。在另一些开发试验中，经调优的纯 ALOHA 数据更新鲜，但送达的读数更少。报告还给出了早期格式的比较，以及队列和时隙规划规则的代价。[开发试验（英文）](docs/research/README.md#wire-v11-development-results) · [稳定网络和 ALOHA（英文）](docs/research/README.md#wire-v11-in-the-networks-of-plan-7) · [早期比较（英文）](docs/research/README.md#joint-disturbances-plan-8) · [结论及证据（英文）](docs/research/CLAIMS.md)

<a name="limits"></a>

## 已知限制

在近距离板卡试验中，日志所检查的处理器时序也满足预算。多客户端试验、户外测试和两板调度试验仍待进行。模型采用 32 B 的载荷，其中读数占 26 B，客户端侦听的能耗未纳入计算。[测试状态（英文）](docs/en/ASSURANCE.md) · [模型假设（英文）](docs/research/README.md#12-threats-to-validity)

网关故障会使该信道上的读数停止交付。客户端能保留多少读数取决于队列容量，队列满后会拒绝新读数。内置采样器把最新一条被拒绝的读数放在 RAM 中，复位后即丢失。网络拥挤时，队列可能一直排满。上报周期不同的客户端共用网络时，用于清理一个客户端积压的时隙也可能使另一个客户端的数据变旧（`MODEL`）。限额收紧至 0.35 % 时，个别客户端在故障或网关重启后曾沉默数小时（`HOST_SM`）。[队列的代价（英文）](docs/en/ERROR_LOG.md#err-293---neighbours-pay-for-the-drain-in-mixed-networks) · [运行限制](docs/zh-CN/OPERATIONS.md#limits-that-remain)

收到确认后，客户端可以删除自己的副本，因为网关应用已接受该读数、识别为重复读数，或已永久拒收。暂时拒收的读数仍留在队列中，等待重发。持久存储由应用负责。客户端复位后，可能在证实所听到的网关仍在线之前就发出首个报文。[交付语义](docs/zh-CN/SCHEDULED_LINK.md#delivery-semantics) · [威胁模型](docs/zh-CN/THREAT_MODEL.md)

<a name="how-to-start"></a>

## 开始使用

两板试验需要两块 902–928 MHz 版本的 Heltec WiFi LoRa 32 V3.4 板卡、两根天线和两根 USB-C 数据线。详细步骤见[安装与现场测试](docs/zh-CN/BENCH_RUNBOOK.md)。

1. 上电前接好合适的天线，确认允许的频率、EIRP 和空口时间。没有有效的地区配置时，射频保持关闭。[射频配置](docs/zh-CN/RF_PROFILES.md)
2. 安装 PlatformIO 和主机工具，构建 `heltec_wifi_lora_32_V3_secure` 并上传至两块板。
3. 用同一代凭据将一块板配置为网关，另一块配置为客户端。复位两块板，检查首批 DATA 是否送达并得到确认。

用 Python 3.10 或更新版本即可从存档数据重现计划 9 的表格。检查只需几秒，无需额外软件包或板卡。克隆约下载 130 MB。若找不到 `python`，在 macOS 和 Linux 上用 `python3`，在 Windows 上用 `py`。

```sh
git clone https://github.com/gedxxe/Adaptive-LoRa.git
cd Adaptive-LoRa
python -m tools.plan9_record --check
```

首个结果应为 1.8126 [1.7420, 1.8859]。论文的其他结果和本项目各项研究的命令，分别见 [REPRODUCE.md（英文）](REPRODUCE.md) 和[实验复现说明（英文）](docs/research/EXPERIMENTS.md)。

<a name="mode-comparison"></a>

### 构建模式

自适应模式（Adaptive Mode）是默认模式。轮换模式（Rotation Mode，`heltec_rotation`）沿用相同的报文格式和安全机制，按登记表顺序给每个客户端分配一个时隙。轮换模式不使用声明的读数时间、紧凑名单或救援时隙，在板卡测试中用作基线。静态 TDMA（`heltec_static_tdma`）使用闪存中的时隙计划进行对比试验。[两种模式的规则](docs/zh-CN/SCHEDULED_LINK.md#slot-selection)

![八个客户端在轮换模式与自适应模式下的时隙表示例，以及十二个客户端的名单示例](docs/research/figures/adaptive-slots.svg)

## 延伸阅读

| 页面 | 内容 |
|---|---|
| [研究报告（英文）](docs/research/README.md) | 设计、分析、实验和有效性威胁 |
| [协议](docs/zh-CN/SCHEDULED_LINK.md) | 报文、时序、时隙选择和交付 |
| [配置](docs/zh-CN/CONFIGURATION.md)和[射频配置](docs/zh-CN/RF_PROFILES.md) | 设置、构建选项和地区限值 |
| [运行](docs/zh-CN/OPERATIONS.md) | 诊断、连接应用和[更换板卡](docs/zh-CN/OPERATIONS.md#replace-a-defective-client-board) |
| [当前状态（英文）](docs/agents/STATE.md)和[测试状态（英文）](docs/en/ASSURANCE.md) | 待办工作和现有证据 |
| [贡献者规则（英文）](AGENTS.md)和[电脑设置（英文）](docs/agents/README.md#continue-on-another-computer) | 如何接手克隆中的工作 |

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
