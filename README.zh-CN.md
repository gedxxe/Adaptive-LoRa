# Adaptive-LoRa

*Adaptive TDMA Scheduling for Point-to-Multipoint LoRa Networks with a Single-Radio Gateway*

[English](README.md) · [研究报告（英文）](docs/research/README.md) · [安装与现场测试](docs/zh-CN/BENCH_RUNBOOK.md)

如果只用一部半双工 LoRa 射频组成低成本网关，不使用多通道集中器，能否收集最多 128 个客户端的工业遥测数据？这个问题是本项目的出发点。设计借鉴了面向信息年龄的 Max-Weight 调度（[Kadota 等，2018](https://doi.org/10.1109/TNET.2018.2873606)）、随机更新到达下的信息年龄研究（[Kadota 和 Modiano，2021](https://doi.org/10.1109/TMC.2019.2959774)），以及考虑硬件约束的 LoRa 调度（[LoRaHART](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)）。调度算法可以在论文中成立，却仍留下一个实际问题：当报文丢失、设备重启时，这样一台网关能否及时收到最弱链路上的读数？我们希望用真实硬件在工业现场回答它。

Adaptive-LoRa 是面向仪表和传感器的无线网络。一台网关通过 LoRa（一种低速远距离无线技术）收集最多 128 块板卡（称为客户端）的短读数。网关与客户端使用同一种低成本 ESP32-S3 板卡，只有一个射频，在一个信道上只能发送或接收。

网关在 15 秒网格上按空口时间限额发送签名 Beacon。它给出本帧中哪些客户端可以发送、何时发送、使用哪个扩频因子（SF），并确认上一帧的读数。每个客户端用一个加密报文应答，其中包含一条读数，并说明下一条读数何时就绪。除此之外没有其他报文。

![一台单射频网关、最多 128 个客户端和两种报文](docs/research/figures/adaptive-architecture.svg)

仓库包含 ESP32-S3 固件、仿真模型、运行记录和研究报告。

> **状态：研究原型。** 所有结果均来自计算、模型和主机测试。通信距离、射频时序、能耗和空口交付均为 NOT MEASURED。

## 本研究的贡献

1. **跟随已声明需求的自适应调度。** DATA 中的一个字节告诉网关下一条读数何时就绪。对无法声明的客户端，网关学习其上报速率。对沉默客户端的探测逐渐减少，空闲时隙优先补给等待最久的客户端。每个客户端的等待都有以已发送帧数计的上界。
2. **能校正自身门限的 SF 规则。** 它把蜂窝网络中的标准方法外环链路自适应用于 LoRa 时隙的 SF 选择。网关根据未获应答的轮询和随后同一次启动期间收到的 DATA 校正门限。帧内有剩余时隙时，规则采用更大的校正步长。
3. **单个半双工射频上的点对多点 TDMA。** 一个网关最多服务 128 个已登记客户端，无需集中器。时隙表、SF 和确认共用一个签名 Beacon。读数为 32 B 时，计算得出 SF7、SF8、SF9 和 SF10 每帧分别最多容纳 32、32、21 和 13 个客户端。较早的格式分别为 3、2、2 和 1 个。
4. **从模型到现场试验的路径。** 固件和模型共用报文长度、帧时序、时隙选择和 SF 计算代码，网关日志可以在主机上回放。预先制定的对比也报告本设计表现较差的情况。两板测试和工业现场试验尚未进行。

各组成部分单独来看都是已知的，例如单个 LoRa 射频的 TDMA（[Ngo 等，2026](https://doi.org/10.3390/s26144381)）、此类网络中的自适应 SF（[Coutinho 等，2023](https://doi.org/10.3390/fi15080273)）、按节点上报状态分配时隙（[Hashim 等，2026](https://doi.org/10.22247/ijcna/2026/07)）以及成组确认（[LoRaHART，2025](https://doi.org/10.4230/LIPIcs.ECRTS.2025.10)）。在一次有针对性的检索中，我们没有找到把它们结合起来的工作；该检索不是系统综述。[与最接近工作的比较（英文）](docs/research/README.md#what-is-new)

## 帧

![按比例绘制的两帧：较早的格式含 3 个客户端，空口 v8 含 28 个客户端](docs/research/figures/adaptive-frame.svg)

丢失的读数不在同一帧内重发。客户端保留它，直到 Beacon 确认为止，并在之后的帧（通常是下一帧）得到时隙。在 1 % 发射时间限制下，网关按节拍发送 Beacon。满载 Beacon 每 105 秒一个，每小时约 34 个；按此计算，长期平均约为每小时 1,097 个时隙。[协议](docs/zh-CN/SCHEDULED_LINK.md)

## 主要结果

年龄指最新收到的读数自采集以来经过的时间，除以该客户端的上报周期。对周期性读数，稳定运行时平均值最低为 0.5。研究[计划](tools/v8_study.py)在运行前提交：26 个场景、40 个种子、六个假设（`MODEL`）。

![15 个场景中四种设计的平均年龄](docs/research/figures/adaptive-results.svg)

| 客户端数，场景 | 自适应模式 | 固定 TDMA | ALOHA | 空口 v7 中数据较新的模式 |
|---|---:|---:|---:|---:|
| 16，全部在线 | 0.539 | 0.576 | 0.664 | 0.784 |
| 128，全部在线 | 0.553 | 0.697 | 2.00 | 2.48 |
| 64，时开时关 | 0.783 | 0.904 | 1.18 | 2.54 |
| 64，随机上报 | 1.37 | 1.42 | 1.69 | 3.03 |
| 16，1 %，全部在线 | 0.758 | 0.603 | 0.859 | 9.19 |
| 128，1 %，全部在线 | 1.07 | 0.717 | 1.74 | 51.1 |

- **与空口 v7 相比。** 26 个场景中，自适应模式的数据都更新鲜。取 v7 中数据较新的模式作比较，16 个客户端时，v7 的归一化年龄是自适应模式的 1.43 至 11.5 倍，64 或 128 个客户端时为 2.19 至 52.5 倍。在 20 个场景中，两项比较的 95 % 置信区间下界均达到 3。与空口 v8 轮换模式的比较显示，帧格式和 Beacon 节拍是可能的影响因素。SF 规则也有变化。64 个客户端时开时关时，平均年龄由 862 秒降到 433 秒。
- **与固定 TDMA 相比。** 该日历预先知道每条链路的最佳 SF。没有发射时间限制时，固定日历的数据年龄是自适应模式的 1.04 至 1.96 倍。128 个客户端、队列深度为 8 的两个场景中，分别为 3.15 和 4.27 倍。
- **在 1 % 限制下，固定日历的数据更新鲜。** 其年龄是自适应模式的 0.68 至 0.90 倍，主要因为它可以在两次同步 Beacon 之间使用时隙。128 个客户端全部在线时，固定日历交付 78.8 % 的记录，自适应模式交付 44.0 %。固定日历需要已知链路和固定的客户端名单，也不提供交付确认。ALOHA 在 25 个场景中的数据年龄是自适应模式的 1.11 至 3.58 倍，但链路漂移时更新鲜，为 0.86 倍。六个假设中，三个获得支持，三个被否定（两个涉及固定 TDMA，一个涉及 ALOHA）。
- **各部分的作用。** 1 % 限制下，关闭 Beacon 节拍后，数据年龄变为原来的 3.10 至 6.94 倍。关闭下一条样本时间提示后，在 64 或 128 个客户端周期上报、只保留最新记录的场景中，年龄增加 7.1 至 32.1 %。队列深度为 8 时，年龄变为原来的 3.11 至 5.52 倍。只用学习到的上报速率时，与轮换模式相比，自适应模式的数据在 26 个场景中 10 个更旧、13 个更新鲜。与固定的理想 SF 相比，SF 规则在 26 个场景中有 23 个使年龄增加（多数不到 2 %），链路漂移时则有帮助。假定门限偏低 4 dB 时，关闭门限校正使年龄增加 9.8 %。门限准确时，启用校正最多使年龄增加 10.2 %。关闭与启用校正的年龄之比，在两个门限有偏差的场景中合并为 1.05，在全部 26 个场景中合并为 0.99。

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

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="算法 1。按节拍安排 Beacon，对客户端排序，填充本帧，发送 Beacon，并从每个时隙学习。" width="560">

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="算法 2。检查 Beacon，读取确认，等待时隙，加密并发送队首记录。" width="560">

<img src="docs/research/figures/adaptive-algorithm-adr.png" alt="算法 3。平滑 SNR，依据未获应答的轮询校正门限，选择校正后 SNR 允许的最低 SF。" width="560">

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
