# 配置

[首页](../../README.zh-CN.md) · [烧录与现场测试](BENCH_RUNBOOK.md) · [协议](SCHEDULED_LINK.md) · [区域射频配置](RF_PROFILES.md) · [保证矩阵（英文）](../en/ASSURANCE.md) · [English](../en/CONFIGURATION.md)

本页列出每项设置、保存它的记录以及[编译选项](#build-options)。固件在启动时、射频启动之前校验已配置的设置。
值超出范围、记录损坏、架构版本更新，或记录不满足其[区域射频配置](RF_PROFILES.md)时，
射频保持关闭，板卡停留在配置模式。

<a name="lifecycle"></a>

## 生命周期

| 生命周期 | 何时改变 | 来源 | 设置 |
|---|---|---|---|
| 编译期不变量 | 随固件版本 | `include/radio_config.h`、`include/project_config.h`、`src/common/protocol/`、`src/app/adr_policy.h` | 调制、SF、帧周期、保护时间、加密时间、帧和缓冲区大小、登记上限、ADR 参数。同一网络的所有板卡必须一致。 |
| 板卡配置 | 随构建环境 | `include/board_profile.h` | SX1262 引脚、SPI 时钟、TCXO、稳压方式、PA 过流限制、射频频段、发射功率范围 |
| 编译选项 | 随选项构建 | [编译选项](#build-options) | 调度器、ADR 规则、固定 SF 基线、SF 选项、默认负载、主循环看门狗 |
| 配置期设置 | 离线写入后重启 | `alora_nvs`：角色记录 `alora_v7cfg/device`、凭据记录 `alora_sec/v7` | [站点和网络设置](#provisioned-settings)、密钥 |
| 会话顺序 | 网关每次开始会话时，以及客户端确认更新的会话时 | `alora_nvs`：`alora_ses/gateway`、`alora_ses/floor`，各 4 B | 网关最近的会话号，客户端确认过的最高会话号。记录缺失时读为 0，客户端记录不可读时也读为 0。网关记录不可读时不开始会话。NVS 镜像会替换这两条记录（ADR-071）。[恢复会话](OPERATIONS.md#recover-a-gateway-session) |
| 协商 | 每帧，在签名的空口 v7 报文中 | Beacon 和 Grant | 帧周期、名单中每个位置的字节上限、DATA SF |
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
- 客户端丢弃公布上限高于自身上限的 Beacon，并记录 `V3_DROP` 和 `invalid_group`。
  超过公布上限的载荷以 `NOT_ADMITTED` 结束。

| 错误 | 含义 |
|---|---|
| `nvs_missing_or_unreadable`、`nvs_missing_or_length`、`nvs_read_failed` | 没有角色记录，例如新板卡；记录不是 24 B（架构 1）、32 B（架构 2）或 36 B（架构 3）；读取失败 |
| `config_corrupt` | 魔数、校验和、保留字节或射频标志错误 |
| `unsupported_schema` | 架构与记录长度不符，或高于 3 |
| `rf_profile_missing` | 记录有效但没有区域配置，例如所有架构 1 或 2 的记录 |
| 其他 `rf_*` 原因、`invalid_antenna_gain`、`invalid_feeder_loss` | 记录在本板卡上不满足其区域配置。[检查](RF_PROFILES.md#checks-before-the-radio-starts) |
| `schedule_gateway_frame_exceeds_access_rule`、`schedule_client_frame_exceeds_access_rule` | 最大的帧加 2 秒看门狗时间超过区域配置允许的发射时间。[调度可行性](RF_PROFILES.md#schedule-feasibility) |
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

所有缓冲区都能容纳 64 B 的 DATA 上限，因此载荷上限不改变内存上界。上限越大，每帧的客户端越少，一轮越长。
[容量表](SCHEDULED_LINK.md#frame-capacity)按 32 B 计算。主机测试对 1 至 64 B 的每个上限和每个 DATA SF，
在一轮内轮询全部 128 个登记位置各一次。

![默认固件映像的内部 SRAM、静态运行时对象和闪存布局](../research/figures/firmware-memory.svg)

应用的热路径不使用堆。一个 37,248 B 的静态对象容纳缓冲区。堆供任务栈、驱动、NVS 和 Mbed TLS 使用。
`event=SECURITY_MEMORY` 报告空闲堆、其最低值和主循环任务未使用的栈，这些值在本版本未实测（NOT MEASURED）。
静态 RAM 超过 61,440 B 或程序超过 524,288 B 时构建失败。[大小限制（英文）](../en/CI.md)

<a name="effective-configuration"></a>

## 实际生效的配置

启动时和执行 `status` 时，固件报告正在使用的值：

```text
event=CONFIG,scope=loaded,role=CLIENT,network_id=7,node_id=2,gateway_id=1,schema=3,validity=valid,hello_interval_ms=3000,frequency_khz=921500,tx_power_dbm=14,payload_ceiling_bytes=48,workload=application,stored_schema=3
event=RF_PROFILE,profile=ID_920_923,revision=1,table_version=1,evidence=verified,antenna_gain_ddbi=20,feeder_loss_ddb=5,band_filter=1,eirp_ddbm=165,eirp_limit_ddbm=200,duty_ppm=10000,duty_window_s=3600,tx_allowed=1,reason=ok
event=RF_CONFIG,board=heltec_wifi_lora_32_v3,frequency_khz=921500,tx_power_dbm=14,bandwidth_khz=125,coding_rate=4/5,preamble_symbols=8,sync_word=0x12,control_sf=9,data_sf=7-10,ocp_ma=140,band_khz=902000-928000,sf_policy=gateway_grant
event=AIRTIME,limited=1,tx_us=0,transmissions=0,refused=0,reserved_tx_us=0,calendar_us=0,frames_deferred=0,window_used_us=36000000,window_limit_us=36000000,window_s=3600,available_us=0,airtime_wait=0
```

`sf_policy` 在客户端为 `gateway_grant`，在网关为 ADR 规则或 `FIXED_SF`，错误使射频保持关闭时为 `inactive`。`AIRTIME` 的说明见
[空口时间核算](RF_PROFILES.md#airtime-accounting)。网关的 `SCHEDULE_CONFIG` 另外给出帧周期、登记数量、
调度器、ADR 规则和 SF 选项。`STATUS` 报告版本、空口版本和主循环看门狗。
处于配置模式的板卡在记录没有区域配置时报告 `scope=needs_rf_profile`。其他错误均报告
`scope=inactive_defaults`，原因见 `validity`。角色记录缺失或被拒绝时，各行显示内置默认值，而不是记录内容。
此时无论原因为何，`RF_PROFILE` 都报告 `reason=rf_profile_missing`，因此应以 `validity` 为准。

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

默认固件为不带选项的 `pio run -e heltec_wifi_lora_32_V3_secure`。每个选项都是编译期宏。
同一轮测试的所有板卡使用相同选项，并随试验一同记录，[固定 SF 一致性测试（英文）](../en/EXPERIMENT_PROCEDURES.md#two-board-conformance-test)中改变的网关调度选项除外。
[工具链配置（英文）](../agents/VERIFY.md#prerequisites)

<a name="firmware-options"></a>

### 固件选项

| 宏 | 取值 | 默认 | 作用 | 串口状态 |
|---|---|---|---|---|
| `ADAPTIVE_LORA_SCHEDULER` | `0`、`1` | `0` | 网关的分组选择：`0` 轮换模式，`1` 新鲜度模式（ADR-075）。[轮换调度](SCHEDULED_LINK.md#rotating-schedule) | `scheduler=ROTATION` 或 `FRESHNESS` |
| `ADAPTIVE_LORA_GATEWAY_DUTY_PRICING` | `0`、`1`、`2` | `0` | 实验选项，需要 `ADAPTIVE_LORA_SCHEDULER=1`。剩余占空比时间不足时生效，并改变[所发送的分组](#duty-cycle-pricing)：`1` 计算年龄平方的降幅，`2` 计算年龄的降幅。 | 没有单独显示 |
| `ADAPTIVE_LORA_ADR_RULE` | `0`、`1`、`2` | `0` | SF 规则：`0` 交付窗口（算法 3），`1` EWMA 余量，`2` 卡尔曼余量。在单条强链路、20 % 随机干扰的模型中，规则 `0` 有 78.5 % 的时间高于所需 SF，规则 `1` 和 `2` 为 0.06 %。出现 9 dB 遮挡后规则 `0` 反应更快（`python tools/adr_sim.py --seed 42`）。[ADR 规则](SCHEDULED_LINK.md#adaptation-and-recovery) | `adr_rule=LEGACY`、`MARGIN_EWMA` 或 `MARGIN_KALMAN` |
| `ADAPTIVE_LORA_FIXED_SF_COMPARISON` | 定义即启用 | 关 | 网关把所有 DATA 时隙授权为 SF7，作为基线 | `adr_rule=FIXED_SF` |
| `ADAPTIVE_LORA_REQUEST_SF_START` | `0`、`1` | `0` | 尚未接收 DATA 的会话，以首个 Request 余量支持的最低 DATA SF 启动试用。它依赖 Request 与 DATA 的 SNR 偏移，该偏移尚未标定（ADR-060）。 | `adr_options=request_sf_start` |
| `ADAPTIVE_LORA_EARLY_DOWNSHIFT` | `0`、`1` | `0` | 已锁定的客户端在三次而非六次首传成功后试用低一级 SF。SNR 或余量条件不变。 | `adr_options=early_downshift` |
| `ADAPTIVE_LORA_SF10_RETRY` | `0`、`1` | `0` | Request 余量支持 SF10 时，SF10 试用可承受一次丢失（ERR-095） | `adr_options=sf10_retry` |
| `ADAPTIVE_LORA_SECURE_APP_ONLY` | 定义即启用 | 关 | 使 `application` 成为架构 1 记录和控制台暂存的默认负载类型。架构 2 或 3 记录中的负载类型优先。 | `workload=application`、`auto_sample=0` |
| `ADAPTIVE_LORA_LOOP_WATCHDOG` | `0`、`1` | `1` | 启动流程结束后，主循环 5 秒未返回时复位板卡。仅在断点调试时设为 `0`。 | `loop_watchdog=1` 或 `0` |

<a name="duty-cycle-pricing"></a>

**占空比计价。** 在新鲜度模式下启用该选项后，只有以下条件全部成立时才生效：

- 窗口的占空比限额不足以在每个 15 s 周期发送一个八客户端帧；
- 该限额的未用部分低于五个八客户端帧的网关发射时间（窗口为 1 小时时）；
- 可用空口时间减去 2 s 预留后，仍足够发送一个单客户端帧。

否则按新鲜度模式照常选择分组。位置顺序与新鲜度模式相同：逾期位置在前，其余按增益排序。
网关逐个加入位置，跳过放不进 15 s 帧的位置。遇到第一个所需时间超过“可用空口时间减 2 s”的分组即停止，
并对此前的每个分组评分。评分为增益之和除以预期的网关发射时间：Beacon 时间，加上至少收到一个 Request 的概率乘以 Grant 和四个位图的时间。
逾期位置最多的分组优先，其次为评分最高的分组。整帧和每个报文的空口时间检查保持不变。

多个 SF 选项用 `+` 连接，例如 `adr_options=request_sf_start+sf10_retry`。默认固件报告 `adr_options=none`。
关闭标为“定义即启用”的宏时应省略该宏，因为值 `0` 仍算定义。客户端接受两种调度器的分组和每种 ADR 规则的 Grant。
默认关闭的功能只有主机和模型结果，空口未实测（NOT MEASURED）。[结果（英文）](../research/README.md)

<a name="build-an-option-image"></a>

### 构建选项镜像

新鲜度模式使用 `pio run -e heltec_freshness`，或在 VS Code 的环境列表中选择 `heltec_freshness`。
该预设只增加 `-DADAPTIVE_LORA_SCHEDULER=1`。选择 `heltec_wifi_lora_32_V3_secure` 可切回轮换模式。

其他每组选项使用独立的构建目录。以下四组选项、该预设和默认固件构成 [CI（英文）](../en/CI.md)的固件矩阵。

| 构建目录 | `PLATFORMIO_BUILD_SRC_FLAGS` |
|---|---|
| `.pio/secure-app-build` | `-DADAPTIVE_LORA_SECURE_APP_ONLY=1` |
| `.pio/secure-ewma-options` | `-DADAPTIVE_LORA_ADR_RULE=1 -DADAPTIVE_LORA_REQUEST_SF_START=1 -DADAPTIVE_LORA_EARLY_DOWNSHIFT=1 -DADAPTIVE_LORA_SF10_RETRY=1` |
| `.pio/secure-kalman-debug` | `-DADAPTIVE_LORA_ADR_RULE=2 -DADAPTIVE_LORA_LOOP_WATCHDOG=0` |
| `.pio/secure-fixed-sf` | `-DADAPTIVE_LORA_FIXED_SF_COMPARISON=1` |

POSIX 终端：

```sh
PLATFORMIO_BUILD_DIR=.pio/secure-app-build PLATFORMIO_BUILD_SRC_FLAGS='-DADAPTIVE_LORA_SECURE_APP_ONLY=1' pio run -e heltec_wifi_lora_32_V3_secure
```

PowerShell，使用仅用于该组选项的终端：

```powershell
$env:PLATFORMIO_BUILD_DIR = '.pio/secure-app-build'
$env:PLATFORMIO_BUILD_SRC_FLAGS = '-DADAPTIVE_LORA_SECURE_APP_ONLY=1'
pio run -e heltec_wifi_lora_32_V3_secure
```

上传时沿用相同的目录和参数，并加上 `-t upload --upload-port COMx`，其中端口为实际观察到的端口。
安装工具使用同一构建产物，例如 `--build-dir .pio/build/heltec_freshness`。
然后发送 `status`，核对报告的选项。[烧录与配置](BENCH_RUNBOOK.md)

<a name="host-options"></a>

### 主机选项

| 名称 | 类型 | 作用 |
|---|---|---|
| `ADAPTIVE_LORA_NATIVE_TEST` | 由 `env:native` 设置的宏 | 用主机替身构建正式模块。固件构建不得设置。 |
| `ADAPTIVE_LORA_LONG_SOAK` | 宏 | 使 `test_secure_link` 只包含 128 客户端静止轮换测试：`1` 运行种子 41–48，或指定 41 到 48 中的一个种子 |
| `ADAPTIVE_LORA_MBEDTLS_DIR` | 环境变量 | 主机测试使用的 Mbed TLS 3.6.6 源码目录，用于源码不在 PlatformIO 包目录时 |

主机测试通过 `PLATFORMIO_BUILD_FLAGS` 传入宏，例如
`PLATFORMIO_BUILD_FLAGS=-DADAPTIVE_LORA_SF10_RETRY=1 pio test -e native -f test_adr_policy -f test_secure_link`。
[验证矩阵（英文）](../agents/VERIFY.md#verification-matrix)

<a name="module-boundaries"></a>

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
[`tools/test_architecture.py`](../../tools/test_architecture.py) 检查这些规则。

<a name="compile-time-parameters"></a>

## 编译期参数

| 参数 | 值 | 来源 |
|---|---|---|
| 调制 | BW125、CR 4/5、前导码 8、显式报头、CRC、同步字 0x12 | `include/radio_config.h` |
| 扩频因子 | 控制 SF9，DATA SF7–SF10 | `include/radio_config.h` |
| 帧 | 15 秒，帧尾预留 300 ms | `multiclient_protocol.h` |
| 射频保护与换频提前量 | 80 ms 和 20 ms | `multiclient_protocol.h` |
| 加密时间 | 对称 40 ms，签名 200 ms，验签 300 ms | `secure_wire.h` |
| 长度 | 帧头 28 B，内层帧 96 B，报文 237 B，DATA 64 B | `project_config.h`、`secure_wire.h` |
| 分组与重传 | 每帧最多 8 个客户端，4 次尝试，4 个重传时隙 | `multiclient_protocol.h` |
| 登记 | 最多 128 个客户端 | `multiclient_protocol.h` |
| SF 策略 | `kAdrParams`，`params_version` 6 | `src/app/adr_policy.h` |
| 区域配置 | 表版本 1，四个配置 | `include/regional_profiles.h` |
