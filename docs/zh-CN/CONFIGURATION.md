# 配置

[首页](../../README.zh-CN.md) · [现场测试](BENCH_RUNBOOK.md) · [协议](SCHEDULED_LINK.md) · [编译选项](BUILD_OPTIONS.md) · [测试结果](PROGRESS.md) · [English](../en/CONFIGURATION.md)

每项设置只有一个来源和一种生命周期。固件在启动时、无线芯片启动之前校验已配置的设置。任何值超出范围、记录损坏、架构版本
更新或记录不满足其[区域射频配置](RF_PROFILES.md)时，无线芯片保持关闭，板卡停留在配置模式。本页的设置不改变空口 v7。

<a name="lifecycle"></a>

## 生命周期

| 生命周期 | 何时改变 | 来源 | 设置 | 原因 |
|---|---|---|---|---|
| 编译期不变量 | 随固件版本 | `include/radio_config.h`、`include/project_config.h`、`src/common/protocol/`、`src/app/adr_policy.h` | 调制、SF、超帧、保护时间、加密时间预算、帧和缓冲区大小、登记上限、ADR 参数 | 空口时间、时隙表、内存上界和空口约定都依赖这些值，所有节点必须一致。由 `static_assert` 和[一致性检查](../../tools/check_consistency.py)保证。 |
| 板卡配置 | 随构建环境 | `include/board_profile.h` | SX1262 引脚、SPI 时钟、TCXO、稳压方式、PA 过流限制、射频频段、发射功率范围 | 某一板卡及其射频版本的硬件事实 |
| 编译选项 | 随选项构建 | [编译选项](BUILD_OPTIONS.md) | 网关调度器、ADR 规则、固定 SF 基线、SF 实验、默认负载、主循环看门狗 | 研究对比，`status` 报告生效的选项与负载 |
| 配置期设置 | 离线写入后重启 | `alora_nvs` 中的角色记录 `alora_v7cfg/device` 和凭据记录 `alora_sec/v7` | 角色、ID、频率、发射功率、区域配置、天线增益、馈线损耗、带通滤波器、载荷上限、负载类型、上报间隔、登记数量、密钥 | 站点和网络设置 |
| 会话顺序 | 网关每次开始会话时；客户端首次确认更新的会话时 | `alora_nvs` 中的 `alora_ses/gateway`（网关）和 `alora_ses/floor`（客户端），各 4 B | 网关最近的会话号；客户端确认过的最高网关会话号 | 客户端在复位前后都拒收较早会话的信标（ADR-071）。缺失时读为 0。覆盖 NVS 分区时，已保存的顺序由镜像内容替换。[恢复会话](SECURE_DEPLOYMENT.md#recover-a-gateway-session) |
| 协商 | 每帧，在签名的空口 v7 报文中 | 信标和 Grant | 超帧周期、每个登记位置的预算、DATA SF | 网关决定，客户端校验 |
| 运行期 | 运行中 | 串口控制台 | `status`、`probe`、`reboot`、暂存的修改 | 无线芯片运行时任何设置都不改变 |

## 配置期设置

角色记录包含以下字段。控制台键在配置模式下可用，两种修改途径见[修改设置](#changing-a-setting)。

| 字段 | 控制台键 | 单位 | 范围 | 默认值 | 说明 |
|---|---|---|---|---|---|
| 角色 | `role` | — | `gateway`、`client` | 未设置 | 必须设置 |
| 网络 ID | `network-id` | — | 1–65535 | 1 | |
| 节点 ID | `node-id` | — | 1–65534 | 2 | 网关的节点 ID 等于网关 ID |
| 网关 ID | `gateway-id` | — | 1–65534 | 1 | |
| 上报间隔 | `hello-interval-ms` | 毫秒 | 1000–3,600,000 | 3000 | 仅用于合成负载 |
| 信道频率 | `frequency-khz` | kHz | 902,063–927,937 | 915,000，暂定 | 125 kHz 信道完整位于板卡的 902–928 MHz 频段内。同一网络的所有板卡使用同一值。 |
| 发射功率 | `tx-power-dbm` | dBm | −9 至 22 | 22 | SX1262 请求输出功率。区域配置按 1.0 dB 余量并换算为 EIRP 检查。 |
| 区域射频配置 | `rf-profile` | — | [区域射频配置](RF_PROFILES.md#profiles)中的名称 | 无 | 必填。记录保存配置 ID 及其修订号。 |
| 天线增益 | `antenna-gain-dbi` | dBi，一位小数 | −10.0 至 30.0 | 0.0 | 取自天线数据手册或实测 |
| 馈线损耗 | `feeder-loss-db` | dB，一位小数 | 0.0 至 30.0 | 0.0 | 射频与天线之间的线缆、接头和衰减器 |
| 带通滤波器 | `band-filter` | — | `none`、`fitted` | `none` | 安装者的滤波器声明，记录在 `RF_PROFILE` 中。见[网关滤波器要求](RF_PROFILES.md#profiles)。 |
| 载荷上限 | `payload-bytes` | 字节 | 1–64 | 32 | 网关：为每个登记位置预留并在信标中公布的 DATA 字节数。客户端：最大样本，以及可接受的最大预算。同一网络的所有板卡使用同一值。 |
| 负载类型 | `workload` | — | `application`、`synthetic` | `synthetic`；使用 `ADAPTIVE_LORA_SECURE_APP_ONLY` 时为 `application` | 仅客户端。`synthetic` 在每个上报间隔排入一个 32 字节测试样本；`application` 只发送应用提交的数据。 |

凭据记录包含登记数量（1–128）、凭据代次和密钥。`AL08` 格式还包含网络配置摘要。
记录由 `tools/secure_provision.py` 生成，NVS 键仍为 `alora_sec/v7`。

跨字段规则：

- 网关的节点 ID 等于网关 ID。客户端的节点 ID 与网关 ID 不同，并且位于其凭据记录的登记范围内。
- 合成负载的客户端需要至少 32 字节的载荷上限。
- 角色记录中的角色和 ID 必须与凭据记录一致，否则板卡以 `security_invalid_record` 停留在配置模式。
- 使用 `AL08` 凭据时，频率、发射功率、载荷上限和区域配置 ID 必须与摘要一致。
  不一致时报告 `security_profile_mismatch`，无线电保持关闭。
- 客户端丢弃公布的预算高于自身上限的信标，并记录 `V3_DROP` 和 `invalid_group`。超过公布预算的样本以 `NOT_ADMITTED` 结束。

| 错误 | 含义 |
|---|---|
| `config_length` | 记录不是 24 字节（架构 1）、32 字节（架构 2）或 36 字节（架构 3） |
| `config_corrupt` | 魔数、校验和、保留字节或射频标志错误 |
| `unsupported_schema` | 架构与记录长度不符，或高于 3 |
| `rf_profile_missing` | 记录有效但没有区域配置，例如所有架构 1 或 2 的记录 |
| `rf_profile_unknown`、`rf_profile_revision`、`invalid_antenna_gain`、`invalid_feeder_loss`、`rf_band_outside_board`、`rf_hopping_required`、`rf_lbt_required`、`rf_profile_not_verified`、`rf_channel_not_permitted`、`rf_bandwidth_not_permitted`、`rf_conducted_power_exceeds_limit`、`rf_eirp_exceeds_limit`、`rf_dwell_exceeds_limit`、`rf_duty_cycle_below_one_packet` | 记录在本板卡上不满足其区域配置。[检查](RF_PROFILES.md#checks-before-the-radio-starts) |
| `schedule_gateway_frame_exceeds_access_rule`、`schedule_client_frame_exceeds_access_rule` | 一帧所需发射时间超过区域配置允许值。[调度可行性](RF_PROFILES.md#schedule-feasibility) |
| `invalid_role`、`invalid_network_id`、`invalid_node_id`、`invalid_gateway_id` | 字段超出范围 |
| `gateway_id_mismatch`、`client_id_conflict` | 角色与 ID 不一致 |
| `invalid_hello_interval`、`invalid_frequency`、`invalid_tx_power`、`invalid_payload_ceiling`、`invalid_workload` | 字段超出范围 |
| `synthetic_sample_exceeds_ceiling` | 合成负载客户端的上限低于 32 字节 |

## 角色记录格式

架构 3 为 36 字节，小端序：

| 偏移 | 长度 | 字段 |
|---:|---:|---|
| 0 | 4 | 魔数 `0x4344464D` |
| 4 | 2 | 架构，3 |
| 6 | 1 | 角色：1 网关，2 客户端 |
| 7 | 1 | 负载类型：0 应用，1 合成 |
| 8 | 2 | 网络 ID |
| 10 | 2 | 节点 ID |
| 12 | 2 | 网关 ID |
| 14 | 1 | 载荷上限，字节 |
| 15 | 1 | 射频标志：第 0 位为已声明带通滤波器，其余位为 0 |
| 16 | 4 | 上报间隔，毫秒 |
| 20 | 4 | 信道频率，kHz |
| 24 | 1 | 发射功率，dBm，二进制补码 |
| 25 | 1 | 区域配置 ID：1 `ID_920_923`，2 `US_FCC_15_249`，3 `US_FCC_15_247_FHSS`，4 `EU_868_SRD` |
| 26 | 1 | 区域配置修订号 |
| 27 | 1 | 保留，0 |
| 28 | 2 | 天线增益，0.1 dBi，二进制补码 |
| 30 | 2 | 馈线损耗，0.1 dB |
| 32 | 4 | 第 0–31 字节的 FNV-1a 校验和 |

ADR-065 之前使用的架构 2 为 32 字节：偏移 24 之前的字段相同，偏移 15 和 25–27 为保留字节，校验和位于偏移 28。
`0.3.0` 之前写入的架构 1 为 24 字节：偏移 19 之前的字段，偏移 7 有一个保留字节，偏移 14 有两个，校验和位于偏移 20。
两者都没有区域配置。固件读取它们并对缺少的字段使用上表默认值，同时报告 `rf_profile_missing`：板卡停留在配置模式、
射频关闭，控制台暂存旧字段。启动时从不改写记录。`config save` 和配置工具写入架构 3。架构 2 的镜像只读取架构 1 和 2，
因此架构 3 的板卡在该镜像上停留在配置模式。[为旧记录添加区域射频配置](BENCH_RUNBOOK.md#add-a-regional-rf-profile-to-an-older-record)

校验和检测意外损坏。每次保存都会回读记录并逐字节比较。[迁移或回退固件](SECURE_DEPLOYMENT.md#migrate-or-roll-back-firmware)

<a name="credential-network-profile-binding"></a>

## 凭据绑定网络配置

`AL08` 取代凭据魔数 `AL07`，并在现有密钥之后追加 32 B 摘要。SHA-256 的输入为以下 7 B，按顺序排列。
频率为以 kHz 为单位的小端无符号 32 位整数，发射功率为以 dBm 为单位的有符号字节，载荷上限（B）和区域配置 ID
各占一个无符号字节。格式 2 的 `generation.json` 在 `network_profile` 中记录这四项。
安装工具在连接板卡前核对清单和两条记录。角色记录架构仍为 3，空口版本仍为 7。

有效角色记录仍可加载旧 `AL07` 凭据。启动时 `SECURE_PROFILE` 报告 `profile_binding=legacy` 和
`warning=legacy_unbound_profile`。通过校验的新凭据报告 `profile_binding=bound`。

## 可调度性与内存

所有缓冲区都能容纳 64 字节的 DATA 上限，因此载荷上限不改变任何内存上界。构建期断言检查一个客户端以 64 字节和 SF10 能放入
15 秒的帧。主机测试对 1 到 64 字节的每个上限和每个 DATA SF 运行全部 128 个登记位置，每轮各服务一次，且每组都放得进帧。
上限越大，每帧的客户端越少，一轮所需时间越长。[容量表](SCHEDULED_LINK.md#frame-capacity)按 32 字节计算。

![默认固件映像的内部 SRAM、静态运行时对象和闪存布局](../research/figures/firmware-memory.svg)

应用的热路径不使用堆。一个 37,248 B 的静态对象容纳所有缓冲区，因此能链接的构建也能放入内存。
堆区供任务栈、驱动、NVS 和 Mbed TLS 使用。`event=SECURITY_MEMORY` 报告空闲堆、其最低值以及 loop 任务未使用的栈。
本版本尚未实测这三个值。静态 RAM 超过 61,440 B 或程序超过 524,288 B 时构建失败。[资源预算](../en/CI.md)

<a name="effective-configuration"></a>

## 实际生效的配置

启动时和执行 `status` 时，固件报告正在使用的值：

```text
event=CONFIG,scope=loaded,role=CLIENT,network_id=7,node_id=2,gateway_id=1,schema=3,validity=valid,hello_interval_ms=3000,frequency_khz=921500,tx_power_dbm=14,payload_ceiling_bytes=48,workload=application,stored_schema=3
event=RF_PROFILE,profile=ID_920_923,revision=1,table_version=1,evidence=verified,antenna_gain_ddbi=20,feeder_loss_ddb=5,band_filter=1,eirp_ddbm=165,eirp_limit_ddbm=200,duty_ppm=10000,duty_window_s=3600,tx_allowed=1,reason=ok
event=RF_CONFIG,board=heltec_wifi_lora_32_v3,frequency_khz=921500,tx_power_dbm=14,bandwidth_khz=125,coding_rate=4/5,preamble_symbols=8,sync_word=0x12,control_sf=9,data_sf=7-10,ocp_ma=140,band_khz=902000-928000
event=AIRTIME,limited=1,tx_us=0,transmissions=0,refused=0,reserved_tx_us=0,calendar_us=0,frames_deferred=0,window_used_us=36000000,window_limit_us=36000000,window_s=3600,available_us=0
```

记录未指定区域配置的板卡报告 `scope=needs_rf_profile`、`validity=rf_profile_missing` 及其记录的 `stored_schema`。
`RF_PROFILE` 报告固件计算的 EIRP、本角色限值、`tx_allowed` 和安装者的 `band_filter` 声明。
固件不强制执行网关滤波器要求。`AIRTIME` 报告实际与预留的发射时间。
[空口时间核算](RF_PROFILES.md#airtime-accounting)网关的 `SCHEDULE_CONFIG` 行同时给出载荷上限、超帧、登记数量、ADR 规则和
SF 选项。`STATUS` 报告版本、空口版本和主循环看门狗。没有可读记录、处于配置模式的板卡报告 `scope=inactive_defaults`，原因见 `validity`。

<a name="changing-a-setting"></a>

## 修改设置

配置在离线状态下进行，重启后生效。

1. 对整个网络，用 `tools/secure_provision.py` 根据[部署配置文件](#deployment-profiles)或其参数生成新记录，再用
   `tools/install_secure_nvs.py` 安装，步骤见[现场测试指南](BENCH_RUNBOOK.md#provision-a-new-network)。修改频率、
   发射功率、载荷上限或区域配置 ID 时，网络中的每块活动板卡都需要安装新代次。
   见[重新配置网络](SECURE_DEPLOYMENT.md#re-provision-the-network-profile)。
2. 在处于配置模式的板卡上，控制台用 `config set <键> <值>` 暂存修改，用 `config show` 查看，用 `config save` 写入。
   保存时校验整条角色记录（包括区域配置检查），写入架构 3，回读并比较，然后要求重启。控制台只写角色记录。
   使用 `AL08` 时，保存本机设置须保留该代次绑定的四项值。重启后用 `status` 核对凭据是否匹配、
   调度是否可行。运行中的板卡以 `secure_config_install_offline` 拒绝 `config save`。

<a name="deployment-profiles"></a>

## 部署配置文件

部署配置文件是描述一个网络的 JSON 文件，供 `tools/secure_provision.py` 使用，其中不含密钥。生成前拒绝 JSON 重复键。
直接使用命令行时，必须明确提供 `--frequency-khz`、`--tx-power-dbm`、`--rf-profile`、`--antenna-gain-dbi` 和 `--feeder-loss-db`。
JSON 文件与直接参数只能二选一。工具按固件的规则（包括两个角色的区域配置）校验设置，
把同一频率、发射功率、区域配置、天线增益、馈线损耗、带通滤波器和载荷上限写入网络中的每条记录，并把负载类型写入每个客户端的记录。
网关记录的负载类型为 application。

```json
{
  "profile_version": 2,
  "network": 7,
  "gateway": 1,
  "clients": 8,
  "revoke": [],
  "frequency_khz": 921500,
  "tx_power_dbm": 14,
  "rf_profile": "ID_920_923",
  "antenna_gain_dbi": 2.0,
  "feeder_loss_db": 0.5,
  "band_filter": true,
  "payload_bytes": 48,
  "workload": "application"
}
```

| 字段 | 必填 | 含义 |
|---|---|---|
| `profile_version` | 是 | 文件格式，2。版本 1 的文件没有区域配置，会被拒绝。 |
| `network`、`gateway` | 是 | 网络 ID 和网关 ID |
| `clients` | 是 | 登记数量，1–128 |
| `frequency_khz`、`tx_power_dbm` | 是 | 站点的射频设置。此处没有默认值，因此站点不会沿用暂定的测试频率。 |
| `rf_profile`、`antenna_gain_dbi`、`feeder_loss_db` | 是 | 区域配置名称，以及安装现场的天线增益和馈线损耗，单位 dB，最多一位小数 |
| `band_filter` | 否 | `true` 声明网关装有带通滤波器，默认 `false` |
| `revoke` | 否 | 本代次排除的客户端 ID，默认无 |
| `payload_bytes` | 否 | 载荷上限，默认 32 |
| `workload` | 否 | 客户端负载类型，默认 `synthetic` |
| `interval_ms` | 否 | 上报间隔，默认 3000 |

轮换代次时使用 `--previous`，并修改配置文件的 `revoke` 列表。`--revoke` 参数用于省略 `--profile` 的方式。
[轮换代次](SECURE_DEPLOYMENT.md#generate-a-credential-generation)

出现未知字段或缺少字段、值超出范围、与 `--profile` 同时给出网络参数，或区域配置不允许该网络在本板卡上发射时，
工具在创建输出目录之前停止。[`tools/profiles/`](../../tools/profiles/) 提供两个模板：`US_FCC_15_249` 下 −5 dBm 的测试板对，
以及 `ID_920_923` 下 921.5 MHz 的八个应用客户端，两者都假定 2.0 dBi 天线。在站点使用前请确认允许的频率、EIRP、空口占用和实际天线。

```sh
python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile tools/profiles/bench-pair.json
```

不使用配置文件时，`--frequency-khz`、`--tx-power-dbm`、`--payload-bytes`、`--workload`、`--rf-profile`、`--antenna-gain-dbi`、
`--feeder-loss-db` 和 `--band-filter` 设置相同的字段。`--rf-profile`、`--antenna-gain-dbi` 和 `--feeder-loss-db` 没有默认值。

## 模块边界

```mermaid
flowchart TD
    entry["entry：src/main.cpp"] --> app["app：运行时、链路、SF 策略、安全、存储适配器"]
    app --> diagnostics["diagnostics：串口日志、OLED"]
    app --> radio["radio：驱动、SX1262 适配器"]
    app --> settings["settings：角色记录编解码与校验"]
    diagnostics --> radio
    diagnostics --> settings
    settings --> protocol["protocol：编解码、时隙表、轮换、空口 v7、载荷类型"]
    diagnostics --> protocol
    app --> protocol
    protocol --> config["config：调制、板卡配置、资源上限"]
    radio --> config
    settings --> config
```

依赖只向下指向。SDK 和板卡头文件只出现在适配器和组装入口中，SF 策略只包含其参数。
[`tools/test_architecture.py`](../../tools/test_architecture.py) 在每次运行 Python 测试时检查这些规则。

## 编译期参数

| 参数 | 值 | 来源 |
|---|---|---|
| 调制 | BW125、CR4/5、前导码 8、显式包头、CRC、同步字 0x12 | `include/radio_config.h` |
| 扩频因子 | 控制 SF9，DATA SF7–SF10 | `include/radio_config.h` |
| 超帧 | 15 秒，尾部 300 毫秒 | `multiclient_protocol.h` |
| 无线保护与重调提前量 | 80 毫秒和 20 毫秒 | `multiclient_protocol.h` |
| 加密时间预算 | 对称 40 毫秒，签名 200 毫秒，验签 300 毫秒 | `secure_wire.h` |
| 帧 | 包头 28 字节，内层帧 96 字节，封装 237 字节，DATA 64 字节 | `project_config.h`、`secure_wire.h` |
| 分组与重传 | 每帧 8 个客户端，4 次尝试，4 个重传时隙 | `multiclient_protocol.h` |
| 登记 | 最多 128 个客户端 | `multiclient_protocol.h` |
| SF 策略 | `kAdrParams`，`params_version` 6 | `src/app/adr_policy.h` |
| 区域配置 | 表版本 1，四个配置 | `include/regional_profiles.h` |
| 空口时间 | SX1262 LoRa 空口时间 | `include/lora_airtime.h` |

[协议参考](SCHEDULED_LINK.md) · [编译选项](BUILD_OPTIONS.md) · [保证矩阵（英文）](../en/ASSURANCE.md)
<a name="delivery-mode"></a>

## 交付模式

空白 `alora_fifo` 分区默认开启记录模式。它位于原空闲区域的 `0x680000`，
占 256 KiB。两个应用分区、两个 NVS 分区和凭据架构保留原有偏移与大小。
存储转发只在 `alora_fifo` 中追加或删除记录。出厂板卡的闪存载荷不加密，
请只存储获准保存在该设备上的数据。

用常规固件上传流程同时升级网关和所有客户端，采用新固件的分区表，保留现有凭据与会话状态。
凭据安装工具按构建版本核对分区表，仅在另行配置凭据时写 `alora_nvs`。
若交付模式显示阻止，先检查分区表和所存身份。存储缺失、不可读或不一致时，受管链路保持禁用。

`delivery on` 和 `delivery off` 暂停新样本，等待本机待发样本完成后保存设置并重启。
再次输入当前模式可取消排空中的切换。先让客户端排空，再切换网关。网关与所有客户端必须匹配。
回退前在记录模式下排空队列，用 `health` 核对深度为零并确认记录已接收，再将两端切换为关闭。
保留新分区表和 NVS，仅在应用分区偏移一致时换回旧应用镜像。新凭据代次或节点不能读取之前的积压。

记录头占配置 DATA 上限中的 6 B。记录模式下，出厂合成样本与 `probe` 使用其余空间，
载荷上限须大于 6 B。应用应处理 `BUSY`、`QUEUE_FULL` 和 `STORE_FAILED`。
若重启后重试结果不明的闪存提交，应用可能需要自己的样本 ID。
闪存操作耗时、寿命与 ESP32-S3 上的断电恢复仍待 B11 台架验证。
