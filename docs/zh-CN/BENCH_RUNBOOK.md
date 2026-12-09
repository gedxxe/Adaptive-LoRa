# 烧录与现场测试

[首页](../../README.zh-CN.md) · [协议](SCHEDULED_LINK.md) · [编译选项](BUILD_OPTIONS.md) · [结果](PROGRESS.md) · [English](../en/BENCH_RUNBOOK.md)

## 上电前

使用 Heltec WiFi LoRa 32 V3.4、合适的 50 欧姆天线或负载，以及输入能力至少 500 mA
的稳定 5 V 电源。即使只操作一块板，也要在上电前接好天线或负载。已配置的板卡可能
在启动时发射。核对射频 SKU、接头和天线标记，并在获准的射频条件下做辐射测试。

用 USB-C **数据线**直连一块板。先在 Windows 设备管理器和 `pio device list` 核对
进出时对应的 CP210x 串口。检查端口、USB 设备和其他设备，并记录别名、VID/PID 和 COM。
桥接芯片已枚举但无串口时，安装 [Silicon Labs 驱动](https://www.silabs.com/software-and-tools/usb-to-uart-bridge-vcp-drivers)。
端口未确认前不要上传或采集。

<a name="flash-the-firmware"></a>

## 烧录固件

网关和客户端运行同一镜像。先关闭串口监视器，将 `COMx` 换为该板的实测端口。

```powershell
pio device list
pio run -e heltec_wifi_lora_32_V3_secure -t upload --upload-port COMx
pio device monitor --port COMx --baud 115200
```

烧录写入引导程序、分区表和应用程序，不改动存放角色和凭据的 `alora_nvs` 分区。因此日常固件
更新后，已配置的网络仍保持配置。没有有效凭据的板卡报告 `CONFIG_INVALID`，随后 `PROVISIONING`
报告 `result=radio_disabled`，射频保持关闭。[分区表](../../partitions.csv)

支持的布局为未开启芯片保护的 8 MB 测试板。开启 Secure Boot、闪存加密或采用其他布局的设备，
须使用各自获准的烧录流程。LoRa DATA 加密与 ESP32 闪存加密是两回事，测试板以明文存储凭据。

<a name="provision-a-new-network"></a>

## 配置新网络

1. 在可信环境中使用 PlatformIO 的 Python 安装一次生成工具所需的包。在仓库外的受限新目录中
   一次生成同一网络的全部镜像。`--clients` 设定登记数量，范围为 1 到 128。默认网络 ID 为 1，
   网关 ID 为 1，因此 `--clients 8` 生成客户端 2–9。

   ```sh
   python -m pip install cryptography esp-idf-nvs-partition-gen==0.2.0
   python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --clients 1
   ```

   Windows 中若 `python` 指向其他解释器，可改用
   `& (Join-Path $env:USERPROFILE '.platformio/penv/Scripts/python.exe')`。路径含空格时请加引号。
   生成工具报告成功后再使用镜像。

   用于站点时，请在[部署配置文件](CONFIGURATION.md#deployment-profiles)中写明网络的频率、发射功率、载荷上限和负载类型，
   并用 `--profile` 代替网络参数传入。生成工具会输出其写入的值。

2. 先烧录固件，再安装该板自己的镜像。对每个客户端使用其 `client-N.bin` 和实测端口重复操作。

   ```sh
   python tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin --apply
   ```

3. 按 RESET 后输入 `status`，核对角色和节点 ID。

安装工具核对 ESP32-S3 的保护状态、闪存容量、分区表以及板上应用与本地构建是否一致。工具只写入
`alora_nvs`，写后回读比对。省略 `--apply` 时只检查，不写入闪存。分区为空或仅含旧分区布局留下的数据时
直接安装。分区已有 NVS 数据时，必须加 `--replace` 才会覆盖；数据无法读取时停止。镜像含明文凭据，
应限制访问，不得提交到 Git 或附在共享日志中。每块板只能取得自己的镜像。

<a name="update-a-provisioned-network"></a>

## 更新已配置的网络

用[烧录命令](#flash-the-firmware)为每块板上传新固件，跳过凭据生成和安装。空口 v7 要求网关和
所有客户端使用同一版本，因此在下一轮测试前更新整个网络。

<a name="migrate-a-board-provisioned-before-030"></a>

## 迁移 0.3.0 之前配置的板卡

`0.3.0` 之前的版本把角色和凭据存放在默认 `nvs` 分区，Arduino 内核启动时可能格式化该分区
（ERR-023）。上传 `0.3.0` 后，这类板卡报告 `PROVISIONING`，射频保持关闭。以下命令把原有记录
复制到 `alora_nvs`，无需生成新凭据：

```sh
python tools/install_secure_nvs.py --port COMx --from-default-nvs --apply
```

安装工具先确认默认 `nvs` 分区同时包含 `alora_v7cfg` 和 `alora_sec` 命名空间。按 RESET 后检查
`status`。此后固件不再读取 `nvs` 中的副本。若默认分区已被格式化，须为整个网络配置新代次。

<a name="replace-or-revoke-credentials"></a>

## 更换或撤销凭据

按需使用 `--revoke ID` 生成新代次，并用 `--replace` 安装到每块活动板，允许覆盖已有 NVS 数据：

```sh
python tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/client-2.bin --apply --replace
```

撤销的位置没有可用密钥，但仍在登记表中轮到。没有硬件回退控制时，完整旧闪存快照可能恢复旧凭据。
从闪存备份恢复板卡后，为全部活动板配置新代次。

<a name="confirm-delivery"></a>

## 确认交付

每块板的 `status` 报告 `fw=0.3.0-alpha.1`、`protocol=7`、`profile=secure`、`build_id=adaptive-lora`
和 `loop_watchdog=1`，下一行为 `SECURE_PROFILE,schedule_version=2`。网关还报告 `SCHEDULE_CONFIG`，
包括 `period_us=15000000`、该代次的 `registered_count`、`max_group=8`、`payload_ceiling_bytes=32`、
`adr_rule=LEGACY` 和 `adr_options=none`。选项镜像报告各自的取值。[编译选项](BUILD_OPTIONS.md)

每块板还报告 `RF_CONFIG`，其中包括角色记录的 `frequency_khz` 和 `tx_power_dbm`；`CONFIG` 报告载荷上限、负载类型和
`stored_schema`。请确认网络中每块板卡的频率和载荷上限相同。[配置](CONFIGURATION.md#effective-configuration)

网关启动后先监听一个超帧，约 15 秒后才出现 `result=started` 的第一个 `V3_BEACON_TX`。合成负载的客户端报告
`auto_sample=1`，每隔 `hello_interval_ms`（默认 3,000 ms）排入一份 32 字节测试样本。客户端 2 的
第一份样本为 `ID=0002|SEQ=0001|MSG=HELLO WORLD`。轮到本组时客户端发送 Request。在 115200 波特率下
匹配网关的 `APP_PAYLOAD,`（`bytes=32`）与同帧客户端的 `V3_PAYLOAD_RESULT`（`result=accepted`）。

`beacon=synced` 和屏幕 `SYNC` 表示近期信标已通过验签。`LAST WAIT` 表示尚无已验证的 Grant
或反馈，`LAST STALE` 表示上次这类交换距今至少两个超帧。等待本组时也可以保持信标同步。
`SEARCH` 表示正在监听新的信标。

应用自行提供载荷时，使用编译选项 `ADAPTIVE_LORA_SECURE_APP_ONLY=1`，该客户端报告 `auto_sample=0`。
两种构建均可在队列空闲时通过 `probe` 排入一条测试报文。队列已占用时返回 `busy`，网关或未正确配置的
客户端返回 `inactive`。`config show` 显示已安装的角色。`config save` 只在射频关闭时可用，保存的角色
必须与已安装的凭据记录一致。

`status` 还输出一行 `HEALTH`，正常运行时为 `state=OK`。`health` 命令另外输出 `DELIVERY`（网关上分别
给出射频接收、认证、应用接收和持久保存的计数），应用挂接队列时还输出 `QUEUE`。连续第三次异常复位后，
`mode=RESTART_HOLD` 表示射频推迟启动，控制台仍可使用。状态、诊断和恢复步骤见[运行](OPERATIONS.md)。

长时间现场测试前，先在近距离用一对板卡验证三次连续交付，并在两侧日志中匹配帧号。随后中断并恢复网关，
确认双方能再次完成交付。若失败，则按帧号定位。网关启动 Beacon 发射只能证明本地发射调用成功。
`beacon=search`、`no_matching_grant` 和 DATA 的 `retry_exhausted_unknown` 分别指向不同阶段。
`security_launch_late` 表示报文认证或封装用完了发射窗口，`radio_launch_late` 表示窗口在无线电准备期间耗尽。
根据事件和帧号找到跳过的时隙，并检查下一次调度。

<a name="run-the-field-test"></a>

## 现场测试

使用合成样本并在获准的射频环境测试。默认记录使用 915.0 MHz 和 22 dBm 发射请求，BW125、SF9 控制、CR4/5 不变；部署配置文件可设定频率和功率。
辐射测试前核对实际允许的频率、天线增益、EIRP 和空口占用。

1. 网关与客户端 2 近距运行至少五个完整帧。随后网关断电上电，确认网关静默一个超帧后客户端恢复。
2. 固定放置全部板卡，先增加到 4 个客户端，再增加到 8 个，至少记录两轮完整轮换。验收要求每个 ID
   都有 DATA 交付和 ACK，且没有应用重复交付、意外复位、串口数据缺失或无法解释的时序错误。
3. 测试客户端重启、网关重启、同时重启以及丢失后信号恢复。分开测试 SF9 控制丢失和 SF10 DATA 丢失。
4. 另开一轮，仅移动一个客户端，网关和其他节点保持原位。记录出发和停留时间、天线朝向和障碍物。
   SF 变化后，每个测点至少保持该客户端的六次调度机会。检查 SF10 时，先看 `TX SF10`，再核对
   `ACKED DATA SF10` 和持续的 SF9 控制交互。若未获得 SF10，区分预算不足（`adr=recovery_budget`
   或 `adr=budget_limited`）与 SF9 控制丢失（`SEARCH` 或 Request/Grant 缺失）。
5. 按板记录首传及最终交付、SF、错过时隙、复位、丢日志、`SECURITY_TIMING`、`SECURITY_MEMORY` 和
   `ADR_TIMING`。在受控带负载的测试装置上检查凭据缺失和 `BUSY` 卡住的情况，并记录结果。

**读取屏幕。** 客户端各页的 `TX SF8 CR4/5` 表示最近一次 DATA 已在 SF8 启动发送，切回 SF9 收控制帧后
仍保留该读数。第二页的 `ACKED DATA SF` 只在收到匹配 ACK 后更新。第一页的 AGE 从最近一次有效 Grant
或位图算起，断联后仍会保留上一次的 TX 值。不在本组时显示 `GROUP WAIT` 和 `BEACON SYNC` 属于正常。
`NO GRANT` 表示 Request 已启动发送，但未收到匹配 Grant。`REQ FAIL` 表示本地请求发送失败，`NO TX`
表示已授权但未启动 DATA。第二页的 `APP MISSING` 表示反馈未确认本次 DATA，`APP UNKNOWN` 表示无法
确认是否交付。网关显示最近一次有效 DATA 的 `RX`，第一页显示发送者。短横线表示本会话尚无 DATA 事件。
屏幕在无线收发阶段之间刷新。

**规划现场登记表。** 登记实际部署的客户端，最多 128 个。每个登记位置都会轮到，缺席的客户端也会延长
一轮。32 B 样本且全部为 SF7 时，128 个客户端一轮需要 645 秒；需要更高 DATA SF 的客户端会使分组变小。
网关在 RAM 中保存 SF 状态，网关重启后所有客户端重新开始。主机静止浸泡测试中的
所有客户端都在网关启动后 321 帧（80 分钟）内首次交付。通过 `ADR_PROBE` 和 `V3_LINK_SAMPLE` 的 `adr=` 跟踪这类
客户端。[轮换调度](SCHEDULED_LINK.md#rotating-schedule) · [ERR-095](../en/ERROR_LOG.md)

**同条件对照。** 做固定 SF7 基线或其他 ADR 规则对照时，只更换网关镜像，保持相同客户端、路线和负载。
[编译选项](BUILD_OPTIONS.md#build-an-option-image)

<a name="save-the-results"></a>

## 保存结果

采集前关闭监视器。用实测端口，每轮使用新目录。按节点 ID 顺序重复传入 `--client`。
仅采网关时可用 `--board COMx`。打开串口可能复位板卡，匹配记录前核对启动边界。

```powershell
$python = Join-Path $env:USERPROFILE '.platformio/penv/Scripts/python.exe'
$run = Join-Path $env:LOCALAPPDATA 'Adaptive-LoRa/captures/RUN-YYYYMMDD-HHMMSS'
Get-FileHash .pio/build/heltec_wifi_lora_32_V3_secure/firmware.bin
& $python tools/capture_bench.py --gateway COM_GATEWAY --client COM_CLIENT --seconds 120 --out $run
```

八个客户端时使用新的 `$run`，并填入 ID 2–9 的实际端口：

```powershell
$ports = @('--gateway', 'COM_GATEWAY')
$clients = @('COM_ID2', 'COM_ID3', 'COM_ID4', 'COM_ID5', 'COM_ID6', 'COM_ID7', 'COM_ID8', 'COM_ID9')
foreach ($client in $clients) { $ports += @('--client', $client) }
& $python tools/capture_bench.py @ports --seconds 360 --out $run
```

填写[试验记录](../../logs/test/RUN_RECORD_TEMPLATE.md)，保存镜像哈希、板卡别名、端口和原始采集。
原始日志、设备标识与私有载荷保留在 Git 之外。

把采集结果合并为每个客户端、每个网关帧一行的 CSV：

```powershell
& $python tools/capture_join.py $run --out (Join-Path $run 'frames.csv')
```

```text
run_id,gateway_boot,frame_id,node_id,client_boot,grant_seen,payload_bytes,data_sf,first_tx,first_received,app_accepted,client_ack,attempts,rssi_dbm,snr_db,rx_us,timing,segment
```

工具合并 `V3_LINK_SAMPLE`、`APP_PAYLOAD` 与客户端侧 `ADR_APPLY`、`V3_DATA_TX`、`V3_PAYLOAD_RESULT`。
每次网关启动开始新的分段。缺少某客户端日志，或帧号在不同网关启动会话中重复时，客户端列标为
`unknown`。去掉首尾不完整帧。`class=ABSENT` 表示网关未收到有效 Request。仅凭缺少日志行无法判断
发生了什么。

常规网关接收端只有在 `APP_PAYLOAD` 行能放入 16 行串口队列时才接收 DATA。队列已满时网关拒收该报文，
记录 `app=refused` 且不分配重传，客户端因此显示 `APP MISSING`。将这类结果计为射频丢失之前，先在
`status` 中检查 `log_dropped`。`timing=invalid` 属于本地调度异常，从射频对比中排除，已记录的应用交付
仍计入端到端结果。`rx_us` 为接收时的网关启动后时间，可用于统计同一会话内单个客户端的交付间隔。

若出现 `adr=rx_window_unobserved`，网关既未在发送前确认已用指定 SF 监听，也未在该时隙收到有效 DATA。
`class=PRIMARY_MISS` 表示首传有可用的接收窗口却未收到 DATA，即便帧内其他时序存在异常。网关可用该记录
启动限时 SF 试用。`adr=loss_unconfirmed` 表示网关未收到 DATA，且本次 Request 未显示余量偏低。按会话、
帧编号和节点匹配客户端的 `V3_DATA_TX` 与网关样本，再判断丢失原因。`step_up` 和 `recovery_probe` 开始
临时试用，`recovery_next` 申请下一候选 SF。`recovery_confirmed` 表示处理 Request 时匹配了回执，
`recovery_budget` 表示预算不足，`recovery_cooldown` 表示回退后的等待期，`ADR_PROBE` 的 `result=expired`
表示试用未确认且已到期限。怀疑有干扰时同时记录 RSSI、SNR 和交付结果。

用高阻探头观察 DIO1、NSS、BUSY 和 SCL。每种测试使用的 SF 切换方向至少记录 30 次，包含回到控制 SF
的切换，核对延迟尾部和最大值能否满足 20 毫秒切换提前量及 80 毫秒接收半窗。在完整 15 秒帧内测量漂移。
先查清错过时隙和意外复位，再用走测比较射频表现。
