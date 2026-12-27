# 安装与现场测试

[配置](CONFIGURATION.md) · [射频配置](RF_PROFILES.md) · [运行](OPERATIONS.md) · [English](../en/BENCH_RUNBOOK.md)

<a name="before-powering-a-board"></a>

## 上电前

使用两块 902–928 MHz 的 V3.4 板、两根 USB 数据线，并为每块板提供额定至少 500 mA 的稳压 5 V。
上电前接好天线或 50 Ω 负载，断电前不拔。核对批准的频率、EIRP、天线和空口时间。未获辐射许可时用屏蔽或传导连接。传导连接应有额定衰减，核对接收输入功率。距离、交付和时序未测量（NOT MEASURED）。

<a name="prepare-the-computer"></a>

## 准备工具

在仓库根目录用[固定版本工具](../en/CI.md#set-up-the-tools)。每次只接一块板，运行 `pio device list` 识别端口。
用实际端口替换 `COMx`。凭据和采集文件存到 Git 外的私有目录。

<a name="flash-the-firmware"></a>

## 烧录固件

自适应模式用 `heltec_wifi_lora_32_V3_secure`。轮换模式用 `heltec_rotation`。两板先用同一构建。
记录提交、镜像 SHA-256 和环境。先构建所选环境以安装工具链。运行 `pio system info` 找到 Core Directory。
在下列命令中，`esppython` 表示该目录下的 `penv/bin/python`，Windows 下为
`penv/Scripts/python.exe`。操作前关闭监视器。

```sh
esppython -m esptool --port COMx flash-id
esppython -m esptool --port COMx get-security-info
pio run -e heltec_wifi_lora_32_V3_secure -t upload --upload-port COMx
```

烧录前确认 ESP32-S3、8 MB 闪存，并确认安全启动、闪存加密和安全下载模式关闭。不符合就停。
烧录与安装凭据分开。分区表相同时烧录保留 `alora_nvs`。未配置时有 `CONFIG_INVALID` 和
`PROVISIONING`，结果为 `result=radio_disabled`。

<a name="provision-a-new-network"></a>

## 配置新网络

使用批准的部署配置，设置 `clients=1`。[字段和示例](CONFIGURATION.md#deployment-profiles)。
按实际接法填射频字段。合成数据先用 32 B，按 Beacon 节拍设置报告周期。将镜像生成到新的私有目录。

```sh
python tools/secure_provision.py --check --profile PROFILE.json
python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile PROFILE.json
esppython tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin
esppython tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin --apply
```

示例网关 ID 为 1。用 `client-2.bin` 对客户端重复检查和安装。用轮换镜像时，给安装器加
`--build-dir .pio/build/heltec_rotation`，选中实际烧录的文件。只连接目标板，安装后复位。
已有凭据时按[更换步骤](OPERATIONS.md#replace-or-revoke-credentials)。安装报错时停止并保留输出。

<a name="migrate-a-board-provisioned-before-030"></a>

## 迁移 0.3.0 之前配置的板卡

写入前备份分区表、角色、凭据和队列。旧板烧录前另备份默认 `nvs`：

```sh
esppython -m esptool --chip esp32s3 --port COMx read-flash 0x9000 0x5000 old-nvs.bin
```

确认 `alora_nvs` 未使用。烧录后先检查，成功才应用：

```sh
esppython tools/install_secure_nvs.py --port COMx --from-default-nvs
esppython tools/install_secure_nvs.py --port COMx --from-default-nvs --apply
```

安装器不识别旧记录时，保留备份并按[迁移](OPERATIONS.md#migrate-or-roll-back-firmware)处理。
没有区域配置时按[旧记录步骤](OPERATIONS.md#add-a-regional-rf-profile-to-an-older-record)处理。

<a name="check-both-boards"></a>

## 检查两块板

```sh
pio device monitor --port COMx --baud 115200
```

在两边运行 `status` 和 `health`，[核对字段](OPERATIONS.md#check-every-board)。分别记录两个串口及时间戳。

<a name="what-a-duty-cycle-limited-test-looks-like"></a>

## 占空比限制下的测试

1 h 窗口的复位保守充账持续 3656.25 s（**ANALYTICAL**）。[空口时间账本](RF_PROFILES.md#airtime-accounting)。
节拍和额度可延长等待。从首个 Beacon 前开始记录。看 `AIRTIME` 和 `V8_BEACON_TX` 区分等待和故障。
按实际时隙与回显数[计算节拍](RF_PROFILES.md#control-plane-options)。

<a name="confirm-delivery"></a>

## 确认交付

把 `V8_BEACON_TX` 与 `V8_BEACON_RX` 对应。初始同步可能先出现 `anchor_only`。
按会话、帧和时隙配对 `V8_DATA_TX` 与 `V8_DATA_RX`。检查接收结果和下一已发 Beacon 的 ACK。
客户端须显示 `APP ACCEPTED`，或 `DELIVERY.app_accepted` 增加。网关接受不足以说明客户端收到 ACK。

<a name="read-the-display"></a>

### 读取屏幕

| 页 | 读数 |
|---|---|
| `LINK` | `SEARCH` 或 `SYNC`、帧、对端 RSSI 与 SNR |
| `DATA` | DATA 数、`RETRY`、`APP OK`、客户端结果和 `ACKED DATA SF` |
| `ACK` | `ACK FRAME`、`SLOTS`、`ACK`、`ECHOES` |

`GROUP WAIT` 为未分配时隙。`NO TX`、`AIR WAIT` 和 `SESS HOLD` 分别提示发射未启动、时间限额和候选会话退避。用串口查询配置或射频错误。

<a name="if-the-pair-does-not-deliver"></a>

### 不能交付时

按[故障诊断](OPERATIONS.md#diagnose-a-fault)操作。改配置前比较两边日志。在获准的射频接法下等待额度恢复。

<a name="run-the-field-test"></a>
<a name="change-the-power"></a>
<a name="stop-conditions"></a>
<a name="more-clients"></a>

## 现场测试

[两板测试](../en/EXPERIMENT_PROCEDURES.md#two-board-conformance-test)通过后再做[工业试验](../en/EXPERIMENT_PROCEDURES.md#industrial-trial)。
记录天线几何、功率、配置、流量和干扰。分别测 Beacon 接收和 DATA 接受。若改功率，保持信道、配置及负载，重新核对 EIRP，绑定字段有变更时[更换凭据](CONFIGURATION.md#changing-a-setting)。
许可或负载不明确、电源不符或测试配置改变时停止。先验一块客户端。双模式测试注册八个位置，只装一块客户端板。

<a name="save-the-results"></a>
<a name="score-a-hardware-acceptance-run"></a>
<a name="validate-the-radio-on-the-bench"></a>

## 保存和验收

私下保存原始串口、仪器波形、固件摘要、环境、功率及清单。只发布匿名汇总。板上结果标 BENCH 或 FIELD。
按[字段与验收条件](../en/EXPERIMENT_PROCEDURES.md#files-for-the-scorer)检查。确认评分工具理解 `V8_*`，否则手工核对。
按[射频验证](../en/EXPERIMENT_PROCEDURES.md#rf-validation)测频率、功率、占用带宽、空口时间和占空比。空口时间用共时钟的 RF 边沿，时隙间隔用仪器时间戳。
