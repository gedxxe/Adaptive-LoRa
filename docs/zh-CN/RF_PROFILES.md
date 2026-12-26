# 区域射频配置与空口时间

[首页](../../README.zh-CN.md) · [配置](CONFIGURATION.md) · [协议](SCHEDULED_LINK.md) · [烧录与现场测试](BENCH_RUNBOOK.md) · [English](../en/RF_PROFILES.md)

每条角色记录都指定一个区域射频配置。射频启动前，固件按该配置和板卡检查记录；运行中把每次发射计入该配置的
接入规则；若规则容不下网络的帧，固件拒绝启动。没有有效配置的记录使射频保持关闭，板卡报告原因。

这些检查只应用下表列出的限值，并不证明合规。型式认证、杂散发射、站点许可条件和实际天线仍由运营方负责。
发射前请核对站点允许的频率、EIRP 和空口占用。

<a name="profiles"></a>

## 区域配置

固件中的配置表为 [`include/regional_profiles.h`](../../include/regional_profiles.h)，表版本为 1。
[`tools/regional_profiles.py`](../../tools/regional_profiles.py) 镜像该表并给出每项限值的出处，
[一致性检查](../../tools/check_consistency.py)比较两者。限值变化时配置修订号加一；记录引用旧修订号时射频保持关闭。

| 配置 | 频段 | 信道宽度 | EIRP，网关 / 客户端 | 传导功率 | 占空比 | 其他规则 | 依据 | 本板卡上的固件结果 |
|---|---|---|---|---|---|---|---|---|
| `ID_920_923` | 920–923 MHz | ≤ 250 kHz | 26 dBm / 20 dBm | — | 每台发射设备 1 %，统计 1 小时 | 法令要求网关装有滤波器，在 915 和 925 MHz 处抑制 > 50 dB | 已核实 | 固件检查全部通过时发射。记录滤波器声明。 |
| `US_FCC_15_249` | 902–928 MHz | 信道位于频段内 | −1.3 dBm / −1.3 dBm | — | — | 3 m 处场强 50 mV/m | 已核实 | 全部检查通过时发射 |
| `US_FCC_15_247_FHSS` | 902–928 MHz | ≤ 500 kHz（20 dB） | 36 dBm / 36 dBm（推导值） | 30 dBm，按天线增益降额 | — | 50 信道方案，20 dB 带宽小于 250 kHz 时，20 秒内每信道 ≤ 0.4 秒 | 已核实 | `rf_hopping_required`：固件只用一个信道 |
| `EU_868_SRD` | 868.0–868.6 MHz | 信道位于频段内 | 16.1 dBm / 16.1 dBm（推导值） | — | 1 小时内 1 % | 选择占空比方案 | 已核实 | `rf_band_outside_board`：不在 902–928 MHz 射频版本内 |

印度尼西亚 LPWAN 规定推动了区域配置系统的设计。没有任何配置是全球默认值：每条记录必须指定一个。

固件记录网关滤波器声明，但不强制执行滤波器要求。未安装所需滤波器的站点不符合
Kepmen Kominfo 05/2024 附件第二章第 7 条。报告此类配置的论文不得声称符合该条款。

### 暂定台架设置与部署

915.0 MHz、+22 dBm 是供获准台架使用的板卡默认值。天线增益为 0 dBi、馈线损耗为 0 dB 时，
加 1 dB 暂定余量后估算 EIRP 为 +23 dBm。两个角色在这些设置下均无法通过任何一项区域配置。
`ID_920_923` 拒绝该信道，`US_FCC_15_249` 超出其 −1.3 dBm 估算门限 24.3 dB。
FHSS 要求跳频，欧盟配置则需要 868 MHz 射频版本。

- `ID_920_923` 适用印尼已认证的非蜂窝 LPWAN 设备类别许可。部署须满足认证频段、功率和占空比，并核实两个设备角色与网关滤波器。技术标准附件第一章 A.3 中的网关定义包含回传。固件角色名称不能证明设备符合该定义。
- `US_FCC_15_249` 以场强为限。固定 125 kHz 信道可用于满足辐射功率、基波、谐波和带外发射要求，并取得适用设备授权的部署。
- `US_FCC_15_247_FHSS` 对应至少 50 个跳频信道的方案。部署须满足跳频序列、信道间隔、接收同步、每信道占用时间、功率及发射限值。SF9 的 237 B Grant（1.168384 秒）和 SF10 的 112 B DATA（1.107968 秒）各自超过 0.4 秒。仅增加跳频仍无法传送这些报文。数字调制条款另有至少 500 kHz 的**实测 6 dB 带宽**及功率谱密度、发射要求，固定 BW125 无法采用。此固件未提供数字调制配置。
- `EU_868_SRD` 采用欧盟统一的非特定短距离设备占空比方案。部署需要 868 MHz 射频版本，并满足适用的成员国实施规则和设备符合性要求。

`US_FCC_15_247_FHSS` 与 `EU_868_SRD` 升至修订 2。上述配置的修订 1 记录会被拒绝，原因是
`rf_profile_revision`。记录仍为格式 3，`ID_920_923` 和 `US_FCC_15_249` 保持修订 1。
§ 15.249 表项去掉冗余的 500 kHz 数字，以反映该条未单独规定信道宽度上限。固定 BW125 的角色记录
准入条件和历次采集结果的评分均保持一致。

<a name="sources"></a>

### 出处

2026-12-12 从监管机构或标准组织自己的出版物取得。

| 配置 | 限值 | 文件与条款 |
|---|---|---|
| `ID_920_923` | 频段、信道宽度、各角色 EIRP、各方向占空比 | Keputusan Menteri Komunikasi dan Informatika Nomor 05 Tahun 2024 tentang Standar Teknis Perangkat Telekomunikasi Low Power Wide Area Network Nonseluler，2024 年 1 月 3 日颁布，Lampiran, Bab II angka 6, Tabel 1 nomor 2：End Node/SS ≤ 100 mW EIRP，Gateway/BS ≤ 400 mW EIRP，≤ 250 kHz，Uplink ≤ 1 %，Downlink ≤ 1 %。[postel.go.id](https://www.postel.go.id/downloads/39/20250208100940-kepmen_2024-05_standar_teknis_perangkat_LPWAN.pdf) |
| `ID_920_923` | 网关带通滤波器 | 同一决定，Lampiran, Bab II angka 7 要求使用内置或外置滤波器，在 915 MHz 和 925 MHz 处带外抑制 > 50 dB。 |
| `ID_920_923` | 占空比统计窗口 | 同一决定，Lampiran, Bab III angka 3 huruf c 规定占空比按 ETSI EN 300 220-1 测量。ETSI EN 300 220-1 V3.1.1 (2017-02) 第 5.4.1 和 5.4.2 条：除非另有规定，观测时长为 1 小时。[etsi.org](https://www.etsi.org/deliver/etsi_en/300200_300299/30022001/03.01.01_60/en_30022001v030101p.pdf) |
| `ID_920_923` | 类别许可 | PM 2/2023 Pasal 11 ayat (1)–(4) 要求满足技术标准和适用的运行条件。PM 2/2025 Pasal I angka 2 替换附件。新 Lampiran II bagian II nomor 2 保留 920–923 MHz 的 EIRP、信道宽度和占空比限值，未规定额外的传导功率、驻留、跳频或先听后说限制。[PM 2/2023](https://jdih.komdigi.go.id/storage/files/1683195383-Salinan_PM_Kominfo_Nomor_2_Tahun_2023_Tanpa_Paraf_TTE.pdf) · [PM 2/2025](https://jdih.komdigi.go.id/produk_hukum/view/id/949) |
| `US_FCC_15_249` | 频段、基波场强、测量距离 | 47 CFR Ch. I (10-1-25 Edition) 15.249(a) 和 (c)：902–928 MHz，3 m 处 50 mV/m。[govinfo.gov](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-249.pdf) |
| `US_FCC_15_249` | EIRP | 推导值，并非法规原文：远场中 EIRP = (E·d)²/30 = 0.75 mW = −1.25 dBm，向下取整为 −1.3 dBm。合规以场强测量为准。 |
| `US_FCC_15_249` | 发射与信道接入 | § 15.249(a)、(c)–(e) 规定场强及发射限值，未规定额外的信道宽度、传导功率、驻留、占空比、跳频或先听后说限制。§ 15.249(d) 对非谐波带外发射采用低于基波 50 dB 或达到 § 15.209 限值两者中所需的较小衰减。两种美国方案均应按 § 15.201(b) 核实设备授权。[§ 15.249](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-249.pdf) · [§ 15.201](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-201.pdf) |
| `US_FCC_15_247_FHSS` | 信道数、驻留、宽度、功率、天线 | § 15.247(a)(1)(i) 规定 902–928 MHz，实测 20 dB 带宽小于 250 kHz 时须至少使用 50 个信道，20 秒内每信道占用不超过 0.4 秒。250–500 kHz 方案须至少使用 25 个信道，10 秒内每信道不超过 0.4 秒。§ 15.247(b)(2)、(b)(4) 规定至少 50 个信道时传导功率上限为 1 W（少于 50 个时为 0.25 W），天线增益超过 6 dBi 时按超出量逐 dB 降额。这一方案无额外占空比或先听后说限制。§ 15.247(a)(1)、(g)–(h) 规定跳频运行；§ 15.247(a)(2)、(b)(3)、(d)、(e) 规定数字调制的带宽、功率、发射及功率谱密度。[§ 15.247](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-247.pdf) |
| `EU_868_SRD` | 频段、功率和信道接入 | 欧盟决定 2006/771/EC 附件表 2 第 48 项给出 868–868.6 MHz、25 mW ERP 及 1 % 占空比方案。附件的占空比定义采用连续 1 小时观测窗口。第 48 项未规定额外的信道宽度、传导功率、跳频或驻留限制。按偶极子增益 2.15 dB 换算，25 mW ERP 向下取整为 16.1 dBm EIRP。[EUR-Lex](https://eur-lex.europa.eu/legal-content/EN/TXT/?uri=CELEX:02006D0771(01)-20250123) |

印度尼西亚的部长决定为扫描件，表格内容从页面图像读取。Pasal 11 规定的设备认证不在固件检查范围内。

<a name="checks-before-the-radio-starts"></a>

## 射频启动前的检查

`validateConfig` 最后调用 `checkRfCompliance`（[源码](../../src/common/config/rf_compliance.cpp)）。第一个未通过的
检查给出原因，出现在 `CONFIG_INVALID`、`CONFIG` 和 `RF_PROFILE` 中。

| 顺序 | 检查 | 原因 |
|---:|---|---|
| 1 | 指定了区域配置 | `rf_profile_missing` |
| 2 | 本固件包含该配置 | `rf_profile_unknown` |
| 3 | 记录的修订号与配置表一致 | `rf_profile_revision` |
| 4 | 天线增益 −10.0 至 30.0 dBi，馈线损耗 0 至 30.0 dB | `invalid_antenna_gain`、`invalid_feeder_loss` |
| 5 | 配置频段与板卡 902–928 MHz 射频版本重叠 | `rf_band_outside_board` |
| 6 | 不要求固件无法实现的跳频或载波侦听 | `rf_hopping_required`、`rf_lbt_required` |
| 7 | 配置的每项限值均已核实 | `rf_profile_not_verified` |
| 8 | 整个 125 kHz 信道位于配置频段和板卡频段内 | `rf_channel_not_permitted` |
| 9 | 信道宽度允许 | `rf_bandwidth_not_permitted` |
| 10 | 请求功率在 −9 至 22 dBm 内，加 1.0 dB 余量并计入适用的天线降额后满足传导限值 | `invalid_tx_power`、`rf_conducted_power_exceeds_limit` |
| 11 | 请求功率 + 1.0 dB + 天线增益 − 馈线损耗 ≤ 本角色 EIRP 限值 | `rf_eirp_exceeds_limit` |
| 12 | 最长报文（SF9 下 237 B 的 Grant，1.168 秒）不超过驻留和占空比限值 | `rf_dwell_exceeds_limit`、`rf_duty_cycle_below_one_packet` |

请求功率上的 1.0 dB 余量是暂定的保守假设，并非实测值，应换成[台架验证](BENCH_RUNBOOK.md#validate-the-radio-on-the-bench)
测得的最大超出量。之后网关还会按接入规则检查网络（[调度可行性](#schedule-feasibility)）。

<a name="airtime-engine"></a>

## 空口时间计算

[`include/lora_airtime.h`](../../include/lora_airtime.h) 覆盖 SX1262 的全部 LoRa 参数：载荷 0–255 B、SF5–SF12、
7.8 至 500 kHz 的十种带宽、CR 4/5–4/8、任意前导长度、CRC 开关、显式或隐式报头，以及自动（符号 ≥ 16.384 ms）
或强制的低速率优化。计算依据 SX1261/2 数据手册第 6.1.4 节和 AN1200.13，包括 SF5、SF6 的 6.25 个同步符号和
不含“+8”项。SX1262 的每种带宽都是 500 kHz 除以整数，因此符号时间 2^(SF+1)·d µs 及结果均为整微秒。协议的
`airAtSf` 现在调用该计算；本机测试证明，在 SF7–SF10、0 至 255 B 的每个长度上，它等于调度修订 2 的闭式公式，
日程表数值不变。

依据（均为主机计算）：

- 独立编写、使用精确有理数运算的 `tools/lora_airtime.py` 与该计算在 3,932,160 个网格点上一致：SF5–SF12 × 10 种带宽
  × CR 4/5–4/8 × 前导 1、8、12、65535 × CRC × 报头 × 三种 LDRO 模式 × 0–255 B（网格摘要 `0xCE7D839B6343B31C`）。
- `tools/radiolib_airtime_crosscheck.py` 原样编译 RadioLib 7.8.1 中 `SX126x::calculateTimeOnAir` 的 LoRa 分支。在
  327,680 个用例中，31.25、62.5、125、250 和 500 kHz 下与本计算完全相同。7.8、10.4、15.6、20.8 和 41.7 kHz 下，
  RadioLib 使用调用者给出的近似带宽并把符号时间截断为整微秒，最大差值为 7.8 kHz 下的 359,730 µs。固件只用
  125 kHz。[日志](../../logs/test/iteration-054-rf-airtime-airtime-crosscheck.log)
- 已知值：SF12、BW125、10 B 为 991.232 ms；最长 DATA 报文（SF10 下 112 B）为 1.108 秒。

<a name="airtime-accounting"></a>

## 空口时间核算

`RadioDriver::transmit` 是通往 SET_TX 的唯一路径，它在操作射频前先询问
[`AirtimeAccountant`](../../src/common/radio/airtime_accountant.h)。因此 Beacon、Request、Grant、DATA、ACK 位图、
重传、恢复发射、控制台 `probe`（它排入一份普通 DATA 样本）以及今后的任何调试或管理帧都会计入。被拒绝的发射
返回 `txAirtimeRefused`，链路记录 `airtime_refused`，射频不受影响。

- **规则。** 区域配置为每个角色给出最多两条规则：占空比（每个统计窗口的上限）和信道驻留（每个窗口内的占用）。
  每条规则限定任意窗口内的发射时间上限。
- **滑动窗口。** 核算器每个窗口保留 64 个桶，每次发射计入其结束时刻所在的桶，求和时取 65 个桶。因此总和覆盖
  以当前时刻结束的每个窗口，最多多算一个桶（1 小时窗口为 56.25 秒）。核算器按发射开始时的窗口检查整个新报文，
  即使旧桶在发射期间过期也如此。发射完成或超过预计结束时刻之前，待确认的用量单独保存，不写入环形桶。
  退回因错过发射期限而取消的用量时，仍在窗口内的旧用量得以保留。
- **计入时间。** 进入待机或执行 SET_TX 前，驱动预留标称空口时间与现有的 2 秒发射看门狗时间。发射前待机失败或确认在
  SET_TX 前已过期时，全额退回。收到 TX_DONE 并成功进入待机后，按截至待机的时间计费，下限为标称空口时间，
  上限为预留额。这段时间包括软件和中断延迟。超时或发射状态不确定时，在恢复期间保留全额；待确认结束时间
  至少为启动调用返回后一个硬件超时周期。该机制约束软件记账；射频包络时长仍为 NOT MEASURED（ADR-094）。
- **实际与预留时间。** `tx_us` 统计已计入的发射时间，`reserved_tx_us` 统计链路已准入帧的最坏发射时间，
  `calendar_us` 统计这些帧占用的日程时间。`AIRTIME` 连同 `refused` 和 `frames_deferred` 报告三者。
  预算用尽时，`RF_PROFILE` 仍可能显示 `tx_allowed=1`。统计实际发出的机会前，查看 `AIRTIME` 的 `available_us` 和发射结果。
  `airtime_wait` 显示当前等待状态，OLED 显示 `AIR WAIT`。
- **帧准入。** 发送 Beacon 前，网关为选择器将要组成的分组预留 Beacon、Grant 和四个位图；发送 Request 前，客户端
  预留 Request 和四次 SF10 DATA 尝试。帧准入时额外检查一个发射看门狗周期的额度。每个报文仍单独准入，
  包括前序报文超过标称时间的情况。预算不足时网关跳过当前格点，在下一帧重新检查。客户端暂不发送 Request，样本保留在队列中。
- **复位。** 复位会丢失历史记录，板卡也没有断电后仍运行的时钟。因此核算器在启动时计入完整限值，相当于复位前刚用完
  全部预算。在 1 小时占空比下，复位后板卡静默至少 3600 秒，最多 3656.25 秒，具体取决于桶的对齐。持久化记录只有在
  对预算做有界的预写并配合断电后仍运行的时钟时才能缩短该等待；本固件两者都没有，因此不声称更短的等待。

<a name="schedule-feasibility"></a>

## 调度可行性

启动时固件按两个角色的规则检查网络（`scheduleFeasibility`）。n 个客户端分组的网关帧需要 `gatewayFrameTxUs(n)`
的发射时间，客户端帧需要 `clientFrameTxUs(ceiling)`。任一帧加上一个发射看门狗预留后超过规则限值时，板卡停留在配置模式，原因为
`schedule_gateway_frame_exceeds_access_rule` 或 `schedule_client_frame_exceeds_access_rule`。否则 `SCHEDULE_CONFIG`
报告最坏标称帧发射时间、保留可复用额度后的网关帧数及两个角色的均匀格点间隔。
网关上限按登记规模及配置载荷上限，以 SF7 DATA 和 SF9 Request 在 15 秒日程内可容纳的最大名单计算。
更高的扩频因子或提升后的 Request 扩频因子均不会扩大名单。
以微秒计，帧数为 $`N_{\mathrm{tx}}=\lfloor(A_{\mathrm{lim}}-T_{\mathrm{wd}})/T_{\mathrm{tx}}\rfloor`$。
间隔将 $`(65\,\lceil T_{\mathrm{win}}/64\rceil+T_{\mathrm{frame}})/N_{\mathrm{tx}}`$ 向上取整到格点，
给前一帧的最后一笔用量留出过期时间。看门狗额度不重复计为空口用量。

运行 `python tools/regional_profiles.py` 可离线生成 JSON 合规报告。报告按角色和 SF 给出每小时名义请求发射时间、
每帧预留上限，以及相对占空比或驻留限值的余量。载荷上限为 64 B、周期为 15 秒时，节流前全 SF7 网关的请求为
891.126 秒/小时，SF10 客户端为 1241.088 秒/小时。相对 36 秒/小时限值，余量分别为 −855.126 和 −1205.088 秒/小时。
EIRP、天线增益、占用带宽及发射指标均为 NOT MEASURED。

当前 `python tools/model_multiclient.py --regulatory` 同时报告标称估计及按标称报文用量计算的保守均匀间隔。
两者均不能证明交付 SLA。[八小时容量上界](../research/DUTY_LIMITED_MODE.md#iteration-077-eight-hour-capacity-bound)
说明单网关面对 128 个 SF10 客户端时无法保证该期限。下表保留历史标称比较。
[日志](../../logs/test/iteration-056-models.log)

| 登记客户端 | DATA SF | 每轮帧数 | 每轮网关发射 | `US_FCC_15_249` 服务间隔 | `ID_920_923` 服务间隔 |
|---:|---|---:|---:|---:|---:|
| 1 | SF7 | 1 | 3.426 秒 | 15 秒 | 450 秒 |
| 8 | SF7 | 3 | 11.037 秒 | 45 秒 | 1,104 秒 |
| 8 | SF7–SF10 | 5 | 17.684 秒 | 75 秒 | 1,768 秒 |
| 8 | SF10 | 8 | 27.410 秒 | 120 秒 | 2,741 秒 |
| 32 | SF7 | 11 | 40.741 秒 | 165 秒 | 4,074 秒 |
| 128 | SF7 | 43 | 159.558 秒 | 645 秒 | 15,956 秒 |
| 128 | SF7–SF10 | 65 | 234.322 秒 | 975 秒 | 23,432 秒 |
| 128 | SF10 | 128 | 438.567 秒 | 1,920 秒 | 43,857 秒 |

载荷为 32 B。只登记一个客户端时，受限于客户端自身预算：最坏帧（一个 Request 加四次 DATA，均为 SF10）需要 4.188 秒，
每小时可容纳 8 帧。`ID_920_923` 下每次复位后最多另加 3,656.25 秒。网关控制发射占主导，因此载荷上限对结果影响很小：
128 个 SF7 客户端在 16、32、64 B 下的服务间隔均为 15,956 秒。

部署检查使用均匀间隔。`ID_920_923` 下单个 SF10 客户端、载荷 16 B 的标称估计为 360 秒，
规划间隔为 420 秒，因此拒绝 360 秒目标。其他被板卡拒绝的区域配置仍报告固件原因。

<a name="control-plane-options"></a>

## 控制面方案

网关的签名控制帧占其发射时间的主体。下表针对 `ID_920_923` 下 128 个 SF7 客户端、32 B 载荷量化各方案。均未实现，
因为每个方案要么削弱保障，要么改变空口格式。

| 方案 | 最坏网关帧发射 | 历史标称服务间隔 | 后果 |
|---|---:|---:|---|
| 现状：Beacon、Grant 和四个签名位图 | 4.594 秒 | 15,956 秒 | — |
| 两轮重传，三个位图 | 3.917 秒 | 13,486 秒 | 少一轮重传；改变空口和日程（调度修订） |
| 一轮重传，两个位图 | 3.240 秒 | 11,015 秒 | 少两轮重传；丢包时交付率更低 |
| 32 B 签名代替 64 B | 3.734 秒 | 12,249 秒 | 没有 128 位安全强度的标准签名只有 32 B；共享 MAC 会让任一客户端伪造网关反馈 |
| 每个 64 B 载荷含四份 16 B 样本 | 4.594 秒 | 每个载荷 15,956 秒，每份样本 3,989 秒 | 应用层合并；固件不变 |
| 更长的超帧 | 不变 | 不变 | 在占空比限制下，帧率已由预算决定 |

在应用载荷中合并样本是唯一不触及认证、可靠性或空口格式、又能缩短单份样本间隔的方案。

<a name="control-and-data-coverage"></a>

## 控制与 DATA 覆盖

Beacon、Grant 和位图使用 SF9。自调度修订版 3 起，DATA SF 为 SF10 的客户端以 SF10 发送 Request。
对于连续两个轮次没有有效 Request 的登记位置，网关也开放 SF10 请求时隙；该时隙收到 Request 后保持八个
轮次，供 SF 策略逐级上调（ADR-070、ERR-102）。按 SF 策略的暂定解调门限（SF7 −7.5 dB、SF8 −10 dB、
SF9 −12.5 dB、SF10 −15 dB SNR）且两端接收机相同，各报文的链路余量相对 SF10 DATA 的差值为：

| 报文 | 方向 | 相对 SF10 DATA 的余量，EIRP 相同 | `ID_920_923` 下取 EIRP 限值 |
|---|---|---:|---:|
| SF10 客户端或无请求位置的 Request（SF10） | 客户端到网关 | 0 dB | 0 dB |
| SF7–SF9 客户端的 Request（SF9） | 客户端到网关 | 不低于其 DATA 的余量 | 不低于其 DATA 的余量 |
| Beacon、Grant、位图（SF9） | 网关到客户端 | −2.5 dB | +3.5 dB（26 dBm 对 20 dBm） |

上行控制现在具有其所调度 DATA 的余量，只能以 SF10 到达的客户端也可入网。下行控制仍为 SF9。在
`ID_920_923` 的 EIRP 限值下，下行比 SF10 DATA 多 3.5 dB 余量，覆盖范围由 SF10 上行决定。EIRP 相同时
（如 `US_FCC_15_249`），SF9 下行少 2.5 dB 余量并决定覆盖范围；此时 SF10 DATA 在该范围内提供抗衰落余量。
只有网关控制 EIRP 比客户端高 2.5 dB 以上时，SF10 才能扩大覆盖。SF10 控制帧可延伸下行，但一个客户端时
每帧网关控制发射由 3.426 秒增至 6.197 秒，1 % 占空比下服务间隔延长 84 %，因此仍不采用。SF10 的 Request
需 0.739 秒，SF9 为 0.411 秒。这些数值是基于暂定门限的模型值，并非实测。

<a name="timing-budget"></a>

## 时序预算

日程中每个保护时间的推导和标注。“实测”指在 Heltec 板上有记录的测量；“暂定”指已写明的保守假设，仍需按
[台架验证](BENCH_RUNBOOK.md#validate-the-radio-on-the-bench)测量。

| 项目 | 数值 | 推导 | 标注 |
|---|---:|---|---|
| 签名余量 | 200 ms | 网关 P-256 签名实测 121.595 ms（ERR-075）加 50 %，向上取整到 40 ms 的倍数 | 由单板一次测量推导 |
| 验签余量 | 300 ms | 签名时间两倍加余量 | 暂定；客户端验签 NOT MEASURED |
| 每侧对称加密 | 40 ms | ≤ 237 B 的 HMAC 和 AES-CCM | 暂定 |
| 射频保护 | 80 ms | 收发切换、中断延迟和漂移 | 暂定 |
| SF 切换提前量 | 20 ms | 射频保护 / 4 | 暂定 |
| Request 与 DATA 时隙保护 δ | 160 ms | 80 ms + 2 × 40 ms | 由暂定项推导 |
| Request 与 DATA 发射窗口 | 60 ms | 20 ms + 40 ms | 由暂定项推导 |
| 签名控制帧发射窗口 | 220 ms | 20 ms + 200 ms | 推导 |
| 接收半窗 | 80 ms | δ / 2 | 由暂定项推导 |
| 帧尾预留 | 300 ms | — | 暂定 |
| 硬件 TX 超时 | 2 秒 | 最长 DATA 1.108 秒 + 160 ms 保护 < 2 秒，编译期断言 | 计算 |
| 功率余量 | 1.0 dB | 传导功率超出请求功率的量 | 暂定 |
| 核算器多算 | ≤ 1 个桶 | 窗口的 1/64 | 设计界限 |
| 复位后静默 | 窗口至窗口 + 1 个桶 | 1 小时窗口为 3,600 至 3,656.25 秒 | 设计界限 |
| 信标签名提前量 | 220 ms | 签名控制帧发射窗口，在格点之前 | 推导 |
| 信标发射窗口 | 60 ms | Request 与 DATA 发射窗口，在格点之后 | 由暂定项推导 |
| 信标新鲜度界限 | 80 ms + 间隔的 100 ppm | 两次发射窗口的偏差加 SF 切换提前量；假定的时钟误差 | 暂定 |

**漂移。** SX1262 使用 1.8 V TCXO，ESP32-S3 定时器由其晶振驱动；两者在这些板卡上的误差均未测量。每个客户端在每个
Beacon 处重新对时，漂移最多累积一个 15 秒帧。假定相对误差 20 ppm，每帧为 0.3 ms，而接收半窗为 80 ms；漂移超过
5,000 ppm 才会用完半窗。占空比推迟会拉长 Beacon 之间的时间，但不会拉长对时间隔：收不到 Beacon 的客户端在 SF9 上搜索。
信标新鲜度检查（ADR-069）按上述假定值的五倍即 100 ppm，计入自上次接受信标以来的整个间隔：400 秒间隔后为 80 ms + 40 ms。
实际误差更大时会拒收真实信标，直至一小时后锚点失效。相对漂移 NOT MEASURED。

**BUSY 与中断。** 适配层用 RadioLib 准备发射后，若 BUSY 仍为高电平则拒绝发出 SET_TX，而不是在时隙内再次等待。
DIO1 中断服务程序只记录时间戳，驱动在主循环中读取标志。最长 BUSY 时间 NOT MEASURED。

**迟发。** 适配层在准备之后、SET_TX 之前立即检查时隙的发射期限。核算检查在准备之前进行，不使用 SPI。

**接收重启与半双工。** 单个射频一次只做一件事。在 TX_DONE、发射被拒绝或失败、接收出错之后，链路在下一次循环或
1 秒恢复延迟后重新启动接收。被拒绝的发射使射频保持原状态。

**超时。** 超过 2 秒硬件期限的发射以 `txTimeout` 结束，使该帧时序对 SF 策略无效，并全额计入。占空比容不下的帧在
开始时就被推迟，不会中途截断。

**本次迭代的变更。** 发射时间戳改用与射频轮询相同的 64 位单调时钟，因此跨越 2^32 µs（71.6 分钟）的 TX 期限不会回绕。
主机测试未发现其他时序缺陷。实际收发切换、SF 切换、中断延迟和漂移仍为 NOT MEASURED。

[配置](CONFIGURATION.md) · [协议](SCHEDULED_LINK.md) · [保障](../en/ASSURANCE.md)
