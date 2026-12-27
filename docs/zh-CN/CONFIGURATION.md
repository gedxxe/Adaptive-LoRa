# 配置

[首页](../../README.zh-CN.md) · [烧录与现场测试](BENCH_RUNBOOK.md) · [协议](SCHEDULED_LINK.md) · [区域射频配置](RF_PROFILES.md) · [保证矩阵（英文）](../en/ASSURANCE.md) · [English](../en/CONFIGURATION.md)

本页列出每项设置、保存它的记录以及[编译选项](#build-options)。固件在启动时、射频启动之前校验已配置的设置。
值超出范围、记录损坏、架构版本更新，或记录不满足其[区域射频配置](RF_PROFILES.md)时，
射频保持关闭，板卡停留在配置模式。

<a name="lifecycle"></a>

## 生命周期

| 生命周期 | 何时改变 | 来源 | 设置 |
|---|---|---|---|
| 编译期不变量 | 随固件版本 | `include/radio_config.h`、`include/project_config.h`、`src/common/protocol/`、`src/common/protocol/demand_schedule.h` | 调制、SF、帧周期、保护时间、加密时间、帧和缓冲区大小、登记上限、ADR 参数。同一网络的所有板卡必须一致。 |
| 板卡配置 | 随构建环境 | `include/board_profile.h` | SX1262 引脚、SPI 时钟、TCXO、稳压方式、PA 过流限制、射频频段、发射功率范围 |
| 编译选项 | 随选项构建 | [编译选项](#build-options) | 调度器、固定 SF 基线、默认负载、主循环看门狗 |
| 配置期设置 | 离线写入后重启 | `alora_nvs`：角色记录 `alora_v7cfg/device`、凭据记录 `alora_sec/v7` | [站点和网络设置](#provisioned-settings)、密钥 |
| 会话顺序 | 网关每次开始会话时，以及客户端确认更新的会话时 | `alora_nvs`：`alora_ses/gateway`、`alora_ses/floor`，各 4 B | 网关最近的会话号，客户端确认过的最高会话号。记录缺失时读为 0，客户端记录不可读时也读为 0。网关记录不可读时不开始会话。NVS 镜像会替换这两条记录（ADR-071）。[恢复会话](OPERATIONS.md#recover-a-gateway-session) |
| 协商 | 在每个已发帧的签名 Beacon 中 | 空口 v8 | 帧周期、名单中每个位置的字节上限、DATA SF |
| 客户端启动号 | 首次发射前及失去同步时 | `alora_ses/boot_v8` | 高 20 位存于闪存，低 12 位留在 RAM。存储记录为 8 B，含高位计数及其反码。[启动号](../en/THREAT_MODEL.md#cryptographic-design) |
| 交付模式 | 执行 `delivery on` 或 `delivery off` 后重启 | `alora_fifo` 闪存分区 | [交付模式](#delivery-mode) |
| 运行期 | 运行中 | 串口控制台 | `help`、`status`、`health`、`probe`、`reboot`、暂存的修改。射频运行时任何设置都不改变。 |

<a name="provisioned-settings"></a>

## 配置期设置

| 字段 | 控制台键 | 单位 | 范围 | 默认值 | 说明 |
|---|---|---|---|---|---|
| 角色 | `role` | | `gateway`、`client` | 未设置 | 必须设置 |
| 网络 ID | `network-id` | | 1–65535 | 1 | |
| 节点 ID | `node-id` | | 1–65534 | 2 | 网关的节点 ID 等于网关 ID |
| 网关 ID | `gateway-id` | | 1–65534 | 1 | |
| 上报间隔 | `hello-interval-ms` | ms | 1000–3,600,000 | 3000 | 仅用于合成负载 |
| 信道频率 | `frequency-khz` | kHz | 902,063–927,937 | 915,000，暂定 | 125 kHz 信道位于板卡的 902–928 MHz 频段内。同一网络使用同一值。 |
| 发射功率 | `tx-power-dbm` | dBm | −9 至 22 | 22 | SX1262 请求输出功率。区域配置按 1.0 dB 余量并换算为 EIRP 检查。 |
| 区域射频配置 | `rf-profile` | | [区域射频配置](RF_PROFILES.md#profiles)中的名称 | 无 | 必填。记录保存配置 ID 和修订号。 |
| 天线增益 | `antenna-gain-dbi` | dBi，一位小数 | −10.0 至 30.0 | 0.0 | 取自天线数据手册或实测 |
| 馈线损耗 | `feeder-loss-db` | dB，一位小数 | 0.0 至 30.0 | 0.0 | 射频与天线之间的线缆、接头和衰减器 |
| 带通滤波器 | `band-filter` | | `none`、`fitted` | `none` | 运营方的声明。固件只记录，不检查。 |
| 载荷上限 | `payload-bytes` | B | 1–64 | 32 | 网关：为每个位置预留并在 Beacon 中公布的 DATA 字节数。客户端：最大载荷，以及可接受的最大上限。同一网络使用同一值。[记录交付](#delivery-mode)至少需要 7 B。 |
| 负载类型 | `workload` | | `application`、`synthetic` | `synthetic`；使用 `ADAPTIVE_LORA_SECURE_APP_ONLY` 时为 `application` | 仅客户端。`synthetic` 在每个上报间隔排入一个台架样本：32 B；记录交付时若载荷上限减 6 B 更小，则取该值（默认上限下为 26 B）。`application` 只发送应用提交的数据。 |

凭据记录包含登记数量（1–128）、凭据代次和密钥。`AL08` 格式还包含网络设置的摘要。
记录由 `tools/secure_provision.py` 生成。

跨字段规则：

- 客户端的节点 ID 与网关 ID 不同，并且位于其凭据记录的登记范围内。
- 合成负载的客户端需要至少 32 B 的载荷上限。
- 角色记录中的角色和 ID 与凭据记录一致。
- 使用 `AL08` 时，频率、发射功率、载荷上限和区域配置 ID 与摘要一致。
- 客户端丢弃公布上限高于自身上限的 Beacon。
  超过公布上限的载荷以 `NOT_ADMITTED` 结束。

| 错误 | 含义 |
|---|---|
| `nvs_missing_or_unreadable`、`nvs_missing_or_length`、`nvs_read_failed` | 没有角色记录，例如新板卡；记录不是 24 B（架构 1）、32 B（架构 2）或 36 B（架构 3）；读取失败 |
| `config_corrupt` | 魔数、校验和、保留字节或射频标志错误 |
| `unsupported_schema` | 架构与记录长度不符，或高于 3 |
| `rf_profile_missing` | 记录有效但没有区域配置，例如所有架构 1 或 2 的记录 |
| 其他 `rf_*` 原因、`invalid_antenna_gain`、`invalid_feeder_loss` | 记录在本板卡上不满足其区域配置。[检查](RF_PROFILES.md#checks-before-the-radio-starts) |
| `schedule_gateway_frame_exceeds_access_rule`、`schedule_client_frame_exceeds_access_rule` | 最小准入报文加 2 秒看门狗预留，超过配置允许的发射时间。[调度可行性](RF_PROFILES.md#schedule-feasibility) |
| `invalid_role`、`invalid_network_id`、`invalid_node_id`、`invalid_gateway_id`、`invalid_hello_interval`、`invalid_frequency`、`invalid_tx_power`、`invalid_payload_ceiling`、`invalid_workload` | 字段超出范围 |
| `invalid_rf_profile`、`invalid_band_filter` | 控制台不认识该值 |
| `invalid_number`、`invalid_field_or_range` | 控制台拒绝非数字的值、超出范围的值或未知的键 |
| `nvs_open_failed`、`nvs_write_failed`、`nvs_verify_failed` | `config save` 无法写入角色记录，或回读内容不一致 |
| `gateway_id_mismatch`、`client_id_conflict`、`client_outside_registry` | 角色、ID 与登记范围不一致 |
| `synthetic_sample_exceeds_ceiling` | 合成负载客户端的上限低于 32 B |
| `security_missing`、`security_unavailable` | 没有凭据记录；密码模块或随机源未能启动 |
| `security_invalid_length`、`security_invalid_registry`、`security_duplicate_key`、`security_invalid_record` | 凭据记录损坏，或与角色记录不一致 |
| `security_profile_mismatch` | 角色记录与 `AL08` 摘要不一致 |
| `delivery_store_unavailable`、`delivery_restore_failed`、`delivery_payload_ceiling`、`delivery_queue_conflict`、`delivery_adapter_requires_on` | [交付模式](#delivery-mode)：存储、载荷上限，或已挂接的队列或接收端使链路无法启动 |

<a name="role-record-format"></a>

## 角色记录格式

架构 3 为 36 B，小端序：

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

固件仍可读取两种旧架构。架构 2 为 32 B：偏移 24 及之前的字段相同，偏移 15 和 25–27 为保留字节，校验和位于偏移 28。
架构 1 为 24 B：偏移 19 及之前的字段，偏移 7、14 和 15 为保留字节，校验和位于偏移 20。
两者都没有区域配置，因此板卡报告 `rf_profile_missing` 并停留在配置模式，控制台暂存旧字段。
固件启动时从不改写记录。`config save` 和配置工具写入架构 3。
[为旧记录添加区域射频配置](OPERATIONS.md#add-a-regional-rf-profile-to-an-older-record)

校验和检测意外损坏。每次保存都会回读记录并逐字节比较。

<a name="credential-network-profile-binding"></a>

## 凭据绑定网络配置

`AL08` 凭据以 7 B 数据的 SHA-256 摘要结尾：频率 kHz（u32，小端序）、发射功率 dBm（有符号字节）、
载荷上限（u8）和区域配置 ID（u8）。格式 2 的 `generation.json` 在 `network_profile` 中列出这四项，
安装工具在连接板卡之前将其与两条记录核对。`SECURE_PROFILE` 报告 `profile_binding=bound`。
旧 `AL07` 凭据没有摘要，加载时报告 `profile_binding=legacy,warning=legacy_unbound_profile`。

<a name="schedulability-and-memory"></a>

## 可调度性与内存

载荷上限影响日历。见[时隙容量](SCHEDULED_LINK.md#frame-capacity)和[准入](RF_PROFILES.md#schedule-feasibility)。
`SECURITY_MEMORY` 显示剩余堆、最小剩余堆和循环任务栈的最低余量。空口 v8 在板上未测量（NOT MEASURED）。[构建大小限制](../en/CI.md#what-each-check-does)

<a name="effective-configuration"></a>

## 实际生效的配置

启动或输入 `status` 后，`CONFIG` 显示角色、格式版本和配置，`RF_PROFILE` 显示射频检查，`STATUS` 显示
`protocol=8`。`SECURE_PROFILE` 显示 `schedule_version=5`、凭据代、会话及会话下界。
`RF_CONFIG` 在客户端显示 `sf_policy=gateway_slot`，在网关显示 `DATA_SNR` 或 `FIXED_SF`，配置失败时显示 `inactive`。
网关的 `SCHEDULE_CONFIG` 显示 `period_us=15000000`、`max_group=32`、`registered_count`、`scheduler` 和最长包的空口时间。

角色记录缺少射频配置时，`CONFIG` 显示 `scope=needs_rf_profile`。其他错误显示
`scope=inactive_defaults`。用 `validity` 查看原因。见[空口时间字段](RF_PROFILES.md#airtime-accounting)。

<a name="changing-a-setting"></a>

## 修改设置

修改在离线状态下进行，重启后生效。

1. **网络。** 用 `tools/secure_provision.py` 生成新记录，用 `tools/install_secure_nvs.py` 安装，
   步骤见[烧录指南](BENCH_RUNBOOK.md#provision-a-new-network)。修改频率、发射功率、载荷上限或区域配置时，
   每块活动板卡都需要新的凭据代次。对已经运行过的网络，请按
   [更换或撤销凭据](OPERATIONS.md#replace-or-revoke-credentials)操作，该步骤同时延续会话号。
2. **单块板卡。** 在配置模式下，`config set <键> <值>` 暂存修改，`config show` 显示修改，
   `config save` 校验整条角色记录、写入并要求重启。控制台只写角色记录。使用 `AL08` 时，
   四项绑定字段须保持该代次的值。重启后检查 `status`。运行中的板卡以 `secure_config_install_offline`
   拒绝 `config save`。

<a name="deployment-profiles"></a>

## 部署配置文件

部署配置文件是描述一个网络的 JSON 文件，供 `tools/secure_provision.py` 使用，不含密钥。
工具按固件规则检查两个角色的设置，并写入每条记录。网关记录的负载类型始终为 `application`。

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
| `profile_version` | 是 | 文件格式，2 |
| `network`、`gateway` | 是 | 网络 ID 和网关 ID |
| `clients` | 是 | 登记数量，1–128 |
| `frequency_khz`、`tx_power_dbm` | 是 | 站点的射频设置 |
| `rf_profile`、`antenna_gain_dbi`、`feeder_loss_db` | 是 | 区域配置名称、天线增益和馈线损耗，最多一位小数 |
| `band_filter` | 否 | `true` 声明网关装有带通滤波器，默认 `false` |
| `revoke` | 否 | 本代次排除的客户端 ID，默认无 |
| `payload_bytes` | 否 | 载荷上限，默认 32 |
| `workload` | 否 | 客户端负载类型，默认 `synthetic` |
| `interval_ms` | 否 | 上报间隔，默认 3000 |

字段未知、缺失或重复，值超出范围，或区域配置不允许该网络时，工具在创建输出目录之前停止。
用 `--check` 代替 `--bin --out` 时，工具只校验设置，不写入任何文件。
轮换代次时使用 `--previous` 并修改 `revoke`。

```sh
python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile tools/profiles/bench-pair.json
```

[`tools/profiles/`](../../tools/profiles/) 提供两个示例：`US_FCC_15_249` 下 −5 dBm 的台架板对，
以及 `ID_920_923` 下 921.5 MHz 的八个应用客户端。两者都假定 2.0 dBi 天线。
使用前请确认站点的频率、EIRP 和空口占用。第三个文件 `site-template.json.example` 为空白模板，
填入各项数值之前工具拒绝使用。

不使用 `--profile` 时，`--clients`、`--frequency-khz`、`--tx-power-dbm`、`--rf-profile`、`--antenna-gain-dbi` 和
`--feeder-loss-db` 为必填，`--payload-bytes`、`--workload`、`--interval-ms`、`--band-filter` 和 `--revoke` 为可选。
`--network` 和 `--gateway` 默认为 1。
工具拒绝与 `--profile` 同时给出的网络参数。

<a name="delivery-mode"></a>

## 交付模式

| 模式 | 客户端 | 网关 |
|---|---|---|
| 记录交付（`on`，空白分区时的默认值） | `alora_fifo` 闪存分区保存八条记录。记录保留到获得 ACK 为止。 | 去掉 6 B 记录头并过滤重复记录 |
| 单样本交付（`off`） | RAM 中一个待发载荷 | 把载荷交给应用 |

`alora_fifo` 位于 `0x680000`，占 256 KiB。其中的载荷在闪存中不加密。记录头占用载荷上限中的 6 B，
因此记录交付要求上限大于 6 B。同一网络的所有板卡必须使用相同模式。存储缺失、不可读或不一致时，链路保持关闭。
重试前请检查分区表和所存身份。

`delivery on` 和 `delivery off` 停止接收新样本，等待本机待发样本发送完毕，保存设置并重启。
输入当前模式的命令可取消待定的切换。先切换客户端，最后切换网关。
客户端仍在发送时，`health` 显示其队列深度。

换回不支持记录交付的固件之前，按同样顺序把所有板卡切换为 `off`。保留新分区表和 NVS，
仅在应用分区偏移相同时使用旧应用镜像。安装新的凭据代次或更改网络、节点或网关 ID 之前，应先发送全部已存记录。
旧身份的已存记录会使板卡以 `delivery_store_unavailable` 停止。队列为空时板卡可以启动，但处于默认模式 `on`，
因此使用 `off` 的网络需要重新设置。
板卡上的闪存耗时、寿命和断电恢复未实测（NOT MEASURED）。

<a name="build-options"></a>

## 编译选项

两块板可以使用同一镜像。选择算法在网关执行。

| 环境 | 模式 |
|---|---|
| `heltec_wifi_lora_32_V3_secure` | 默认，自适应模式（Adaptive Mode） |
| `heltec_rotation` | 轮换模式（Rotation Mode），增加 `ADAPTIVE_LORA_ROTATION=1` |
| `native` | 主机测试 |

<a name="firmware-options"></a>

### 固件选项

| 宏 | 默认 | 效果 |
|---|---|---|
| `ADAPTIVE_LORA_FIXED_SF_COMPARISON` | 未定义 | 定义后，每个 DATA 时隙为 SF7。 |
| `ADAPTIVE_LORA_SECURE_APP_ONLY` | 未定义 | 定义后，格式 1 及控制台暂存配置的默认负载为 application。 |
| `ADAPTIVE_LORA_LOOP_WATCHDOG` | `1` | 断点调试时可设为 `0`。默认循环 5 s 未通过则复位。 |

<a name="duty-cycle-pricing"></a>

有限额配置见 [Beacon 节拍](RF_PROFILES.md#airtime-accounting)。

<a name="build-an-option-image"></a>

### 构建选项镜像

```sh
pio run -e heltec_wifi_lora_32_V3_secure
pio run -e heltec_rotation
```

<a name="host-options"></a>

### 主机选项

主机环境定义 `ADAPTIVE_LORA_NATIVE_TEST=1`。使用外部 Mbed TLS 3.6.6 源码时，
用 `ADAPTIVE_LORA_MBEDTLS_DIR` 指定目录。[CI 设置](../en/CI.md#set-up-the-tools)

<a name="module-boundaries"></a>

## 模块边界

参见[仓库地图](../agents/REPO_MAP.md#firmware)。

<a name="compile-time-parameters"></a>

## 编译期参数

[空口参考](SCHEDULED_LINK.md#wire-format)定义 15 s 日历、最多 32 个时隙、最多 128 个注册客户端及 SF 规则。射频配置和板卡头文件定义区域与板卡限制。
