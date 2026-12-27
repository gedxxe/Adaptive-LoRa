# Adaptive-LoRa

*Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway*

[English](README.md) · [研究报告（英文）](docs/research/README.md) · [安装与现场测试](docs/zh-CN/BENCH_RUNBOOK.md)

如果只用一部半双工 LoRa 射频组成低成本网关，不使用多通道集中器，能否收集最多 128 个客户端的工业遥测数据？这个问题是本项目的出发点。设计借鉴了面向信息年龄的 Max-Weight 调度（[Kadota 等，2018](https://doi.org/10.1109/TNET.2018.2873606)）、随机更新到达下的信息年龄研究（[Kadota 和 Modiano，2021](https://doi.org/10.1109/TMC.2019.2959774)），以及考虑硬件约束的 LoRa 调度（[LoRaHART](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)）。调度算法可以在论文中成立，却仍留下一个实际问题：当报文丢失、设备重启时，这样一台网关能否及时收到最弱链路上的读数？我们希望用真实硬件在工业现场回答它。

Adaptive-LoRa 是面向仪表和传感器的无线网络。一台网关通过 LoRa（一种低速远距离无线技术）收集最多 128 块板卡（称为客户端）的短读数。网关与客户端使用同一种低成本 ESP32-S3 板卡，只有一个射频，在一个信道上只能发送或接收。

网关发送一个签名 Beacon，一次给出一个*跨度*（2 至 32 帧，每帧 7.5 秒）内的全部时隙。它说明哪些客户端可以发送、何时发送、使用哪个扩频因子（SF），并确认上一跨度的全部读数。每个客户端用一个加密报文应答，其中包含一条读数，并说明下一条读数何时就绪。每帧末尾对没有时隙的客户端开放。除此之外没有其他报文。

![一台单射频网关、最多 128 个客户端和两种报文](docs/research/figures/adaptive-architecture.svg)

仓库包含 ESP32-S3 固件、仿真模型、运行记录和研究报告。

> **状态：研究原型。** 所有结果均来自计算、模型和主机测试。通信距离、射频时序、能耗和空口交付均为 NOT MEASURED。

## 本研究的贡献

1. **长度跟随发射时间限制的 TDMA 调度。** 许多地区只允许射频在很小的时间比例内发射。每次发送 Beacon 之前，网关寻找限额所能负担、并且能为每条已知到期读数提供时隙的最短跨度。如果这样的跨度超过一分钟，则在时隙数和跨度长度之间权衡，时隙表中的条目可以重复。到期时间来自每个报文中的一个字节。每个客户端都在经过证明的 Beacon 数之内得到时隙。
2. **限制的代价。** 报告计算一个 Beacon 能负担多少时隙，证明等待时间的上界，并给出任何调度都无法突破的数据年龄下界。没有限制或限制为 1 % 时，本设计比该下界高 5 至 10 %（`MODEL`）。
3. **反馈何时值得。** 一张以限制和客户端数为坐标的图表明，带确认的调度在哪里比不带确认的日历或 ALOHA 数据更新鲜，在哪里不是。
4. **单个普通半双工射频上的点对多点 TDMA**，最多 128 个客户端，无需集中器。固件和模型共用报文长度、时隙表、SF 和空口时间的代码，网关日志可以在主机上回放。两板测试和工业现场试验尚未进行。

各组成部分单独来看都是已知的，例如单个 LoRa 射频的 TDMA（[Ngo 等，2026](https://doi.org/10.3390/s26144381)）、一次应答给出节点的全部时隙（[Haxhibeqiri 等，2019](https://doi.org/10.1109/JIOT.2018.2878942)）、重复的授权（[Jiang 等，2007](https://doi.org/10.1109/WICOM.2007.710)）以及成组确认（[LoRaHART，2025](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)）。在一次有针对性的检索（不是系统综述）中，我们没有找到根据剩余空口时间和已声明读数计算每个 Beacon 跨度的 LoRa 网络。[与最接近工作的比较（英文）](docs/research/README.md#what-is-new)

## 帧

![按比例绘制的空口 v9 跨度和帧](docs/research/figures/adaptive-frame.svg)

丢失的读数不在同一跨度内重发。客户端保留它，直到 Beacon 确认为止。读数为 32 B 时，计算得出 SF7 至 SF10 每帧最多 14、10、7 或 4 个时隙。[协议](docs/zh-CN/SCHEDULED_LINK.md)

## 主要结果

年龄指最新收到的读数自采集以来经过的时间，除以该客户端的上报周期。对周期性读数，稳定运行时平均值最低为 0.5。研究[计划](tools/v9_study.py)在运行前提交：77 个场景、40 个种子、7 个假设共 85 项比较（`MODEL`）。

![自适应调度与四种设计的年龄之比随限制的变化](docs/research/figures/adaptive-results.svg)

下表为各发射时间限制下自适应调度的年龄除以另一设计的年龄。小于 1 表示自适应调度的数据更新鲜。粗体表示另一设计更好。

| 对比设计，客户端数 | 0.5 % | 0.7 % | 1 % | 2 % | 5 % | 10 % | 无限制 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 固定日历，16 | **1.02** | **1.01** | 1.00 | 0.99 | 0.98 | 0.98 | 0.98 |
| 固定日历，64 | **1.02** | 1.00 | 0.98 | 0.97 | 0.97 | 0.96 | 0.96 |
| 固定日历，128 | **1.15** | 0.95 | 0.92 | 0.91 | 0.90 | 0.90 | 0.90 |
| ALOHA（两种形式中较好者），16 | 0.93 | 0.96 | 0.98 | 0.96 | 0.97 | 0.98 | 0.98 |
| ALOHA（两种形式中较好者），64 | 0.79 | 0.82 | 0.81 | 0.80 | 0.78 | 0.78 | 0.78 |
| ALOHA（两种形式中较好者），128 | 0.78 | 0.67 | 0.66 | 0.64 | 0.63 | 0.63 | 0.63 |

其他设计在每个场景中都采用各自的最佳设置，自适应调度在所有场景中使用同一设置。日历还预先知道全部链路和上报周期，自适应调度则需要学习。

- **占优：** 64 或 128 个客户端、限制为 1 % 或更宽时，比日历新鲜 2 至 10 %，比较好的 ALOHA 新鲜 19 至 37 %。客户端的发射时间是日历的 0.22 至 0.71 倍，并且每条记录都得到确认。
- **持平：** 16 个客户端时，与日历相差不超过 2 %。
- **不占优：** 限制为 0.5 % 时，日历在 64 个客户端下新鲜 2 %，在 128 个客户端下新鲜 15 %。随机时刻的读数（1 至 24 %）以及链路漂移出覆盖范围时的平均值（比值 1.27 至 1.85）也是日历较好。
- **各部分的作用。** 没有声明的时间时，数据年龄增加 21 %。128 个客户端、限制为 0.7 % 和 0.5 % 时，条目重复带来 14 至 12 % 的改善，限制为 1 % 或更宽时没有作用。没有开放部分时，随机读数的年龄为原来的 1.5 倍。时隙的顺序几乎没有影响。
- **与较早的格式空口 v8 相比，** 年龄之比为 0.20 至 0.99。只有在读数时刻随机、128 个 Client 且没有限制时，v8 的数据更新，差 4 %。

[全部结果（英文）](docs/research/README.md#9-results)

<a name="mode-comparison"></a>

## 两种模式

报文、安全机制和 SF 规则相同，区别只在选择哪些客户端。

![八个客户端在轮换模式与自适应模式下的时隙表示例](docs/research/figures/adaptive-slots.svg)

| | 自适应模式（Adaptive Mode，默认） | 轮换模式（Rotation Mode） |
|---|---|---|
| 下一批客户端 | 先是等待超过 16 个 Beacon 者，再按预计收益选择有已知样本者，然后是探测和等待最久者 | 列表中的下一批 |
| 跨度 | 2 至 32 帧，条目可以重复 | 2 至 16 帧，每个客户端一个时隙 |
| 是否使用声明的样本时间 | 是 | 否 |
| 时隙放不进本帧 | 尝试后面的帧，再尝试下一个客户端 | 使用下一帧 |
| 客户端保持沉默 | 探测逐渐减少 | 每次循环一个时隙 |
| 适用情况 | 正常运行 | 作为比较的基线 |
| 构建 | `heltec_wifi_lora_32_V3_secure` | `heltec_rotation` |

## 算法

[符号与推导（英文）](docs/research/README.md#5-adaptive-schedule) · [LaTeX 源文件](docs/research/figures/adaptive-algorithm.tex)

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="算法 1。对客户端排序，为每个可负担的跨度建立时隙表，选择其中一个，发送 Beacon，并从每个时隙学习。" width="560">

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="算法 2。检查 Beacon，读取确认，使用自己的时隙或开放时隙，先发送最新的记录。" width="560">

<img src="docs/research/figures/adaptive-algorithm-adr.png" alt="算法 3。平滑 SNR，依据未获应答的轮询校正门限，选择校正后 SNR 允许的最低 SF。" width="560">

## 开始使用

需要两块带天线的 Heltec WiFi LoRa 32 V3 板卡，以及所在地允许的射频配置。没有天线或 50 欧负载时切勿发射。编译固件：

```sh
pio run -e heltec_wifi_lora_32_V3_secure
```

两块板使用同一镜像，由凭据记录决定哪块是网关、哪块是客户端。[安装与现场测试](docs/zh-CN/BENCH_RUNBOOK.md)说明凭据、烧录和首次交付。同一网络的所有板卡必须使用相同的空口版本。

重复研究结果不需要板卡。以下命令由运行记录输出报告中的表格：

```sh
python -m tools.v9_tables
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
