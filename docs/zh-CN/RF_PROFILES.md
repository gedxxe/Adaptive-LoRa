# 区域射频配置与空口时间

[首页](../../README.zh-CN.md) · [配置](CONFIGURATION.md) · [协议](SCHEDULED_LINK.md) · [安装与现场测试](BENCH_RUNBOOK.md) · [English](../en/RF_PROFILES.md)

先按板卡和现场条件选择区域射频配置。若射频无法启动，可查下文的启动检查。
角色记录必须带有有效配置，固件才会打开射频。每次发射都计入该配置的空口时间限额。

请确认现场允许的频率、EIRP 和空口时间。型式认证、杂散发射、许可条件和实际安装的天线由运营方负责。
固件检查只涵盖已写入的限值。

<a name="profiles"></a>

## 区域配置

固件读取 [`include/regional_profiles.h`](../../include/regional_profiles.h)，表版本为 1。
[`tools/regional_profiles.py`](../../tools/regional_profiles.py) 保存相同的数值和每项限值的出处，
[一致性检查](../../tools/check_consistency.py)比较两者。

| 配置，修订 | 频段 | 信道宽度 | EIRP，网关 / 客户端 | 传导功率 | 空口时间限值 | 本板卡上的结果 |
|---|---|---|---|---|---|---|
| `ID_920_923`，1 | 920–923 MHz | ≤ 250 kHz | 26 / 20 dBm | 无 | 每台发射设备 1 小时内占空比 1 % | 全部检查通过时发射 |
| `US_FCC_15_249`，1 | 902–928 MHz | 信道位于频段内 | −1.3 / −1.3 dBm，由 3 m 处 50 mV/m 推导 | 无 | 无 | 全部检查通过时发射 |
| `US_FCC_15_247_FHSS`，2 | 902–928 MHz | ≤ 500 kHz（20 dB） | 36 / 36 dBm，推导值 | 30 dBm，天线增益超过 6 dBi 时逐 dB 降低 | 20 秒内每信道 0.4 秒，至少 50 个信道 | `rf_hopping_required`：固件只用一个信道 |
| `EU_868_SRD`，2 | 868.0–868.6 MHz | 信道位于频段内 | 16.1 / 16.1 dBm，推导值 | 无 | 1 小时内占空比 1 % | `rf_band_outside_board`：不在 902–928 MHz 射频版本内 |

四行均标为已核实，即每项限值都有[出处](#sources)。表中为固件保存的限值，所引条款也可能允许其他组合。
对于 § 15.247，固件把 500 kHz 上限与 50 信道规则一起保存，而法规中该规则适用于小于 250 kHz 的带宽。
每条记录必须指定一个配置，没有默认配置。
记录中的修订号较旧时，射频保持关闭。

板卡默认值 915.0 MHz 和 +22 dBm 为暂定台架值。天线增益 0 dBi、馈线损耗 0 dB 并计入 1 dB 功率余量时，
估算 EIRP 为 +23 dBm。表中没有配置接受该组合。

`ID_920_923` 说明：Kepmen Kominfo 05/2024 附件（Lampiran）Bab II angka 7 要求网关装有带通滤波器，
在 915 和 925 MHz 处的抑制大于 50 dB。没有该滤波器的网关不满足该条款。固件记录 `band_filter` 声明，但不检查。
Bab I huruf A angka 3 把网关定义为具有其他技术回传链路的设备，因此仅凭固件中的网关角色，不能说明 26 dBm 限值适用于该板卡。
[部长决定](https://www.postel.go.id/downloads/39/20250208100940-kepmen_2024-05_standar_teknis_perangkat_LPWAN.pdf)

<a name="checks-before-the-radio-starts"></a>

## 射频启动前的检查

`validateConfig` 最后调用 `checkRfCompliance`（[源码](../../src/common/config/rf_compliance.cpp)）。
第一个未通过的检查在 `CONFIG_INVALID` 和 `CONFIG` 的 `validity` 中给出原因。
此时 `RF_PROFILE` 描述内置默认值，并显示与 `validity` 相同的原因。
`validateConfig` 先按板卡检查记录的频率和功率，因此超出板卡范围的值在配置检查之前就报告
`invalid_frequency` 或 `invalid_tx_power`。

| 顺序 | 检查 | 原因 |
|---:|---|---|
| 1 | 记录指定了配置 | `rf_profile_missing` |
| 2 | 本固件包含该配置 | `rf_profile_unknown` |
| 3 | 修订号与配置表一致 | `rf_profile_revision` |
| 4 | 天线增益 −10.0 至 30.0 dBi，馈线损耗 0 至 30.0 dB | `invalid_antenna_gain`、`invalid_feeder_loss` |
| 5 | 配置频段与板卡 902–928 MHz 频段重叠 | `rf_band_outside_board` |
| 6 | 配置不要求跳频或 LBT | `rf_hopping_required`、`rf_lbt_required` |
| 7 | 配置的每项限值均已核实 | `rf_profile_not_verified` |
| 8 | 125 kHz 信道位于配置频段和板卡频段内 | `rf_channel_not_permitted` |
| 9 | 信道宽度允许 | `rf_bandwidth_not_permitted` |
| 10 | 请求功率 + 1.0 dB，再加适用的天线降额，不超过传导限值 | `rf_conducted_power_exceeds_limit` |
| 11 | 请求功率 + 1.0 dB + 天线增益 − 馈线损耗不超过本角色的 EIRP 限值 | `rf_eirp_exceeds_limit` |
| 12 | 最长报文，即 SF9 下 237 B 的 Beacon（1.168 秒），不超过各驻留和占空比限值 | `rf_dwell_exceeds_limit`、`rf_duty_cycle_below_one_packet` |

1.0 dB 余量是暂定假设，传导功率未实测（NOT MEASURED）。应换成
[台架验证](BENCH_RUNBOOK.md#validate-the-radio-on-the-bench)测得的最大超出量。

<a name="schedule-feasibility"></a>

## 调度可行性

启动时检查带一个时隙、一个 ACK 位和一个标签回显的 Beacon，以及载荷达到上限、最高 SF 的 DATA。
网关和客户端分别检查包空口时间加 2 s 看门狗预留。准入错误为
`schedule_invalid_network`、`schedule_gateway_frame_exceeds_access_rule` 或
`schedule_client_frame_exceeds_access_rule`。

<a name="airtime-accounting"></a>

## 空口时间核算

`RadioDriver::transmit` 是通往 SET_TX 的唯一路径。它先询问
[空口时间账户](../../src/common/radio/airtime_accountant.h)，因此所有报文都计入，包括在后续帧中重发的 DATA。
被拒绝的发射返回 `txAirtimeRefused`，链路记录 `airtime_refused`，射频不受影响。

- **限值。** 配置为每个角色给出最多两项限值：占空比窗口内的发射时间，以及驻留窗口内的信道占用。
- **令牌桶。** 窗口长于一分钟时，账户按恒定速率 $`(D-b)/H`$ 累积空口时间，$`D`$ 为窗口 $`H`$ 内的限额，最多存 $`b`$，即本角色最长报文的空口时间加 2 秒发射看门狗时间。
  每个报文在开始前全额计入。速率为偏快的时钟留 100 ppm 余量。因此无论复位多少次，任一窗口内的空口时间都不超过 $`D`$。[证明（英文）](../research/README.md#airtime-account)
- **滚动账户。** 窗口更短的驻留规则，或限额小于 $`b`$ 时，使用 64 个桶。报文计入其结束时刻所在的桶，求和取 65 个桶，因此可能提前拒绝发射。
- **预留时间。** 发送报文前，驱动预留其标称空口时间和 2 秒发射看门狗时间。确认报文没有开始发射时，退回预留。
- **计入时间。** 收到 TX_DONE 并进入待机后，驱动计入从启动调用到待机的时间，下限为标称空口时间，上限为预留时间。
  超时或发射状态不确定时，保留全部预留，因此 `tx_us` 中每个这样的报文最多可含 2 秒并未发射的时间。实际射频时长未实测（NOT MEASURED，ADR-094）。
- **帧。** 网关为一个 Beacon 准入，客户端为一个 DATA 准入，各加 2 s 看门狗预留。
  时间不足时网关跳过该网格点，客户端保留记录。每个报文发送时，账户仍会检查。
- **复位。** 复位会丢失历史。令牌桶从空开始，第一个报文要等到累积出其空口时间和 2 秒预留。
  1 % 时，满长 Beacon 需 347 秒，SF7 至 SF10 的 32 B DATA 需 233 至 311 秒。滚动账户启动时计入全部限值。
- **更新后的首次启动。** 空口 v8 及更早的镜像核算方式不同。空口 v8 显示同一版本 `0.4.0-alpha.1`，因此须查看 `STATUS` 中的 `protocol`。这类板卡发射过之后，应先让射频静默一个窗口，再让新固件发射。

`AIRTIME` 行报告计入的时间（`tx_us`）、已开始帧的最坏发射时间（`reserved_tx_us`）、其日程时间（`calendar_us`）、
`refused`、`frames_deferred`、`available_us` 和 `airtime_wait`。显示屏显示 `AIR WAIT`。
没有可用空口时间时，`RF_PROFILE` 仍可能显示 `tx_allowed=1`。

<a name="beacon-pacing"></a>

## Beacon 节拍

空口时间为 $`T_B`$ 的 Beacon 每 $`\lceil T_B H/((D-b)T_{\mathrm{f}})\rceil`$ 个 7.5 s 的帧可发一次，且最多每 2 帧一次。其中 $`H`$ 含 100 ppm 余量。使用滚动账户时，$`H`$ 为窗口本身，$`b`$ 为 2 s 预留，两个限额中取较严者。
网关在满足该条件的跨度中选择。[跨度的选择](SCHEDULED_LINK.md#slot-selection)

**ANALYTICAL。** 1 小时内 1 %，确认的时隙数与表内时隙数相同，无开放接收、无回显（[`model_span_frame.py`](../../tools/model_span_frame.py)）：

| 表项 | 表内时隙 | Beacon | 空口时间 | 最短跨度（帧） | 时间 | 1 小时内的时隙 |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 1 | 116 B | 615.4 ms | 9 | 67.5 s | 53 |
| 8 | 8 | 126 B | 676.9 ms | 10 | 75.0 s | 384 |
| 16 | 16 | 137 B | 717.8 ms | 11 | 82.5 s | 688 |
| 32 | 32 | 159 B | 820.2 ms | 12 | 90.0 s | 1,280 |
| 48 | 48 | 182 B | 922.6 ms | 14 | 105.0 s | 1,632 |
| 64 | 64 | 204 B | 1025.0 ms | 15 | 112.5 s | 2,048 |
| 16 | 64 | 155 B | 799.7 ms | 12 | 90.0 s | 2,560 |
| 32 | 128 | 196 B | 984.1 ms | 15 | 112.5 s | 4,096 |

最后两行的表项重复，每项分配四个时隙。237 B 的 Beacon 在 1 % 时需 18 帧，在 0.5 % 时需 38 帧。因此，低于约 0.6 % 时，32 帧的最长跨度后可有停顿。客户端也受自身空口时间限制。1 % 时，SF10 下每小时可发 38 个 32 B 或 29 个 64 B 的 DATA。空口时长未测量（NOT MEASURED）。

<a name="control-and-data-coverage"></a>

## 控制与 DATA 覆盖

Beacon 使用 SF9，DATA 使用 SF7 至 SF10。下表采用 SF 规则的假定解调门限
（SF7 至 SF10 为 −7.5、−10、−12.5 和 −15 dB），并假定两端接收机相同。

| 报文 | 方向 | 相对 SF10 DATA 的余量，EIRP 相同 | `ID_920_923` 下取 EIRP 限值 |
|---|---|---:|---:|
| SF10 的 DATA | 客户端到网关 | 0 dB | 0 dB |
| SF9 的 Beacon | 网关到客户端 | −2.5 dB | +3.5 dB（26 对 20 dBm） |

只有网关的 EIRP 比客户端至少高 2.5 dB 时，SF10 DATA 才能扩大覆盖。EIRP 相同时，覆盖由 Beacon 决定。
Beacon 改用 SF10 时约需 1.8 倍时间。这些门限未在本板卡上测量（NOT MEASURED）。
[衰减测试（英文）](../en/EXPERIMENT_PROCEDURES.md#p6-isolate-control-and-data-loss-with-attenuation)

<a name="timing-budget"></a>

## 时序预算

“暂定”指已写明的假设，应由[台架验证](BENCH_RUNBOOK.md#validate-the-radio-on-the-bench)的测量值替换。

| 项目 | 数值 | 推导 | 状态 |
|---|---:|---|---|
| 签名时间 | 200 ms | P-256 签名实测 121.595 ms（ERR-075）加 50 %，向上取整到 40 ms 的倍数 | 单板一次测量 |
| 验签时间 | 300 ms | 超过签名时间的两倍 | 暂定，NOT MEASURED |
| DATA 加密或解密 | 每侧 40 ms | 最多 113 B 的 AES-CCM | 暂定 |
| 交付应用 | 20 ms | 假定 | 暂定 |
| 射频保护 | 80 ms | 收发切换、中断延迟和漂移 | 暂定 |
| SF 切换提前量 | 20 ms | 射频保护 / 4 | 暂定 |
| Beacon 和 DATA 发射窗口 | 60 ms | 20 ms SF 切换 + 40 ms 加密 | 由暂定项推导 |
| 每个时隙内的处理 | 140 ms | 60 ms 发射 + 40 ms 解密 + 20 ms 交付 + 20 ms SF 切换 | 由暂定项推导 |
| 表内时隙的时钟余量 | 1.5 至 48 ms | 自 Beacon 起所经时间的 2 × 100 ppm，跨度中每帧增加 1.5 ms | 暂定 |
| 开放时隙的时钟余量 | 48 ms，连同处理共 188 ms | 240 s 的 2 × 100 ppm | 暂定 |
| 预留开放时隙另加 | 168 ms | 两个 Beacon 各 60 ms 的发射窗口加 48 ms 时钟余量 | 由暂定项推导 |
| 救援时隙的剩余空间 | 32 B 时为 653.9 ms | 两个预留时隙减去一个含 140 ms 处理时间的 SF10 时隙 | 由暂定项推导 |
| Beacon 之后的间隔 | 340 ms | 300 ms 验签 + 40 ms | 由暂定项推导 |
| 准备下一个 Beacon | 220 ms | 200 ms 签名 + 20 ms SF 切换 | 由暂定项推导 |
| 最后时隙后的帧尾 | 400 ms | 假定 | 暂定 |
| 接收半窗口 | 80 ms | 80 ms + 2 × 40 ms 的一半 | 由暂定项推导 |
| Beacon 在帧网格上的界限 | 80 ms + 间隔的 100 ppm | 60 ms 发射窗口 + 20 ms 时间戳误差；假定的时钟误差 | 暂定 |
| 硬件 TX 超时 | 2 秒 | 最长报文为 1.168 秒的 Beacon | DATA 在构建期检查 |

表内时隙最多在其 Beacon 之后 240 秒，预留开放时隙最多在客户端最近收到的 Beacon 之后 480 秒。完整的时钟余量按两个方向各 100 ppm、240 秒计，预留时隙需要两份余量。救援时隙对同样的误差覆盖 2,400 秒。有时钟估计值时，同一余量可覆盖最长 4 h，具体时限取决于两个 Beacon 的基线时长。[救援余量（英文）](../research/README.md#rescue-slot) · [时钟估计](SCHEDULED_LINK.md#measured-clock)

对下一个 Beacon 的预测漂移覆盖自上次接受 Beacon 以来的每一帧。
检查对该间隔允许 100 ppm，例如 400 秒后为 80 ms + 40 ms。时钟误差更大时，会拒收有效 Beacon，直到时间基准失效。取得[时钟估计值](SCHEDULED_LINK.md#measured-clock)后，时间基准的有效期取 1 h 与救援时限加一帧（7.5 s）中的较长值。

射频为半双工。TX_DONE 或出错之后，链路在下一次循环开始接收，启动失败时在 1 秒后重试。
超过 2 秒超时的发射全额计入。DIO1 中断只保存时间戳。
收发切换、SF 切换、中断延迟、BUSY 时间和漂移均未实测（NOT MEASURED）。
[时隙时序](SCHEDULED_LINK.md#schedule-timing) · [测量步骤（英文）](../en/EXPERIMENT_PROCEDURES.md#p3-check-slot-timing)

<a name="airtime-engine"></a>

## 空口时间计算

[`include/lora_airtime.h`](../../include/lora_airtime.h) 计算空口时间，范围为载荷 0–255 B、SF5–SF12、
SX1262 的十种 LoRa 带宽、CR 4/5–4/8、任意前导长度、CRC 开关、显式或隐式报头，
以及自动（符号不短于 16.384 ms）或强制的低速率优化。计算依据 SX1261/2 数据手册第 6.1.4 节和 AN1200.13，
SF5 和 SF6 使用 6.25 个同步符号且不含“+8”项。每种带宽都是 500 kHz 除以整数，因此结果均为整微秒。

主机上有两项独立计算作为核对：

- `tools/lora_airtime.py` 使用有理数运算，在 3,932,160 个点上一致：SF5–SF12、10 种带宽、CR 4/5–4/8、
  前导 1、8、12 和 65535、CRC、报头、三种优化模式和 0–255 B（摘要 `0xCE7D839B6343B31C`）。
- RadioLib 7.8.1 在 327,680 个用例的网格中，于 31.25、62.5、125、250 和 500 kHz 下一致。其余五种带宽下
  RadioLib 对符号时间取整，最大差值为 7.8 kHz 下的 359,730 µs。固件只用 125 kHz。
  [日志](../../logs/test/iteration-054-rf-airtime-airtime-crosscheck.log)

<a name="sources"></a>

## 出处

文件于 2026-12-12 从监管机构或标准组织取得，并于 2026-12-26 与本页再次核对。印度尼西亚的部长决定为扫描件，表格内容从页面图像读取。
2026-12-26 未能打开 EUR-Lex 页面，其第 48 项和一小时占空比定义改与修订决定 (EU) 2025/105 的文本核对。
2026-12-31 表中所有文件（包括 EUR-Lex 页面）均可打开，限值与表格一致。

| 配置 | 限值 | 文件与条款 |
|---|---|---|
| `ID_920_923` | 频段、信道宽度、EIRP、占空比 | Keputusan Menteri Komunikasi dan Informatika Nomor 05 Tahun 2024, Lampiran, Bab II angka 6, Tabel 1 nomor 2：End Node/SS ≤ 100 mW EIRP，Gateway/BS ≤ 400 mW EIRP，≤ 250 kHz，Uplink ≤ 1 %，Downlink ≤ 1 %。[postel.go.id](https://www.postel.go.id/downloads/39/20250208100940-kepmen_2024-05_standar_teknis_perangkat_LPWAN.pdf) |
| `ID_920_923` | 占空比统计窗口 | 同一决定，Bab III angka 3 huruf c 引用 ETSI EN 300 220-1。V3.1.1 (2017-02) 第 5.4.1 和 5.4.2 条：除非另有规定，为 1 小时。[etsi.org](https://www.etsi.org/deliver/etsi_en/300200_300299/30022001/03.01.01_60/en_30022001v030101p.pdf) |
| `ID_920_923` | 类别许可 | PM 2/2023 Pasal 11 要求使用满足技术标准的已认证设备。PM 2/2025 Pasal I angka 2 替换附件，Lampiran II bagian II nomor 2 保留 920–923 MHz 一行。[PM 2/2023](https://jdih.komdigi.go.id/storage/files/1683195383-Salinan_PM_Kominfo_Nomor_2_Tahun_2023_Tanpa_Paraf_TTE.pdf) · [PM 2/2025](https://www.postel.go.id/downloads/40/20250208094700-permen_2025-02_perubahan_PM_Izin_Kelas_BN.pdf#page=12) |
| `US_FCC_15_249` | 频段、场强 | 47 CFR (10-1-25 Edition) 15.249(a) 和 (c)：902–928 MHz，3 m 处 50 mV/m。远场中 EIRP = (E·d)²/30 = 0.75 mW = −1.25 dBm，向下取整为 −1.3 dBm。该换算不是法规原文，合规以场强测量为准。[§ 15.249](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-249.pdf) |
| `US_FCC_15_249` | 其他限值 | § 15.249 未单独规定信道宽度、传导功率、驻留、占空比、跳频或先听后说（LBT）限值。§ 15.249(d) 规定带外发射。两种美国方案的设备授权：[§ 15.201](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-201.pdf)(b) |
| `US_FCC_15_247_FHSS` | 信道数、驻留、宽度、功率、天线 | § 15.247(a)(1)(i)：20 dB 带宽小于 250 kHz 时，至少 50 个信道，20 秒内每信道 0.4 秒；250 kHz 至 500 kHz 时，至少 25 个信道，10 秒内 0.4 秒。§ 15.247(b)(2) 和 (b)(4)：至少 50 个信道时传导功率 1 W，天线增益超过 6 dBi 时逐 dB 降低。[§ 15.247](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-247.pdf) |
| `EU_868_SRD` | 频段、功率、接入 | 欧盟决定 2006/771/EC 附件表 2 第 48 项：868–868.6 MHz、25 mW ERP，以及 1 小时内 1 % 占空比方案。按偶极子增益 2.15 dB 换算，25 mW ERP 为 16.1 dBm EIRP，向下取整。[EUR-Lex](https://eur-lex.europa.eu/legal-content/EN/TXT/?uri=CELEX:02006D0771(01)-20250123) |

**ANALYTICAL。** SF9 的 237 B Beacon 用时 1.168 秒。SF10 的 113 B DATA 用时 1.108 秒。
两者均超过 § 15.247(a)(1)(i) 的 0.4 秒，因此仅靠跳频也不能使其获准。§ 15.247(a)(2) 的数字调制方案要求
实测 6 dB 带宽至少 500 kHz，BW125 不满足。
