# 配置

[首页](../../README.zh-CN.md) · [安装与现场测试](BENCH_RUNBOOK.md) · [协议](SCHEDULED_LINK.md) · [区域射频配置](RF_PROFILES.md) · [保证矩阵（英文）](../en/ASSURANCE.md) · [English](../en/CONFIGURATION.md)

在此查询设置的取值、修改方法和启动错误。固件先校验配置，再打开射频。
值超出范围、记录损坏、schema 版本过新或不符合[区域射频配置](RF_PROFILES.md)时，板卡停留在配置模式，射频保持关闭。

| 要查什么 | 入口 |
|---|---|
| 取值范围或默认值 | [配置期设置](#provisioned-settings)、[编译期参数](#compile-time-parameters) |
| 板卡已加载的设置 | [实际生效的配置](#effective-configuration) |
| 射频未启动的原因 | [启动错误](#start-errors) |
| 如何修改单块板卡或整个网络 | [修改设置](#changing-a-setting)、[部署配置文件](#deployment-profiles) |
| 如何改变交付方式或构建其他镜像 | [交付模式](#delivery-mode)、[编译选项](#build-options) |
| 设置存放在哪里、何时改变 | [生命周期](#lifecycle)、[角色记录格式](#role-record-format)、[凭据绑定网络配置](#credential-network-profile-binding) |
| 固件资源上限及各模块使用的设置 | [可调度性与内存](#schedulability-and-memory)、[模块边界](#module-boundaries) |

<a name="effective-configuration"></a>

## 实际生效的配置

启动时和执行 `status` 时，固件报告正在使用的值：

```text
event=CONFIG,scope=loaded,role=CLIENT,network_id=7,node_id=2,gateway_id=1,schema=3,validity=valid,hello_interval_ms=3000,frequency_khz=921500,tx_power_dbm=14,payload_ceiling_bytes=48,workload=application,stored_schema=3
event=RF_PROFILE,profile=ID_920_923,revision=1,table_version=1,evidence=verified,antenna_gain_ddbi=20,feeder_loss_ddb=5,band_filter=1,eirp_ddbm=165,eirp_limit_ddbm=200,duty_ppm=10000,duty_window_s=3600,tx_allowed=1,reason=ok
event=RF_CONFIG,board=heltec_wifi_lora_32_v3,frequency_khz=921500,tx_power_dbm=14,bandwidth_khz=125,coding_rate=4/5,preamble_symbols=8,sync_word=0x12,control_sf=9,data_sf=7-10,ocp_ma=140,band_khz=902000-928000,sf_policy=gateway_slot
event=AIRTIME,limited=1,tx_us=0,transmissions=0,refused=0,reserved_tx_us=0,calendar_us=0,frames_deferred=0,window_used_us=0,window_limit_us=36000000,window_s=3600,available_us=0,airtime_wait=0
```

| 串口行 | 查阅内容 |
|---|---|
| `CONFIG` | 已加载的角色与设置。配置模式中，`scope=needs_rf_profile` 表示记录缺少区域配置。其他错误报告 `scope=inactive_defaults`，原因见 `validity`。角色记录缺失或被拒绝时，显示内置默认值。 |
| `RF_PROFILE` | 区域配置和发射许可。角色记录缺失或被拒绝时，显示与 `validity` 相同的原因。 |
| `RF_CONFIG` | `sf_policy` 在客户端为 `gateway_slot`，在网关为 `DATA_SNR` 或 `FIXED_SF`，有错误使射频关闭时为 `inactive`。 |
| `AIRTIME` | `available_us` 启动时为 0，随后随时间增长。见[空口时间核算](RF_PROFILES.md#airtime-accounting)。 |
| `STATUS` | 固件版本、`protocol=11` 和主循环看门狗 |
| `SECURE_PROFILE` | `schedule_version=8`、凭据代次、会话、会话下界及其是否已写入闪存（`floor_saved`） |
| `SCHEDULE_CONFIG`（网关） | `period_us=7500000`（一帧）、`max_group=64`（Beacon 表项上限）、`registered_count`、`scheduler` 和最长报文的空口时间 |

<a name="provisioned-settings"></a>

## 配置期设置

| 字段 | 控制台键 | 单位 | 范围 | 默认值 | 说明 |
|---|---|---|---|---|---|
| 角色 | `role` | | `gateway`、`client` | 未设置 | 必须设置 |
| 网络 ID | `network-id` | | 1–65535 | 1 | |
| 节点 ID | `node-id` | | 1–65534 | 2 | 网关的节点 ID 等于网关 ID |
| 网关 ID | `gateway-id` | | 1–65534 | 1 | |
| 上报间隔 | `hello-interval-ms` | ms | 1000–3,600,000 | 3000 | 仅用于合成负载。1 % 限制下用 10,000（[原因](BENCH_RUNBOOK.md#provision-a-new-network)）。 |
| 信道频率 | `frequency-khz` | kHz | 902,063–927,937 | 915,000，暂定 | 125 kHz 信道位于板卡的 902–928 MHz 频段内。同一网络使用同一值。 |
| 发射功率 | `tx-power-dbm` | dBm | −9 至 22 | 22 | 请求的 SX1262 输出功率。区域配置按 1.0 dB 余量并换算为 EIRP 检查。 |
| 区域射频配置 | `rf-profile` | | [区域射频配置](RF_PROFILES.md#profiles)中的名称 | 无 | 必填。记录保存配置 ID 和修订号。 |
| 天线增益 | `antenna-gain-dbi` | dBi，一位小数 | −10.0 至 30.0 | 0.0 | 取自天线数据手册或实测 |
| 馈线损耗 | `feeder-loss-db` | dB，一位小数 | 0.0 至 30.0 | 0.0 | 射频与天线之间的线缆、接头和衰减器 |
| 带通滤波器 | `band-filter` | | `none`、`fitted` | `none` | 运营方的声明。固件只记录，不检查。 |
| 载荷上限 | `payload-bytes` | B | 7–64 | 32 | 网关：为每个位置预留并在 Beacon 中公布的 DATA 字节数。客户端：最大载荷，以及可接受的最大上限。同一网络使用同一值。记录头占 6 B。控制台也接受 1 至 6 B。低于 6 B 时无法启动；启用记录交付的客户端至少需要 7 B。 |
| 负载类型 | `workload` | | `application`、`synthetic` | `synthetic`；使用 `ADAPTIVE_LORA_SECURE_APP_ONLY` 时为 `application` | 仅客户端。`synthetic` 在每个上报间隔排入一个台架样本：32 B；若载荷上限减 6 B 更小，则取该值（默认上限下为 26 B）。`application` 只发送应用提交的数据。 |

凭据记录包含登记数量（1–128）、凭据代次和密钥。`AL08` 格式还包含网络设置的摘要。
记录由 `tools/secure_provision.py` 生成。

跨字段规则：

- 客户端的节点 ID 与网关 ID 不同，并且位于其凭据记录的登记范围内。
- 合成负载的客户端需要至少 32 B 的载荷上限。
- 角色记录中的角色和 ID 与凭据记录一致。
- 使用 `AL08` 时，频率、发射功率、载荷上限和区域配置 ID 与摘要一致。
- 客户端丢弃公布上限高于自身上限的 Beacon。
  超过公布上限的载荷以 `NOT_ADMITTED` 结束。

<a name="start-errors"></a>

### 启动错误

`CONFIG_INVALID` 和 `CONFIG` 的 `validity` 字段给出原因。下表的“新镜像”表示
[给每块板使用新的凭据代次](OPERATIONS.md#replace-or-revoke-credentials)。

| 错误 | 含义 | 处理 |
|---|---|---|
| `nvs_missing_or_unreadable`、`nvs_missing_or_length`、`nvs_read_failed` | 没有角色记录，例如新板卡；记录不是 24 B（schema 1）、32 B（schema 2）或 36 B（schema 3）；读取失败 | 新板卡安装自己的镜像。否则按 RESET。若仍有错误，在控制台把所有字段设为当前代次的值，执行 `config save` 和 `reboot`。 |
| `config_corrupt` | 魔数、校验和、保留字节或射频标志错误 | 在控制台把所有字段设为当前代次的值，执行 `config save` 和 `reboot` |
| `unsupported_schema` | schema 与记录长度不符，或高于 3 | 烧录网络所用的固件版本 |
| `rf_profile_missing` | 记录有效但没有区域配置，例如所有 schema 1 或 2 的记录 | [添加区域配置](OPERATIONS.md#add-a-regional-rf-profile-to-an-older-record) |
| 其他 `rf_*` 原因、`invalid_antenna_gain`、`invalid_feeder_loss` | 记录在本板卡上不满足其区域配置。[检查](RF_PROFILES.md#checks-before-the-radio-starts) | 修正部署配置，再安装新镜像 |
| `schedule_gateway_frame_exceeds_access_rule`、`schedule_client_frame_exceeds_access_rule` | 最小准入情形加 2 s 看门狗预留，超过配置允许的发射时间。[调度可行性](RF_PROFILES.md#schedule-feasibility) | 降低载荷上限，或选择另一个获准使用的配置，再安装新镜像 |
| `invalid_role`、`invalid_network_id`、`invalid_node_id`、`invalid_gateway_id`、`invalid_hello_interval`、`invalid_frequency`、`invalid_tx_power`、`invalid_payload_ceiling`、`invalid_workload` | 字段超出范围 | 在控制台修正字段。频率、功率和载荷上限必须与当前代次一致。 |
| `gateway_id_mismatch`、`client_id_conflict`、`client_outside_registry` | 角色、ID 与登记范围不一致 | 在控制台修正角色和 ID |
| `synthetic_sample_exceeds_ceiling` | 合成负载客户端的上限低于 32 B | 在控制台设置 `workload application`，或提高 `payload_bytes` 后安装新镜像 |
| `record_payload_ceiling`、`delivery_payload_ceiling` | 容不下 6 B 记录头和一个字节的数据 | 将 `payload_bytes` 提高到至少 7，再安装新镜像 |
| `security_missing` | 没有凭据记录 | 安装本板卡的镜像 |
| `security_unavailable` | 密码模块或随机源未能启动 | 按 RESET。若仍有错误，更换板卡。 |
| `security_invalid_length`、`security_invalid_registry`、`security_duplicate_key`、`security_invalid_record` | 凭据记录损坏，或与角色记录不一致 | 用 `--replace` 重新安装本板卡的镜像。若安装工具拒绝，见[数据含义不明确时](OPERATIONS.md#if-the-installer-reports-ambiguous-data)。 |
| `security_profile_mismatch` | 角色记录与 `AL08` 摘要不一致 | [单块板卡的处理](OPERATIONS.md#replace-or-revoke-credentials) |
| `client_boot_counter_unavailable` | 客户端无法读取或保存启动号。闪存故障，或计数器损坏或耗尽。 | 按 RESET。若仍有错误，安装新镜像以启用新计数器。若问题仍然存在，更换板卡。 |
| `delivery_store_unavailable` | 仅客户端。有旧凭据的样本，或存储已损坏 | 见[样本存储无法打开时](OPERATIONS.md#if-the-sample-store-does-not-open)。先不要擦除。 |
| `delivery_restore_failed` | 存储可读，但已存样本不符合要求：样本大于载荷上限，或两个样本的记录序号相同 | 先不要擦除。若载荷上限曾被调低，恢复原来的 `payload-bytes` 并等待队列排空。否则按[第 2 步](OPERATIONS.md#if-the-sample-store-does-not-open)复制存储，保留板卡待查。 |
| `volatile_queue_unavailable` | 使用 `delivery off` 时，RAM 队列未能启动 | 按 RESET。若仍有错误，保留板卡待查。 |
| `delivery_queue_conflict`、`record_queue_required` | 仅限自定义固件。在记录交付之外还挂接了队列，或队列缺少记录头。 | 修正[应用接入](SCHEDULED_LINK.md#integration) |

控制台拒绝下列命令时，已存记录保持不变：

| 错误 | 含义 | 处理 |
|---|---|---|
| `invalid_rf_profile`、`invalid_band_filter`、`invalid_number`、`invalid_field_or_range` | 值或键未知、值不是数字，或超出范围 | 使用[配置表](#provisioned-settings)中的值重新发送命令 |
| `invalid_command`、`too_many_tokens`、`line_too_long` | 不是 `help` 列出的命令、超过 6 个词，或一行超过 127 个字符或含有可打印 ASCII 以外的字符 | 重新发送命令 |
| `nvs_open_failed`、`nvs_write_failed`、`nvs_verify_failed` | `config save` 无法写入角色记录，或回读内容不一致 | 重试一次。若仍有错误，更换板卡。 |

<a name="changing-a-setting"></a>

## 修改设置

| 修改对象 | 操作 |
|---|---|
| 频率、发射功率、载荷上限或区域配置 | 用 `tools/secure_provision.py` 生成新代次，再用 `tools/install_secure_nvs.py` 安装到每块活动板卡。新网络按[首次配置](BENCH_RUNBOOK.md#provision-a-new-network)操作，已运行的网络按[更换凭据](OPERATIONS.md#replace-or-revoke-credentials)延续会话号。 |
| 单块板卡的角色记录 | 在配置模式下用 `config set <键> <值>` 暂存，`config show` 核对，`config save` 校验并保存。使用 `AL08` 时保留绑定字段的代次值。重启后查 `status`。运行中的板卡以 `secure_config_install_offline` 拒绝保存。 |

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
| 不使用闪存的交付（`off`） | RAM 中保留一条记录。新样本会替换它，即使旧记录正在等待 ACK。八次尝试失败后丢弃，复位也会丢失。 | 同上 |

`alora_fifo` 在 `0x680000` 处占 256 KiB，载荷以明文保存。客户端的存储缺失、不可读或最新条目损坏时链路保持关闭，
损坏的旧条目会在启动时丢弃。网关仍可启动，并报告 `DELIVERY_MODE` 为 `blocked`。重试前核对分区表和存储中的身份。
载荷上限为 6 B 时，直接端口需等待仅含记录头的记录处理完毕，期间返回 `BUSY`。

| 操作 | 步骤 |
|---|---|
| 切换或取消交付模式 | 发送 `delivery on` 或 `delivery off`。板卡停止接受新样本，发送待发记录后保存并重启。发送当前模式可取消待执行的切换。用 `health` 查客户端队列深度，网关接受两种模式的客户端。 |
| 更换代次、网络、节点或网关 ID | 先排空队列。旧身份的记录使板卡报告 `delivery_store_unavailable`。队列为空时按默认模式 `on` 启动，需要时再设为 `off`。 |
| 回退到不支持记录交付的固件 | 先将客户端切换到 `off`，再切换网关。保留分区表和 NVS，仅在应用偏移量相同时使用旧应用镜像。 |

板卡上的闪存耗时、磨损和断电恢复均未实测（NOT MEASURED）。

<a name="build-options"></a>

## 编译选项

网关和所有客户端须使用同一模式：自适应客户端在轮换网关下发出的 SF10 救援报文不会被接收。
两种角色使用同一镜像，表内时隙由网关选择。轮换模式镜像的客户端不声明采样时间，只有在整个跨度内没有表内时隙时才使用开放时隙。主机测试在两侧使用同一镜像。

| 环境 | 模式 |
|---|---|
| `heltec_wifi_lora_32_V3_secure` | 默认，自适应模式（Adaptive Mode） |
| `heltec_rotation` | 轮换模式（Rotation Mode），增加 `ADAPTIVE_LORA_ROTATION=1` |
| `heltec_static_tdma` | 静态 TDMA 对比镜像，增加 `ADAPTIVE_LORA_STATIC_TDMA=1` |
| `native` | 主机测试 |

<a name="firmware-options"></a>

### 固件选项

| 宏 | 取值 | 默认 | 作用 | 串口状态 |
|---|---|---|---|---|
| `ADAPTIVE_LORA_ROTATION` | `0`、`1` | `0` | 网关的[时隙选择](SCHEDULED_LINK.md#slot-selection)：`0` 自适应模式，`1` 轮换模式。`heltec_rotation` 构建会设置它。 | `scheduler=adaptive` 或 `rotation` |
| `ADAPTIVE_LORA_STATIC_TDMA` | `0`、`1` | `0` | 两种角色均使用静态 TDMA 计划。仅在 `ADAPTIVE_LORA_ROTATION=0` 时启用。 | `scheduler=static_tdma`、`plan_hash` |
| `ADAPTIVE_LORA_HELD_TURNS` | 1 或更大 | `4` | 暂留样本发送之后，已存记录连续获得的 DATA 次数。`1` 用于复现 [ADR-130](../en/DECISIONS.md#adr-130---newest-sample-and-stored-records-take-turns-one-by-one) 中未采用的方案。 | 无 |
| `ADAPTIVE_LORA_FIXED_SF_COMPARISON` | 定义即启用 | 关 | 所有表内时隙使用 SF7，作为基线。开放时隙仍为 SF9，救援时隙仍为 SF10。 | `sf_policy=FIXED_SF` |
| `ADAPTIVE_LORA_SECURE_APP_ONLY` | 定义即启用 | 关 | 使 `application` 成为 schema 1 记录和控制台暂存的默认负载类型。schema 2 或 3 记录中的负载类型优先。 | `workload=application`、`auto_sample=0` |
| `ADAPTIVE_LORA_LOOP_WATCHDOG` | `0`、`1` | `1` | 启动流程结束后，主循环 5 秒未返回时复位板卡。仅在断点调试时设为 `0`。 | `loop_watchdog=1` 或 `0` |

关闭标为“定义即启用”的宏时应省略该宏，因为值 `0` 仍算定义。自适应和轮换模式的客户端均接受这两种模式的表内时隙。自适应模式的网关还提供救援时隙。
两种模式都已在一对近距离板卡上运行。哪种模式在空口上的数据更新鲜，以及多客户端时的表现，均未实测（NOT MEASURED）。[板卡运行记录（英文）](../en/BUILD_MEMORY.md#iteration-104-board-runs)在规则从未见过的多种扰动同时出现的网络中，按网络调优的静态 TDMA 比自适应模式的数据更新鲜（`MODEL`）。代码和日志将这项模型基线称为 calendar。轮换模式用于板卡基线测试。[计划 9 的结果（英文）](../research/README.md#wire-v11-in-unseen-networks-plan-9)

存在发射时间限额时，自适应和轮换模式都遵循 [Beacon 节拍](RF_PROFILES.md#beacon-pacing)。

<a name="build-static-tdma-for-a-comparison"></a>

### 构建用于对比的静态 TDMA 镜像

可从[单客户端示例](../../tools/profiles/static-tdma-1.json)或[八客户端示例](../../tools/profiles/static-tdma-8.json)开始。两份示例均使用未经调优的值，负载上限为 32 B。设置客户端 ID、上报周期和 SF 或初始 SNR，然后生成写入闪存的计划。所有板卡使用同一构建产物。

```sh
python tools/static_tdma_plan.py tools/profiles/static-tdma-8.json include/static_tdma_plan.h
pio run -e heltec_static_tdma
```

生成工具输出循环长度、相对于未循环模型的每帧时隙数比值，以及各客户端的时隙份额差值。Sync 间隔向上取整到帧网格，并受网关的发射时间限额约束。`hold_ms` 须至少覆盖一个 Sync 间隔，`guard_us` 应覆盖这段时间的计时误差。计划可在区域配置限额内进一步收紧任一角色的 `*_duty_ppm`。配置的区域、注册表、ID、负载上限和客户端上报周期须与计划相符。两种角色均在 `STATUS` 和配置有效时的 `SCHEDULE_CONFIG` 中报告 `scheduler=static_tdma` 和 `plan_hash`。不匹配时射频保持关闭，原因见 `CONFIG_INVALID`。

`queue_records` 设为 `1` 时仅保留最新样本，设为 `8` 时最多排队八条记录。两种角色均在 `SCHEDULE_CONFIG` 中报告此设置。深度为八的队列优先发送从未发送的记录，再发送重发记录，每组都先取最新的一条。队列满时，移除等待重发的最旧记录来腾出空间。若没有可移除的记录，提交返回 `QUEUE_FULL`。内置采样器将被拒的样本保留为暂留样本，外部应用可调用 `holdSample()` 实现同样的处理。客户端使用易失性队列，避免复位后恢复已丢失发送次数的记录。切换已有客户端前须关闭闪存投递。

<a name="build-an-option-image"></a>

### 构建选项镜像

轮换模式使用 `pio run -e heltec_rotation`，或在 VS Code 的环境列表中选择它。
其他每组选项使用独立的构建目录。以下各组、轮换模式和默认固件构成 [CI（英文）](../en/CI.md)的固件矩阵。

| 构建目录 | `PLATFORMIO_BUILD_SRC_FLAGS` |
|---|---|
| `.pio/secure-app-build` | `-DADAPTIVE_LORA_SECURE_APP_ONLY=1` |
| `.pio/secure-no-watchdog` | `-DADAPTIVE_LORA_LOOP_WATCHDOG=0` |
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
安装工具使用同一构建产物，例如 `--build-dir .pio/build/heltec_rotation`。
然后发送 `status`，核对报告的选项。[烧录与配置](BENCH_RUNBOOK.md)

<a name="host-options"></a>

### 主机选项

| 名称 | 类型 | 作用 |
|---|---|---|
| `ADAPTIVE_LORA_NATIVE_TEST` | 由 `env:native` 设置的宏 | 用主机替身构建正式模块。固件构建不得设置。 |
| `ADAPTIVE_LORA_LONG_SOAK` | 宏 | 使 `test_secure_link` 只包含 128 个静止客户端的全覆盖测试：`1` 运行种子 41 至 48，或指定其中一个种子 |
| `ADAPTIVE_LORA_REPLAY_LOG` | 环境变量 | `test_schedule_replay` 重放的网关日志 |
| `ADAPTIVE_LORA_BENCH_SCENARIO` | 环境变量 | 使 `test_virtual_bench` 只运行一个场景，而不运行其测试：登记客户端数、工作客户端数、秒数、预热秒数、上报间隔秒数、Beacon 丢失比例、1 % 限额（`1` 或 `0`）、种子、闪存队列（`1` 或 `0`）。九项都必须给出，用逗号分隔 |
| `ADAPTIVE_LORA_WEAK_RETURN` | 环境变量 | `FIRST,LAST`：`test_virtual_bench` 不运行测试，而是输出这一范围内各随机种子下弱链路客户端的恢复时间 |
| `ADAPTIVE_LORA_HOST_EXPERIMENTS`、`ADAPTIVE_LORA_SANITIZE` | 宏、环境变量 | [夜间任务（英文）](../en/CI.md#what-each-check-does)中的长时间实验和 sanitizer 运行 |
| `ADAPTIVE_LORA_MBEDTLS_DIR` | 环境变量 | 主机测试使用的 Mbed TLS 3.6.6 源码目录，用于源码不在 PlatformIO 包目录时。[CI 设置（英文）](../en/CI.md#set-up-the-tools) |

主机测试通过 `PLATFORMIO_BUILD_FLAGS` 传入宏，例如
`PLATFORMIO_BUILD_FLAGS=-DADAPTIVE_LORA_ROTATION=1 pio test -e native -f test_wire_v9_pair`。
[验证矩阵（英文）](../agents/VERIFY.md#verification-matrix)

<a name="lifecycle"></a>

## 生命周期

| 生命周期 | 何时改变 | 来源 | 设置 |
|---|---|---|---|
| 编译期不变量 | 随固件版本 | `include/radio_config.h`、`include/project_config.h`、`src/common/protocol/`、`src/common/protocol/demand_schedule.h` | 调制、SF、帧周期、保护时间、加密时间、帧和缓冲区大小、登记上限、ADR 参数。同一网络的所有板卡必须一致。 |
| 板卡配置 | 随构建环境 | `include/board_profile.h` | SX1262 引脚、SPI 时钟、TCXO、稳压方式、PA 过流限制、射频频段、发射功率范围 |
| 编译选项 | 随选项构建 | [编译选项](#build-options) | 调度器、固定 SF 基线、默认负载、主循环看门狗 |
| 配置期设置 | 离线写入后重启 | `alora_nvs`：角色记录 `alora_v7cfg/device`、凭据记录 `alora_sec/v7` | [站点和网络设置](#provisioned-settings)、密钥 |
| 会话顺序 | 网关每次开始会话时，以及客户端确认更新的会话时 | `alora_nvs`：`alora_ses/gateway`、`alora_ses/floor`，各 4 B | 网关最近的会话号，客户端确认过的最高会话号。记录缺失时读为 0，客户端记录不可读时也读为 0。网关记录不可读时不开始会话，并在原处写入 1 B，以后启动时同样不开始会话。若条目头损坏而 NVS 丢弃整个条目，则视为缺失。NVS 镜像会替换这两条记录（ADR-071）。[恢复会话](OPERATIONS.md#recover-a-gateway-session) |
| 协商 | 每个跨度一次，在签名 Beacon 中 | 空口 v11 | 跨度长度，每个表内时隙的客户端、字节上限和 SF、名单成员及救援规则 |
| 客户端启动号 | 首次发射前及失去同步时 | `alora_ses/boot_v8` | 高 20 位存于闪存，低 12 位留在 RAM。存储记录为 8 B，含高位计数及其反码。[启动号（英文）](../en/THREAT_MODEL.md#cryptographic-design) |
| 交付模式 | 执行 `delivery on` 或 `delivery off` 后重启 | `alora_fifo` 闪存分区 | [交付模式](#delivery-mode) |
| 运行期 | 运行中 | 串口控制台 | `help`、`status`、`health`、`probe`、`reboot`、暂存的修改。射频运行时任何设置都不改变。 |

<a name="role-record-format"></a>

## 角色记录格式

schema 3 为 36 B，小端序：

| 偏移 | 长度 | 字段 |
|---:|---:|---|
| 0 | 4 | 魔数 `0x4344464D` |
| 4 | 2 | schema，3 |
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

固件仍可读取两种旧 schema。schema 2 为 32 B：偏移 24 及之前的字段相同，偏移 15 和 25–27 为保留字节，校验和位于偏移 28。
schema 1 为 24 B：偏移 19 及之前的字段，偏移 7、14 和 15 为保留字节，校验和位于偏移 20。
两者都没有区域配置，因此板卡报告 `rf_profile_missing` 并停留在配置模式，控制台暂存旧字段。
固件启动时从不改写记录。`config save` 和配置工具写入 schema 3。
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

所有缓冲区都能容纳 64 B 的 DATA 上限，因此载荷上限不改变内存上界。上限越大，每帧的时隙越少。
[容量表](SCHEDULED_LINK.md#frame-capacity)按 32 B 计算。[启动时的准入检查](RF_PROFILES.md#schedule-feasibility)

<img src="../research/figures/firmware-memory.svg" alt="空口 v11 默认镜像的静态 RAM 和闪存用量，以及 CI 限值和闪存分区" width="100%">

提交 `c5998a88` 的空口 v11 默认镜像使用 66,768 B 静态 RAM 和 497,648 B 闪存。静态 RAM 距 CI 限值还剩 4,912 B。图中给出此次构建的总用量和闪存分区。[构建日志](../../logs/build/iteration-100-build.log) · [验证情况（英文）](../en/ASSURANCE.md#status)
应用的热路径不使用堆。静态运行时对象容纳缓冲区。堆供任务栈、驱动、NVS 和 Mbed TLS 使用。
`event=SECURITY_MEMORY` 报告空闲堆、其最低值和主循环任务未使用的栈，[板卡运行（英文）](../en/BUILD_MEMORY.md#iteration-104-board-runs)已在注册表只有一个客户端的一对板卡上记录这些值，注册表满员时未实测（NOT MEASURED）。
静态 RAM 超过 71,680 B 或程序超过 524,288 B 时 CI 构建失败。[大小限制（英文）](../en/CI.md#what-each-check-does)

<a name="module-boundaries"></a>

## 模块边界

```mermaid
flowchart TD
    entry["entry：src/main.cpp"] --> app["app：运行时、链路、安全、队列、存储适配器"]
    app --> diagnostics["diagnostics：串口日志、OLED"]
    app --> radio["radio：驱动、SX1262 适配器"]
    app --> settings["settings：角色记录编解码与校验"]
    diagnostics --> radio
    diagnostics --> settings
    settings --> protocol["protocol：Beacon 编解码、时隙安排、时隙选择、SF 规则、载荷类型"]
    diagnostics --> protocol
    app --> protocol
    protocol --> config["config：调制、板卡配置、资源上限"]
    radio --> config
    settings --> config
```

依赖只向下指向。SDK 和板卡头文件只出现在适配器和组装入口中。
[`tools/test_architecture.py`](../../tools/test_architecture.py) 检查这些规则。[仓库地图（英文）](../agents/REPO_MAP.md#firmware)

<a name="compile-time-parameters"></a>

## 编译期参数

| 参数 | 值 | 来源 |
|---|---|---|
| 调制 | BW125、CR 4/5、前导码 8、显式报头、CRC、同步字 0x12 | `include/radio_config.h` |
| 扩频因子 | Beacon SF9，DATA SF7 至 SF10 | `include/radio_config.h` |
| 帧 | 7.5 秒，最多 32 个表内时隙和 32 个开放时隙，帧尾 400 ms | `beacon_frame.h` |
| 每个跨度的最大帧数（自适应模式） | 32 | `kMaxFrames` |
| 每个 Beacon 的最大表项数 | 64 | `kMaxEntries` |
| 无名单时每个跨度的最大表内时隙数 | 128 | `kPlainSlots` |
| 有名单时每个跨度的最大表内时隙数，名单之外最多 62 个表项 | 216 | `kMaxSlots` |
| 救援时隙 | SF10，帧号为 3 的倍数时或每帧。距最近一个 Beacon 结束超过 480 s 才可用。上限为 2,400 s，有时钟估计时最长 4 h。 | [协议](SCHEDULED_LINK.md#rescue-slot) |
| 每个客户端最多保留的 DATA 尝试数 | 64 | `secure_link.h` 中的 `SpanAttempts` |
| 时隙的启动时间、SF 切换提前量和时钟保护 | 60 ms、20 ms，以及自 Beacon 起每帧 1.5 ms，最多 48 ms；开放时隙固定为 48 ms | `multiclient_protocol.h`、`span_schedule.h` |
| 加密时间 | DATA 40 ms，签名 200 ms，验签 300 ms | `secure_wire.h` |
| 交付应用 | 20 ms | `beacon_frame.h` |
| 长度 | 报头 28 B，报文 237 B，载荷 64 B | `project_config.h`、`secure_wire.h` |
| 登记 | 最多 128 个客户端 | `multiclient_protocol.h` |
| 时隙选择与 SF 规则 | [协议](SCHEDULED_LINK.md#slot-selection) | `span_schedule.h`、`demand_schedule.h` |
| 区域配置 | 表版本 1，四个配置 | `include/regional_profiles.h` |

[时序预算](RF_PROFILES.md#timing-budget)
