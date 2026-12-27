# 运行

[安装](BENCH_RUNBOOK.md) · [配置](CONFIGURATION.md) · [协议](SCHEDULED_LINK.md) · [English](../en/OPERATIONS.md)

<a name="delivery-semantics"></a>

## 交付语义

网关在下一个已发 Beacon 确认接收端接受的记录，也可再次确认已知重复。拒绝的记录仍待发。
比较 `DELIVERY` 的 `rx_packets`、`authenticated`、`app_accepted`、`app_persisted` 和
`app_refused`。持久交付要求应用写入后返回 `PERSISTED`，或确认已有副本后返回 `DUPLICATE`。默认接收端记录元数据。

<a name="connect-an-application"></a>

## 接入应用

配置 `workload=application`。规定字节序、单位、采样时间及稳定的应用测量 ID。记录交付的传输报头占 6 B。
在循环中调用 `submitPayload` 并处理所有 `SubmitResult`。规定闪存 FIFO 的 8 条记录占满时如何处理。已知下次采样时间时，调用 `setNextSampleAt`。

初始化前挂接 `RecordSink`。持久交付按网络、客户端和测量 ID 去重。16 位传输序号会回绕。接收端须满足[时隙预算](SCHEDULED_LINK.md#schedule-timing)。
若写入较慢，复制到有界缓冲区并返回 `REFUSED`，在时隙外写入。仅在确认写入成功后对再次收到的记录返回 `DUPLICATE`。

<a name="collect-application-records"></a>

### 采集应用记录

参考应用通过独立流发送 `ALORA1`。每个流只收一个网关的数据。输出含载荷，应保密。

```sh
python tools/app_ingest.py capture.stream --out received-records
```

用新的输出目录。序号缺口不能说明原因，需比较客户端的 `QUEUE` 和网关的 `DELIVERY`。

<a name="operational-limits"></a>

## 运行限值

参见[帧容量](SCHEDULED_LINK.md#frame-capacity)和[队列模式](CONFIGURATION.md#delivery-mode)。
丢失 Beacon 可能使客户端再次发送 DATA。新会话不能确认旧会话的发送。

<a name="health"></a>

## 健康状态

| 行 | 检查内容 |
|---|---|
| `HEALTH` | 复位类型、复位等待、射频重启、不可达客户端、未收到 Beacon 的周期数 |
| `V8_LINK_STATUS` | 当前帧和客户端的搜索或同步状态 |
| `AIRTIME` | 可用时间、已充账时间和推迟 |
| `DELIVERY` | 接受、重复数、`ack_frame`、`ack_slots`、`ack_echoes`、`worst_sink_us` |
| `QUEUE` | 深度、`rejected_full`、`store_errors`、`oldest_age_ms` |
| `SECURITY_TIMING` | `auth_drops`、`late_tx`、密码操作和选槽最大耗时 |

<a name="failure-states"></a>

### 失效状态

`PROVISIONING` 保持射频关闭，查看 `CONFIG.validity`。`RESTART_HOLD` 在异常复位等待时保留控制台。
`RADIO_RECOVERING` 或 `RADIO_DEGRADED` 时检查射频和电源。`LINK_LOST` 表示客户端未收到 Beacon 的周期达到门限，或网关报告全部客户端不可达。等待发射额度时，经过的网格周期仍会增加。`PEERS_UNREACHABLE` 表示部分客户端不可达。

<a name="diagnose-a-fault"></a>
<a name="recovery-procedures"></a>

## 诊断和恢复

1. 在两块板上读 `status` 和 `health`，[对照配置](#check-every-board)。
2. 无 Beacon 时检查网关额度、电源、天线和射频设置。客户端可能显示 `SEARCH`。
3. 无 DATA 时检查时隙、队列、SF、发射时序和客户端额度。网关收到但未接受时检查接收端。
4. DATA 到达但未确认时检查下一已发 Beacon 和保存的发送记录。未确认的客户端还需匹配回显。
5. 存储报错先保留分区。恢复供电后看复位、射频重启和会话，确认客户端等待有效时隙，记录按序继续，网关重启后应用仍然去重。

<a name="replace-or-revoke-credentials"></a>

## 更换或撤销凭据

排空或导出记录。停止网络。读在用板卡的 `session` 和 `session_floor`，取最大值作新网关下界。
计数器耗尽时停止并由负责人决定恢复方式。以旧清单生成新凭据，并修改私有部署配置的 `revoke`。每块板使用自己的镜像。

```sh
python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile PROFILE.json --previous PRIVATE_OLD_DIRECTORY --gateway-session-floor SESSION_FLOOR
esppython tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin --replace
esppython tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin --replace --apply
```

对仍注册的客户端选用各自镜像，停用撤销的板。安装器替换 `alora_nvs`，包括会话状态及客户端启动计数。闪存 FIFO 独立。不要将客户端计数恢复到网关已接收值之前。保护旧清单和备份。

<a name="if-the-installer-reports-ambiguous-data"></a>

### 安装器报告数据无法确定

停机并确认板卡。与版本核对芯片及完整分区表，私下备份并核对地址 `0x670000`、长度 `0x5000` 的 `alora_nvs`。
经负责人同意后，只擦除该区，再检查并安装。保留原会话下界或按上述步骤换代。

<a name="if-the-sample-store-does-not-open"></a>

### 样本存储无法打开

保持停机。查 `DELIVERY_MODE` 和 `QUEUE`。核对分区表并私下备份地址 `0x680000`、长度 `0x40000` 的 `alora_fifo`。
旧代的未清空队列可能需先恢复。确认可丢弃内容并获批准后，只擦除该区。重启后检查[交付模式](CONFIGURATION.md#delivery-mode)。

<a name="recover-a-gateway-session"></a>

## 恢复网关会话

正常重启时，网关先在闪存中保留下一个会话号。会话存储丢失时，从已验证备份恢复，或按[凭据更换](#replace-or-revoke-credentials)设置下界，覆盖已确认及仍在用的网关会话。保持旧网关停机。密钥可能泄漏时使用新一代凭据。

<a name="migrate-or-roll-back-firmware"></a>

## 迁移或回退固件

排空或导出待发记录，备份分区表、`alora_nvs` 和 `alora_fifo`。停止网络，网关与客户端一起换到相同空口及日历。
复用前确认凭据和队列兼容。应用烧录与凭据安装分开。回退后做同样的检查，先确认一条记录再增加客户端。

<a name="add-a-regional-rf-profile-to-an-older-record"></a>

## 为旧记录添加射频配置

格式 1、2 无区域射频配置。生成含已批准配置的新凭据，或在配置模式用 `config set` 暂存射频和天线字段。
用 `config show` 核对。等 `config save` 返回 `verified_reboot_required` 后才 `reboot`。已绑定的字段必须与凭据记录相同。

<a name="check-every-board"></a>

## 逐板检查

确认 `STATUS.protocol=8`、`SECURE_PROFILE.schedule_version=5` 和相同的凭据代。
验证角色、射频配置和 `RF_PROFILE.tx_allowed=1`。核对网关调度模式和客户端时隙 SF，交付模式应一致。另查发射额度。

<a name="decommission-a-board"></a>

## 退役板卡

停机并保存应用仍需的数据。撤销凭据。获批准后核对板卡并清除闪存，包括凭据、队列和复位历史区。移交前验证已清除。

<a name="resource-analysis"></a>
<a name="acceptance-criteria"></a>
<a name="security-checks"></a>

## 验收与安全检查

板上时序、内存和闪存寿命未测量（NOT MEASURED）。按[两板步骤](../en/EXPERIMENT_PROCEDURES.md#two-board-conformance-test)记录
`SECURITY_MEMORY`、`SECURITY_TIMING`、`worst_sink_us`、接收、ACK、队列和复位恢复。
用测试凭据检查缺射频配置或凭据时保持关闭、凭据代不匹配时不能交付、ACK 只作用于匹配的发送，以及丢失 ACK 或重启后的接收端去重。
检查日志是否暴露密钥或载荷。[威胁模型](../en/THREAT_MODEL.md)
