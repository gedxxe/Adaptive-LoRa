# 区域射频配置与空口时间

[首页](../../README.zh-CN.md) · [配置](CONFIGURATION.md) · [协议](SCHEDULED_LINK.md) · [烧录与现场测试](BENCH_RUNBOOK.md) · [English](../en/RF_PROFILES.md)

每条角色记录都指定一个区域射频配置。射频启动前，固件按该配置和板卡检查记录，
并按该配置的空口时间限值统计每次发射。没有有效配置时，射频保持关闭。

这些检查不证明合规。型式认证、杂散发射、许可条件和实际天线由运营方负责。
请确认站点允许的频率、EIRP 和空口占用。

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

四行均标为已核实，即每项限值都有下文的出处。表中为固件保存的限值，下文条款可能允许其他组合：
对于 § 15.247，固件把 500 kHz 上限与 50 信道规则一起保存，而法规中该规则适用于小于 250 kHz 的带宽。
每条记录必须指定一个配置，没有默认配置。
记录中的修订号较旧时，射频保持关闭。

板卡默认值 915.0 MHz 和 +22 dBm 为暂定台架值。天线增益 0 dBi、馈线损耗 0 dB 并计入 1 dB 功率余量时，
估算 EIRP 为 +23 dBm。表中没有配置接受该组合。

`ID_920_923` 说明：Kepmen Kominfo 05/2024 附件（Lampiran）Bab II angka 7 要求网关装有带通滤波器，
在 915 和 925 MHz 处的抑制大于 50 dB。没有该滤波器的网关不满足该条款。固件记录 `band_filter` 声明，但不检查。
Bab I huruf A angka 3 把网关定义为具有其他技术回传链路的设备，因此仅凭固件中的网关角色，不能说明 26 dBm 限值适用于该板卡。
[部长决定](https://www.postel.go.id/downloads/39/20250208100940-kepmen_2024-05_standar_teknis_perangkat_LPWAN.pdf)

<a name="sources"></a>

### 出处

文件于 2026-12-12 从监管机构或标准组织取得，并于 2026-12-26 与本页再次核对。印度尼西亚的部长决定为扫描件，表格内容从页面图像读取。
2026-12-26 未能打开 EUR-Lex 页面，其第 48 项和一小时占空比定义改与修订决定 (EU) 2025/105 的文本核对。

| 配置 | 限值 | 文件与条款 |
|---|---|---|
| `ID_920_923` | 频段、信道宽度、EIRP、占空比 | Keputusan Menteri Komunikasi dan Informatika Nomor 05 Tahun 2024, Lampiran, Bab II angka 6, Tabel 1 nomor 2：End Node/SS ≤ 100 mW EIRP，Gateway/BS ≤ 400 mW EIRP，≤ 250 kHz，Uplink ≤ 1 %，Downlink ≤ 1 %。[postel.go.id](https://www.postel.go.id/downloads/39/20250208100940-kepmen_2024-05_standar_teknis_perangkat_LPWAN.pdf) |
| `ID_920_923` | 占空比统计窗口 | 同一决定，Bab III angka 3 huruf c 引用 ETSI EN 300 220-1。V3.1.1 (2017-02) 第 5.4.1 和 5.4.2 条：除非另有规定，为 1 小时。[etsi.org](https://www.etsi.org/deliver/etsi_en/300200_300299/30022001/03.01.01_60/en_30022001v030101p.pdf) |
| `ID_920_923` | 类别许可 | PM 2/2023 Pasal 11 要求使用满足技术标准的已认证设备。PM 2/2025 Pasal I angka 2 替换附件，Lampiran II bagian II nomor 2 保留 920–923 MHz 一行。[PM 2/2023](https://jdih.komdigi.go.id/storage/files/1683195383-Salinan_PM_Kominfo_Nomor_2_Tahun_2023_Tanpa_Paraf_TTE.pdf) · [PM 2/2025](https://www.postel.go.id/downloads/40/20250208094700-permen_2025-02_perubahan_PM_Izin_Kelas_BN.pdf#page=12) |
| `US_FCC_15_249` | 频段、场强 | 47 CFR (10-1-25 Edition) 15.249(a) 和 (c)：902–928 MHz，3 m 处 50 mV/m。远场中 EIRP = (E·d)²/30 = 0.75 mW = −1.25 dBm，向下取整为 −1.3 dBm。该换算不是法规原文，合规以场强测量为准。[§ 15.249](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-249.pdf) |
| `US_FCC_15_249` | 其他限值 | § 15.249 未单独规定信道宽度、传导功率、驻留、占空比、跳频或先听后说（LBT）限值。§ 15.249(d) 规定带外发射。两种美国方案的设备授权：[§ 15.201](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-201.pdf)(b) |
| `US_FCC_15_247_FHSS` | 信道数、驻留、宽度、功率、天线 | § 15.247(a)(1)(i)：20 dB 带宽小于 250 kHz 时，至少 50 个信道，20 秒内每信道 0.4 秒；250 kHz 至 500 kHz 时，至少 25 个信道，10 秒内 0.4 秒。§ 15.247(b)(2) 和 (b)(4)：至少 50 个信道时传导功率 1 W，天线增益超过 6 dBi 时逐 dB 降低。[§ 15.247](https://www.govinfo.gov/content/pkg/CFR-2025-title47-vol1/pdf/CFR-2025-title47-vol1-sec15-247.pdf) |
| `EU_868_SRD` | 频段、功率、接入 | 欧盟决定 2006/771/EC 附件表 2 第 48 项：868–868.6 MHz、25 mW ERP，以及 1 小时内 1 % 占空比方案。按偶极子增益 2.15 dB 换算，25 mW ERP 为 16.1 dBm EIRP，向下取整。[EUR-Lex](https://eur-lex.europa.eu/legal-content/EN/TXT/?uri=CELEX:02006D0771(01)-20250123) |

仅增加跳频不能使报文满足 § 15.247(a)(1)(i)：SF9 的 237 B Grant 用时 1.168 秒，
SF10 的 112 B DATA 用时 1.108 秒，均超过 0.4 秒。§ 15.247(a)(2) 的数字调制方案要求
实测 6 dB 带宽至少 500 kHz，BW125 不满足。

<a name="checks-before-the-radio-starts"></a>

## 射频启动前的检查

`validateConfig` 最后调用 `checkRfCompliance`（[源码](../../src/common/config/rf_compliance.cpp)）。
第一个未通过的检查在 `CONFIG_INVALID` 和 `CONFIG` 的 `validity` 中给出原因。
此时 `RF_PROFILE` 描述内置默认值，始终显示 `reason=rf_profile_missing`。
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
| 12 | 最长报文，即 SF9 下 237 B 的 Grant（1.168 秒），不超过各驻留和占空比限值 | `rf_dwell_exceeds_limit`、`rf_duty_cycle_below_one_packet` |

1.0 dB 余量是暂定假设，传导功率未实测（NOT MEASURED）。应换成
[台架验证](BENCH_RUNBOOK.md#validate-the-radio-on-the-bench)测得的最大超出量。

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

<a name="airtime-accounting"></a>

## 空口时间核算

`RadioDriver::transmit` 是通往 SET_TX 的唯一路径。它先询问
[空口时间账户](../../src/common/radio/airtime_accountant.h)，因此重传和控制台 `probe` 等所有报文都计入。
被拒绝的发射返回 `txAirtimeRefused`，链路记录 `airtime_refused`，射频不受影响。

- **限值。** 配置为每个角色给出最多两项限值：占空比窗口内的发射时间，以及驻留窗口内的信道占用。
- **滑动窗口。** 账户把窗口分为 64 个桶，报文计入其结束时刻所在的桶。求和时取 65 个桶，因此覆盖以当前时刻结束的每个窗口，
  最多多算一个桶，1 小时窗口为 56.25 秒。它可能提前拒绝发射。
- **预留时间。** 发送报文前，驱动预留其标称空口时间和 2 秒发射看门狗时间。确认报文没有开始发射时，退回预留。
- **计入时间。** 收到 TX_DONE 并进入待机后，驱动计入从启动调用到待机的时间，下限为标称空口时间，上限为预留时间。
  超时或发射状态不确定时，保留全部预留，因此 `tx_us` 中每个这样的报文最多可含 2 秒并未发射的时间。实际射频时长未实测（NOT MEASURED，ADR-094）。
- **帧。** 发送 Beacon 前，网关检查所选分组的 Beacon、Grant 和四个位图所需时间。发送 Request 前，
  客户端检查均为 SF10 的一次 Request 和四次 DATA 尝试。两者都另加 2 秒看门狗时间。时间不足时，
  网关跳过该起始时间，客户端保留样本。每个报文仍单独检查。
- **复位。** 复位会丢失历史，因此账户启动时计入全部限值。这笔计入在经过 65 个桶之后才失效。
  窗口为 1 小时时，`uptime_us` 达到 3,656.25 秒之前板卡不发射。

`AIRTIME` 行报告计入的时间（`tx_us`）、已开始帧的最坏发射时间（`reserved_tx_us`）、其日程时间（`calendar_us`）、
`refused`、`frames_deferred`、`available_us` 和 `airtime_wait`。显示屏显示 `AIR WAIT`。
没有可用空口时间时，`RF_PROFILE` 仍可能显示 `tx_allowed=1`。

<a name="schedule-feasibility"></a>

## 调度可行性

启动时 `scheduleFeasibility` 把每个角色的最坏帧与其限值比较。它采用登记表、载荷上限和 15 秒帧能容纳的最大分组，
DATA 为 SF7，Request 为 SF9。一帧加 2 秒超过限值时，板卡停留在配置模式，原因为
`schedule_gateway_frame_exceeds_access_rule` 或 `schedule_client_frame_exceeds_access_rule`。
否则 `SCHEDULE_CONFIG` 报告帧发射时间和帧之间的规划间隔。

设限值为 $`A_{\mathrm{lim}}`$，看门狗时间 $`T_{\mathrm{wd}}=2`$ 秒，窗口为 $`T_{\mathrm{win}}`$，
一帧的标称发射时间为 $`T_{\mathrm{tx}}`$，则一个窗口容纳
$`N_{\mathrm{tx}}=\lfloor(A_{\mathrm{lim}}-T_{\mathrm{wd}})/T_{\mathrm{tx}}\rfloor`$ 帧。规划间隔为
$`(65\,\lceil T_{\mathrm{win}}/64\rceil+T_{\mathrm{frame}})/N_{\mathrm{tx}}`$，以微秒计，向上取整为 15 秒的倍数。

下表为 `python tools/model_multiclient.py --regulatory` 的 `ANALYTICAL` 结果，采用轮换模式和 32 B 载荷。
标称间隔取三者中的最大值：没有限值时的一轮时长、每轮网关发射时间除以 1 % 占空比，以及 3,600 秒除以 36 秒内可容纳的
最大客户端帧数。规划间隔取两者中较大者：上述公式的网关结果乘以每轮帧数，以及客户端结果。

| 登记客户端 | DATA SF | 每轮帧数 | 每轮网关发射 | 无占空比限制时的间隔 | `ID_920_923`，标称 | `ID_920_923`，规划 |
|---:|---|---:|---:|---:|---:|---:|
| 1 | SF7 | 1 | 3.426 秒 | 15 秒 | 450 秒 | 465 秒 |
| 8 | SF7 | 3 | 11.037 秒 | 45 秒 | 1,104 秒 | 1,260 秒 |
| 8 | SF7–SF10 | 5 | 17.684 秒 | 75 秒 | 1,768 秒 | 2,100 秒 |
| 8 | SF10 | 8 | 27.410 秒 | 120 秒 | 2,741 秒 | 3,360 秒 |
| 32 | SF7 | 11 | 40.741 秒 | 165 秒 | 4,074 秒 | 4,620 秒 |
| 128 | SF7 | 43 | 159.558 秒 | 645 秒 | 15,956 秒 | 18,060 秒 |
| 128 | SF7–SF10 | 65 | 234.322 秒 | 975 秒 | 23,432 秒 | 27,300 秒 |
| 128 | SF10 | 128 | 438.567 秒 | 1,920 秒 | 43,857 秒 | 53,760 秒 |

这些间隔是同一客户端两次轮询之间的规划时间，不含丢包、故障和复位后的等待，也不保证在该时间内交付。只登记一个客户端时，
受限于客户端自身的空口时间：其最坏帧需要 4.188 秒，每小时可容纳八帧。128 个 SF7 客户端在 16、32 和 64 B 下的间隔相同，
因为签名控制帧占网关发射时间的主体。

`--profile` 按规划间隔检查一个部署。单个 SF10 客户端、载荷 16 B 的标称间隔为 360 秒，规划间隔为 420 秒，
因此拒绝 360 秒的目标。

`python tools/regional_profiles.py` 报告 15 秒日程在没有限值时会使用的发射时间。载荷上限为 64 B 时，
服务 SF7 客户端的网关需要 891.126 秒/小时，一个 SF10 客户端需要 1,241.088 秒/小时，而限值为 36 秒/小时。

<a name="control-plane-options"></a>

## 控制面方案

下面的计算针对 128 个 SF7 客户端、32 B 载荷和 `ID_920_923` 改变签名控制帧。各方案均未实现。

| 方案 | 最大网关帧发射 | 规划间隔 | 后果 |
|---|---:|---:|---|
| 现状：Beacon、Grant 和四个签名位图 | 3.713 秒 | 18,060 秒 | 无 |
| 两轮重传，三个位图 | 3.139 秒 | 16,125 秒 | 少一轮重传，需要新的调度修订版 |
| 一轮重传，两个位图 | 2.564 秒 | 12,255 秒 | 少两轮重传，需要新的调度修订版 |
| 32 B 签名代替 64 B | 2.853 秒 | 14,835 秒 | 没有 128 位安全强度的标准签名只有 32 B。使用共享 MAC 时，任一客户端都能伪造网关控制帧。 |
| 一个 64 B 载荷含四份 16 B 样本 | 3.713 秒 | 每个载荷 18,060 秒，每份样本 4,515 秒 | 在应用中完成，无需改变固件 |

更长的帧周期在此没有帮助，因为间隔已由占空比限值决定。

<a name="control-and-data-coverage"></a>

## 控制与 DATA 覆盖

Beacon、Grant 和位图使用 SF9。SF10 客户端和[静默位置](SCHEDULED_LINK.md#rotating-schedule)的 Request 使用 SF10。
下表采用 SF 规则的暂定解调门限（SF7 −7.5 dB、SF8 −10 dB、SF9 −12.5 dB、SF10 −15 dB），并假定两端接收机相同。

| 报文 | 方向 | 相对 SF10 DATA 的余量，EIRP 相同 | `ID_920_923` 下取 EIRP 限值 |
|---|---|---:|---:|
| SF10 的 Request | 客户端到网关 | 0 dB | 0 dB |
| SF7–SF9 客户端的 SF9 Request | 客户端到网关 | 不低于其 DATA 的余量 | 不低于其 DATA 的余量 |
| SF9 的 Beacon、Grant、位图 | 网关到客户端 | −2.5 dB | +3.5 dB（26 对 20 dBm） |

只有网关控制帧的 EIRP 比客户端至少高 2.5 dB 时，SF10 DATA 才能扩大覆盖。EIRP 相同时，覆盖由 SF9 下行决定。
控制帧改用 SF10 时，单客户端每帧的网关发射时间由 3.426 秒增至 6.197 秒，为 1.81 倍。
Request 在 SF10 下需 0.739 秒，在 SF9 下需 0.411 秒。这些门限没有在本板卡上测量。

<a name="timing-budget"></a>

## 时序预算

“暂定”指已写明的假设，应由[台架验证](BENCH_RUNBOOK.md#validate-the-radio-on-the-bench)的测量值替换。

| 项目 | 数值 | 推导 | 状态 |
|---|---:|---|---|
| 签名时间 | 200 ms | P-256 签名实测 121.595 ms（ERR-075）加 50 %，向上取整到 40 ms 的倍数 | 单板一次测量 |
| 验签时间 | 300 ms | 超过签名时间的两倍 | 暂定，NOT MEASURED |
| 每侧对称加密 | 40 ms | 最多 237 B 的 HMAC 和 AES-CCM | 暂定 |
| 射频保护 | 80 ms | 收发切换、中断延迟和漂移 | 暂定 |
| 换频提前量 | 20 ms | 射频保护 / 4 | 暂定 |
| Request 与 DATA 时隙保护 δ | 160 ms | 80 ms + 2 × 40 ms | 由暂定项推导 |
| Request、DATA 和 Beacon 发射窗口 | 60 ms | 20 ms + 40 ms | 由暂定项推导 |
| Grant 与位图发射窗口、Beacon 签名提前量 | 220 ms | 20 ms + 200 ms | 由暂定项推导 |
| 接收半窗口 | 80 ms | δ / 2 | 由暂定项推导 |
| Beacon 在帧网格上的界限 | 80 ms + 间隔的 100 ppm | 60 ms 发射窗口 + 20 ms 时间戳误差；假定的时钟误差 | 暂定 |
| 帧尾预留 | 300 ms | 假定 | 暂定 |
| 硬件 TX 超时 | 2 秒 | 最长 DATA 1.108 秒 + 160 ms < 2 秒，构建期检查 | 计算 |

客户端只在接受某帧的 Beacon 之后使用该帧的时隙，因此时隙时间最多漂移一个 15 秒帧。假定相对误差为 20 ppm 时，
漂移为 0.3 ms，而接收半窗口为 80 ms。对下一个 Beacon 的预测漂移更久，覆盖自上次接受 Beacon 以来的每一帧。
Beacon 检查对该间隔允许 100 ppm，
例如 400 秒后为 80 ms + 40 ms。时钟误差更大时，会拒收有效 Beacon，直到参考在一小时后失效。

射频为半双工。TX_DONE 或出错之后，链路在下一次循环开始接收，启动失败时在 1 秒后重试。
超过 2 秒的发射以 `txTimeout` 结束，使该帧时序对 SF 规则无效，并全额计入。DIO1 中断只保存时间戳。
收发切换、换频、中断延迟、BUSY 时间和漂移均未实测（NOT MEASURED）。
