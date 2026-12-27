# Adaptive-LoRa

*Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway*

[English](README.md) · [研究报告（英文）](docs/research/README.md) · [安装与现场测试](docs/zh-CN/BENCH_RUNBOOK.md)

如果只用一部半双工 LoRa 射频组成低成本网关，不使用多通道集中器，能否收集最多 128 个客户端的工业遥测数据？这个问题是本项目的出发点。设计借鉴了面向信息年龄的 Max-Weight 调度（[Kadota 等，2018](https://doi.org/10.1109/TNET.2018.2873606)）、随机更新到达下的信息年龄研究（[Kadota 和 Modiano，2021](https://doi.org/10.1109/TMC.2019.2959774)），以及考虑硬件约束的 LoRa 调度（[LoRaHART](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)）。调度算法可以在论文中成立，却仍留下一个实际问题：当报文丢失、设备重启时，这样一台网关能否及时收到最弱链路上的读数？我们希望用真实硬件在工业现场回答它。

Adaptive-LoRa 是面向仪表和传感器的无线网络。一台网关通过 LoRa（一种低速远距离无线技术）收集最多 128 块板卡（称为客户端）的短读数。网关与客户端使用同一种低成本 ESP32-S3 板卡，只有一个射频，在一个信道上只能发送或接收。

网关每 15 秒发送一个签名报文，即 Beacon。它给出本帧中哪些客户端可以发送、何时发送、使用哪个扩频因子（SF），并确认上一帧的读数。每个客户端用一个加密报文应答，其中包含一条读数，并说明下一条读数何时就绪。除此之外没有其他报文。

![一台单射频网关、最多 128 个客户端和两种报文](docs/research/figures/adaptive-architecture.svg)

仓库包含 ESP32-S3 固件、仿真模型、运行记录和研究报告。

> **状态：研究原型。** 所有结果均来自计算、模型和主机测试。通信距离、射频时序、能耗和空口交付均为 NOT MEASURED。

## 本研究的贡献

1. **面向单个半双工射频、只有两种报文的完整 TDMA 交换。** 时隙、SF 和确认共用一个签名 Beacon。读数为 32 B 时，一帧最多容纳 SF7 或 SF8 客户端 32 个、SF9 客户端 21 个、SF10 客户端 13 个（计算值）。本项目较早的格式分别为 3、2、2、1 个。
2. **跟随已声明需求的调度。** 每个报文中的一个字节告诉网关何时分配时隙才有用。对无法声明的客户端，网关学习其上报速率。对沉默客户端的探测越来越少，空闲时隙分给等待最久的客户端，每个客户端都能在经证明的帧数内得到时隙。
3. **能校正自身门限的 SF 规则。** 它依据后续报文证实的丢失来校正门限，帧内有空闲时用空口时间换取可靠性，帧满时则节省空口时间。
4. **事先计划的比较。** 对照包括已知每条链路最佳 SF 的固定日历、ALOHA 和较早的格式，也报告本设计没有胜出的情况。

各组成部分单独来看都是已知的，例如单个 LoRa 射频的 TDMA（[Ngo 等，2026](https://doi.org/10.3390/s26144381)）、此类网络中的自适应 SF（[Coutinho 等，2023](https://doi.org/10.3390/fi15080273)）以及成组确认（[LoRaHART，2025](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)）。在一次有针对性的检索中，我们没有找到把它们结合起来的工作；该检索不是系统综述。[与最接近工作的比较（英文）](docs/research/README.md#what-is-new)

## 帧

![按比例绘制的两帧：较早的格式含 3 个客户端，空口 v8 含 28 个客户端](docs/research/figures/adaptive-frame.svg)

丢失的读数不在同一帧内重发。客户端保留它，直到 Beacon 确认为止，并在之后的帧（通常是下一帧）得到时隙。在 1 % 发射时间限制下，网关按节拍发送 Beacon，每小时约 34 个，即每小时最多 1,097 个时隙。[协议](docs/zh-CN/SCHEDULED_LINK.md)

## 主要结果

年龄指最新收到的读数自采集以来经过的时间，除以该客户端的上报周期。对周期性读数，平均值最低为 0.5。研究[计划](tools/v8_study.py)在运行前提交：26 个场景、40 个种子、六个假设（`MODEL`）。

![15 个场景中四种设计的平均年龄](docs/research/figures/adaptive-results.svg)

| 客户端数，场景 | 自适应模式 | 固定 TDMA | ALOHA | 较早的格式 |
|---|---:|---:|---:|---:|
| 16，全部在线 | 0.533 | 0.571 | 1.10 | 0.962 |
| 128，全部在线 | 0.552 | 0.716 | 2.38 | 3.36 |
| 64，时开时关 | 0.762 | 0.861 | 1.59 | 2.53 |
| 64，随机上报 | 1.36 | 1.36 | 2.07 | 3.01 |
| 16，1 %，全部在线 | 0.731 | 0.713 | 1.18 | 10.1 |
| 128，1 %，全部在线 | 1.09 | 1.45 | 2.06 | 64.5 |

- **与较早的格式相比**，全部 26 个场景中数据都更新鲜：16 个客户端时，较早格式的数据年龄是本设计的 1.6 至 13 倍，64 或 128 个客户端时为 2.2 至 73 倍。在 21 个场景中，该倍数的 95 % 区间下界不低于 3。以秒计的收益较小，例如 64 个时开时关的客户端从 876 秒降到 438 秒。
- **与固定 TDMA 相比**（该日历已知每条链路的最佳 SF），收益较小：多数场景中该日历的数据旧 5 至 42 %。
- **没有胜出的情况：** 随机上报时固定日历的数据新 0.4 %；16 个客户端、1 % 限制时新 2 %。链路漂移时与 ALOHA 的差异无定论。六个假设中有三个因此未成立。
- **各部分的作用。** 1 % 限制下若没有 Beacon 节拍，数据年龄为 3 至 7 倍。若不声明下一条读数的时间，64 或 128 个客户端时数据旧 7 至 37 %，有队列时为 8 至 27 倍。假定的 SF 门限偏低 4 dB 时，门限校正带来 10 % 的好处；门限完全准确时，它最多有 11 % 的代价。

[全部结果（英文）](docs/research/README.md#8-results)

<a name="mode-comparison"></a>

## 两种模式

报文、安全机制和 SF 规则相同，区别只在选择哪些客户端。

![八个客户端在轮换模式与自适应模式下的时隙表示例](docs/research/figures/adaptive-slots.svg)

| | 自适应模式（Adaptive Mode，默认） | 轮换模式（Rotation Mode） |
|---|---|---|
| 下一批客户端 | 先是逾期者，再是对沉默客户端的探测，再按预计收益选择有样本者，最后是等待最久者 | 列表中的下一批 |
| 是否使用声明的样本时间 | 是 | 否 |
| 某客户端放不进本帧 | 尝试下一个 | 结束本帧 |
| 客户端保持沉默 | 探测逐渐减少 | 每次循环一个时隙 |
| 适用情况 | 正常运行 | 作为比较的基线 |
| 构建 | `heltec_wifi_lora_32_V3_secure` | `heltec_rotation` |

## 算法

[符号与推导（英文）](docs/research/README.md#5-adaptive-schedule) · [LaTeX 源文件](docs/research/figures/adaptive-algorithm.tex)

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="算法 1。按节拍发送 Beacon，对客户端排序，填充本帧，发送 Beacon，并从每个时隙学习。" width="560">

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="算法 2。检查 Beacon，读取确认，等待时隙，加密并发送最新记录。" width="560">

<img src="docs/research/figures/adaptive-algorithm-adr.png" alt="算法 3。平滑 SNR，依据已证实的丢失移动门限，选择校正后 SNR 允许的最低 SF。" width="560">

## 开始使用

需要两块带天线的 Heltec WiFi LoRa 32 V3 板卡，以及所在地允许的射频配置。没有天线或 50 欧负载时切勿发射。编译固件：

```sh
pio run -e heltec_wifi_lora_32_V3_secure
```

两块板使用同一镜像，由凭据记录决定哪块是网关、哪块是客户端。[安装与现场测试](docs/zh-CN/BENCH_RUNBOOK.md)说明凭据、烧录和首次交付。同一网络的所有板卡必须使用相同的空口版本。

重复研究结果不需要板卡。以下命令由运行记录输出报告中的表格：

```sh
python -m tools.v8_tables
```

[全部命令（英文）](docs/research/EXPERIMENTS.md)

## 限制

- 一台网关只服务一个信道。网关故障时网络停止，客户端保留记录直到网关恢复。
- 周期性读数的平均年龄不可能低于半个上报周期。
- 签名、加密和射频切换的时间预算是设计值，须由板卡验证。
- 客户端复位后的第一个报文是在没有证据表明网关在线的情况下发送的。[威胁模型（英文）](docs/en/THREAT_MODEL.md)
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

引用时请注明所用的提交：

> Adaptive-LoRa: Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks
> with a Single-Radio Gateway, version 0.4.0-alpha.1, 2026.
> https://github.com/gedxxe/Adaptive-LoRa

[GPL-3.0-only](LICENSE) · [第三方条款](THIRD_PARTY.md) · [安全策略](SECURITY.md)
