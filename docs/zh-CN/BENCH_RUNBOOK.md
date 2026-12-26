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

首次台架测试在 PIOArduino 中选择 **`heltec_wifi_lora_32_V3_secure`**，使用默认选项。
两块板共用空口 v7、调度版本 4 的镜像，凭据决定板卡角色。`native` 在主机上运行。
两种角色均使用配套分区表上传，并用 `status` 核对 `DELIVERY_MODE` 一致。记录模式默认开启。
若要与早期原始载荷采集比较，两端均执行 `delivery off` 并记录所用模式。[交付模式](CONFIGURATION.md#delivery-mode)
使用无自定义选项的干净构建环境，为两块板只构建一次。上传后核对 `STATUS` 中的
`protocol=7` 和 `SECURE_PROFILE` 中的 `schedule_version=4`。核对网关
`SCHEDULE_CONFIG` 中的 `scheduler=ROTATION` 和 `adr_options=none`。
[编译选项](BUILD_OPTIONS.md)

先在仓库根目录配置项目 Python 和 PlatformIO。网关和客户端运行同一镜像。先关闭串口监视器，将 `COMx`
换为该板的实测端口。[工具链配置（英文）](../agents/VERIFY.md#prerequisites)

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

1. 在可信的配置主机上使用项目 Python。工具链配置已安装生成工具所需的包。在[部署配置文件](CONFIGURATION.md#deployment-profiles)
   中写明登记数量、频率、发射功率、[区域射频配置](RF_PROFILES.md)、安装现场的天线增益和馈线损耗、载荷上限和负载类型。
   使用实际部署数据填写[站点模板](../../tools/profiles/site-template.json.example)，然后在仓库外的受限新目录中一次生成同一网络的全部镜像。

   ```sh
   python tools/secure_provision.py --check --profile SITE_PROFILE.json
   python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile SITE_PROFILE.json
   ```

   路径含空格时请加引号。生成工具报告成功后再使用镜像。只进行主机检查时，在仓库外的临时目录中生成测试镜像，
   运行离线测试，然后删除测试镜像和清单。[离线检查](SECURE_DEPLOYMENT.md#install)

   区域射频配置不允许该网络在本板卡上发射时，生成工具拒绝生成，并给出固件的原因，例如
   `rf_eirp_exceeds_limit`。生成工具会输出配置值。预检通过后才运行第二条命令。辐射测试前须确认站点授权。

2. 先烧录固件，然后用下方命令去掉 `--apply` 来检查该板自己的镜像。检查通过后，加 `--apply` 重跑。
   对每个客户端使用其 `client-N.bin` 和实测端口重复操作。使用安全部署指南规定的安装工具解释器。
   [安装工具的 Python](SECURE_DEPLOYMENT.md#select-the-installer-python)

   ```sh
   python tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin --apply
   ```

3. 按 RESET 后输入 `status`，核对角色、节点 ID、凭据代次、`stored_schema=3` 和所选区域配置。

安装工具核对 ESP32-S3 的保护状态、闪存容量、分区表以及板上应用与本地构建是否一致。工具只写入
`alora_nvs`，写后回读比对。省略 `--apply` 时只检查，不写入闪存。目标为空时可直接安装。已识别的板卡更换镜像时需 `--replace`，更换身份还需 `--allow-identity-change`。
无法确定的数据须保留，以上选项均不能覆盖。镜像含明文凭据，
应限制访问，不得提交到 Git 或附在共享日志中。每块板只能取得自己的镜像。

<a name="update-a-provisioned-network"></a>

## 更新已配置的网络

布局和凭据相容时，用烧录命令为每块板上传新固件，并保留 `alora_nvs`。恢复运行前核对整个网络的空口版本、
调度修订版和编译选项相同。[烧录命令](#flash-the-firmware) · [迁移或回退固件](SECURE_DEPLOYMENT.md#migrate-or-roll-back-firmware)

<a name="migrate-a-board-provisioned-before-030"></a>

## 迁移 0.3.0 之前配置的板卡

`0.3.0` 之前的版本把角色和凭据存放在默认 `nvs` 分区，Arduino 内核启动时可能格式化该分区
（ERR-023）。将板卡留在台架上，先上传当前镜像。`alora_nvs` 中没有记录的板卡报告 `PROVISIONING`，射频关闭。
用安装工具的 Python 运行下方命令，省略 `--apply` 预检。再加 `--apply` 重跑，将旧分区复制到 `alora_nvs`。

```sh
python tools/install_secure_nvs.py --port COMx --from-default-nvs --apply
```

安装工具检查默认 `nvs` 是否同时包含 `alora_v7cfg` 和 `alora_sec`。目标分区为空时采用此方式。目标已有相同副本时无需写入。
非空且无法识别时保留数据并做离线恢复；缺少 NVS 页头不能确认旧布局。
复位后检查 `status`。当前固件读取新副本。
架构 1 或 2 仍须增加区域射频配置后才能启动射频。默认分区已被格式化时，为整个网络配置新代次。
[恢复网关会话](SECURE_DEPLOYMENT.md#recover-a-gateway-session)

<a name="add-a-regional-rf-profile-to-an-older-record"></a>

## 为旧记录添加区域射频配置

角色记录为 schema 3 的固件仍可读取 schema 1 和 2 记录，但不会用它们发射，因为这些记录没有区域射频配置。
上传固件后，这类板卡报告 `CONFIG_INVALID` 和 `rf_profile_missing`，`CONFIG` 报告 `scope=needs_rf_profile`
及其 `stored_schema`，`RF_PROFILE` 报告 `tx_allowed=0`，射频保持关闭。任选一种方式：

1. 用 `profile_version` 为 2 的部署配置文件生成新网络，并按[配置新网络](#provision-a-new-network)用
   `--replace` 安装。整个网络应采用这种方式。
2. 在单块板的控制台添加区域配置后保存。暂存记录保留旧记录的角色、ID 和射频参数。

   ```text
   config set rf-profile ID_920_923
   config set antenna-gain-dbi 2.0
   config set feeder-loss-db 0.5
   config set band-filter fitted
   config show
   config save
   reboot
   ```

   以上命令演示 `ID_920_923` 配置。使用获准的配置和实际射频参数。频率或功率需要更改时，在保存前设置
   `frequency-khz` 或 `tx-power-dbm`，并使全网使用同一信道。等 `CONFIG_SAVED` 报告 `result=verified_reboot_required`
   再发送 `reboot`。整条记录通过校验时，保存会写入架构 3。网关已安装滤波器时用 `band-filter fitted` 声明，
   未安装时用 `band-filter none`。固件记录此声明，但不强制执行要求。[网关滤波器要求](RF_PROFILES.md#profiles)

区域配置带有占空比限制时，网关每次复位后在该配置的统计窗口内保持静默，1 小时窗口约为 61 分钟。固件无法
知道板卡断电多久，因此假定复位前已用完全部预算。[空口时间核算](RF_PROFILES.md#airtime-accounting)

<a name="replace-or-revoke-credentials"></a>

## 更换或撤销凭据

以上一代次为基础生成新代次，使其沿用撤销记录。如需进一步撤销，将 ID 加入部署配置文件的 `revoke` 列表，例如
`[3]` 对应客户端 3。每个输出目录都有 `generation.json`，
记录代次谱系和每个镜像的摘要（ADR-072）。用 `--replace` 把新代次安装到每块活动板，允许覆盖已有 NVS 数据：

```sh
python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile PROFILE.json --previous PRIVATE_OLD_DIRECTORY
python tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/client-2.bin --apply --replace
```

安装工具会拒绝摘要与清单不符的镜像、并非板上代次后代的代次，以及重新登记已撤销位置的网关镜像。撤销的位置
没有可用密钥，但仍在登记表中轮到。没有硬件回退控制时，直接写入板卡的完整旧闪存快照仍可能恢复旧凭据。
只重装固件时保留 `alora_ses`。网关存储必须替换时，轮换整个网络。[恢复网关会话](SECURE_DEPLOYMENT.md#recover-a-gateway-session)

<a name="confirm-delivery"></a>

## 确认交付

每块板的 `status` 报告 `fw=0.3.0-alpha.1`、`protocol=7`、`profile=secure`、`build_id=adaptive-lora`
和 `loop_watchdog=1`，下一行为 `SECURE_PROFILE,schedule_version=4`。网关还报告 `SCHEDULE_CONFIG`，
包括 `period_us=15000000`、该代次的 `registered_count`、`max_group=8`、台架模板的 `payload_ceiling_bytes=32`、
`adr_rule=LEGACY`、`adr_options=none` 和 `scheduler=ROTATION`。选项镜像报告各自的取值。[编译选项](BUILD_OPTIONS.md)

每块板还报告 `RF_CONFIG`，其中包括角色记录的 `frequency_khz` 和 `tx_power_dbm`；`CONFIG` 报告载荷上限、负载类型和
`stored_schema`。请确认网络中每块板卡的频率和载荷上限相同。[配置](CONFIGURATION.md#effective-configuration)

`RF_PROFILE` 给出区域配置名称、修订号、计算得到的 `eirp_ddbm` 与本角色的 `eirp_limit_ddbm`（单位 0.1 dBm）、
占空比和 `tx_allowed`。`AIRTIME` 报告启动以来计入的发射时间（`tx_us`）、被拒绝的发射、已准入帧的最坏发射时间
（`reserved_tx_us`）、被推迟的帧（`frames_deferred`），以及当前窗口已用和允许的时间。在有占空比限制的区域配置下，
网关预算容不下一帧时记录 `V3_BEACON_TX` 的 `result=airtime_wait`，恢复时记录 `result=airtime_resumed`。
客户端记录 `V3_REQUEST_TX` 的 `result=airtime_wait`，屏幕显示 `AIR WAIT`。[区域射频配置](RF_PROFILES.md)

空口预算允许发射时，从网关会话开始，经过一个超帧和一个时隙保护间隔，再出现 `result=started` 的第一个 `V3_BEACON_TX`。合成负载的客户端报告
`auto_sample=1`。交付路径允许时，每隔 `hello_interval_ms`（默认 3,000 ms）尝试提交一条测试记录。
默认记录模式下，32 B 上限包括 6 B 记录头和 26 B 合成内容。轮到本组时客户端发送 Request。在 115200 波特率下
匹配网关的 `APP_PAYLOAD,`（`bytes=32`）与同帧客户端的 `V3_PAYLOAD_RESULT`（`result=accepted`）。

`beacon=synced` 和屏幕 `SYNC` 表示近期信标已通过验签。`LAST WAIT` 表示尚无已验证的 Grant
或反馈，`LAST STALE` 表示上次这类交换距今至少两个超帧。等待本组时也可以保持信标同步。
`SEARCH` 表示正在监听新的信标。

应用客户端在角色记录中选择 `workload=application`。此时 `SECURE_PROFILE` 显示 `auto_sample=0`。选项
`ADAPTIVE_LORA_SECURE_APP_ONLY=1` 改变构建的默认负载。启动时由已配置的角色记录选择负载。
`probe` 成功提交时输出 `SECURE_PROBE` 和 `result=queued`。记录模式下，内容长度受载荷上限减去 6 B 的限制。
闪存写入窗口不合适或正在切换交付模式时返回 `busy`，FIFO 满时返回 `queue_full`，存储失败时返回 `store_failed`。
传统模式下，待发槽被占用返回 `busy`，上限不足以容纳 32 B 探测内容时返回 `too_large`。
网关或未启用的客户端返回 `inactive`。`config show` 显示暂存记录。用 `status`
查看生效角色。只在配置模式下保存，保存的角色和 ID 须与已安装的凭据记录一致。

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

使用合成样本并在获准的射频环境测试。每条角色记录都指定区域射频配置；没有配置时固件拒绝发射，并按配置检查频率、
EIRP 和占空比。这些检查不能替代型式认证和站点自身条件。辐射前核对实际允许的频率、天线增益、EIRP 和空口占用，
并先完成[台架验证](#validate-the-radio-on-the-bench)。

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
或位图算起，断联后仍会保留上一次的 TX 值。不在本组时显示 `GROUP WAIT` 和 `SYNC` 属于正常。
`NO GRANT` 表示 Request 已启动发送，但未收到匹配 Grant。`REQ FAIL` 表示本地请求发送失败，`NO TX`
表示已授权但未启动 DATA。第二页的 `APP MISSING` 表示反馈未确认本次 DATA，`APP UNKNOWN` 表示无法
确认是否交付。网关显示最近一次有效 DATA 的 `RX`，第一页显示发送者。短横线表示本会话尚无 DATA 事件。
屏幕在无线收发阶段之间刷新。

**规划现场登记表。** 登记实际部署的客户端，最多 128 个。每个登记位置都会轮到，缺席的客户端也会延长
一轮。32 B 样本且全部为 SF7 时，128 个客户端一轮需要 645 秒；需要更高 DATA SF 的客户端会使分组变小。
网关在 RAM 中保存 SF 状态，网关重启后所有客户端重新开始。主机静止浸泡测试中的
所有客户端都在网关启动后 321 帧（80 分钟）内首次交付。通过 `ADR_PROBE` 和 `V3_LINK_SAMPLE` 的 `adr=` 跟踪这类
客户端。[轮换调度](SCHEDULED_LINK.md#rotating-schedule) · [ERR-095](../en/ERROR_LOG.md)

**同条件对照。** 做固定 SF7 基线或其他 ADR 规则对照时，每轮按所选选项构建全部板卡。各轮的固件提交、客户端设置、路线和负载保持相同。
[编译选项](BUILD_OPTIONS.md#build-an-option-image)

<a name="save-the-results"></a>

## 保存结果

使用项目 Python，采集前关闭监视器。用实测端口，每轮使用新目录。按节点 ID 顺序重复传入 `--client`。
仅采网关时可用 `--board COMx`。打开串口可能复位板卡，匹配记录前核对启动边界。

```powershell
$python = (Get-Command python -CommandType Application).Source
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

先查清错过时隙和意外复位，再用走测比较射频表现。

<a name="score-a-hardware-acceptance-run"></a>

## 生成硬件验收报告

发布门槛 6 的串口和时序验收采用本流程。先完成下面的台架射频验证。
从一台网关和一台客户端开始。使用 902–928 MHz 版 V3.4 板卡。
上电前，将每台板卡的 U.FL 端口接入有足够衰减的 50 Ω 传导网络、
带终端负载的测试夹具或获准辐射的天线。每台板卡使用一路额定至少
500 mA 的稳压 5 V 电源。记录最低供电电压、空闲电流和发射电流。
每台板卡用 USB 数据连接以 115200 波特率采集串口。避免并接 USB
与外部供电路径。按 [P3](../en/EXPERIMENT_PROCEDURES.md#p3-check-timing-against-the-production-windows)
在同一时基和公共地上采集 NSS、SCK、MOSI、BUSY 和 DIO1。

为每种注册规模在私有目录复制台架部署配置。稳态和复位运行设置
`clients` 为实际台数、`payload_bytes=32`、`workload=synthetic`、
`interval_ms=3000`，射频字段使用已获准配置。按上面的烧录和配置
流程操作。每次运行统一固件和凭据代次，在
[运行记录](../../logs/test/RUN_RECORD_TEMPLATE.md)保存固件哈希与接线。
先确认已加载的角色、ID 和 `stored_schema=3`，再等待流量稳定。
受占空比限制的配置启动后可暂停发射 3656.25 s。采集时关闭其他串口监视器，
保持 USB 串口桥供电，用 RESET 或隔离故障夹具执行指定复位。若打开
端口触发复位，改用保持复位线释放的接收接线并重采。

| 运行 | 设置和动作 | 采集时长 |
|---|---|---|
| B4 稳态 | ROTATION，近距离分别连接 1、4、8 台已注册的客户端，每台连续产生合成流量。 | 无占空比上限时分别为 120、180、300 s。有上限时至少记录 2 h，延长至每个 ID 至少有两次完整轮询。 |
| B4/B11 复位 | 在已有流量时分别采集单客户端网络的网关复位、客户端复位和同时复位。无占空比上限时在开始后 60 s 触发。有上限时等待两次完整轮询再复位。 | 无启动暂停时每次 300 s，有暂停时每次至少 2 h。按需延长，启动暂停后每个客户端至少有八次轮询。 |
| B13 配对 | 两种镜像使用相同客户端、载荷、上报组合和射频配置。每种板卡数做三对配对运行，交替先运行的规则。按 [P1](../en/EXPERIMENT_PROCEDURES.md#p1-compare-the-group-selection-rules) 选择板卡数、应用夹具和年龄测量，按[构建选项](BUILD_OPTIONS.md)构建 FRESHNESS。 | 每次预热 900 s、观测 2700 s。两种镜像等量延长，直至满足 P1 的发射帧数和样本数。 |

B4 还包括上面现场流程中的独立控制丢失、DATA 丢失、走测和固定
SF7 对比。使用可控衰减或故障夹具并记录受影响的阶段。稳态交付门槛
用于近距离运行。B11 按 [Operations](../en/OPERATIONS.md#acceptance-criteria)
在专用夹具执行 A1–A8，保存带时间戳的 `status`、`health` 和所需的
应用记录 ID 台账。需主动轮询 `health` 时，用能记录命令及响应时间的
独立终端采集故障运行。`capture_bench.py` 只在采集开始和结束时发送
`status`。下面的复位检查评分链路恢复，A1–A8 CSV 评分其他故障项。
B13 的应用夹具在网关接收时输出与原固件一致的 `APP_PAYLOAD`
元数据。另存生成和接收时间、客户端 ID 和记录 ID。原固件的合成流量
没有生成时间或指定的 `LATEST_VALUE` 上报组合。

把示例保存为私有的 `acceptance.json`，将客户端 ID 按 `--client`
端口顺序填写。`case` 可取 `steady`、`mixed`、`reset-gateway`、
`reset-client`、`reset-both`。复位客户端时（包括同时复位），加入
`"reset_client_id": 2` 并填入实际 ID。采集工具把这些字段写入
`capture.json`。

```json
{"evidence":"PHYSICAL","case":"steady","client_ids":[2],"scheduler":"ROTATION","rf_profile":"US_FCC_15_249"}
```

```powershell
$python = Join-Path $env:USERPROFILE '.platformio/penv/Scripts/python.exe'
$run = Join-Path $env:LOCALAPPDATA 'Adaptive-LoRa/captures/B4-one'
$ports = @('--gateway', 'COM_GATEWAY', '--client', 'COM_ID2')
& $python tools/capture_bench.py @ports --seconds 120 --metadata acceptance.json --out $run
& $python tools/capture_join.py $run --out (Join-Path $run 'frames.csv')
& $python tools/bench_acceptance.py $run (Join-Path $run 'frames.csv')
```

每次使用新目录。增加客户端时逐个追加 `--client COM_IDn`，采集时长
按表填写。将 `capture.json`、原始串口日志和 chunk 日志保存在一起。
复位运行用主机单调时钟对齐复位和 Beacon 的接收顺序。实体发射时序
使用探针采集。

按 P3 导出 `timing.csv`。每次开始发射写一行，包括重试和边界帧。
`stream` 为串口别名（`gateway`、`client`、`client-2` 等），
`tx_index` 为该串口从 1 开始的发射序号。`event`、`frame_id`
和 `sequence` 与对应串口行一致。`slot_us` 为重建的时隙起点，
`edge_us` 为 SET_TX 边沿，`end_us` 为 TX_DONE 边沿。所有板卡和
复位前后使用同一整数微秒时基。保留解码的 roster、Grant、重试位图
及物理锚点。Beacon 需要会话格点的起始锚点，才能判定绝对时隙。

```text
stream,tx_index,event,frame_id,sequence,slot_us,edge_us,end_us
```

测量占空比时，在表头末尾添加 `rf_start_us,rf_end_us`，并填写每行的两列。
使用与逻辑分析仪同一时基的校准功率检波器或零跨度频谱仪连续记录至少一个完整配置窗口。
记录射频检测阈值，计入功放上升和下降过程。评分前检查有无无法与串口记录对应的射频突发。
仅有数字边沿时可评估时隙，实测空口时间仍为 NOT MEASURED。

B8 使用[空白现场模板](../../tools/profiles/site-template.json.example)，按现场记录填写所有
`null` 值，再运行 `python tools/secure_provision.py --check --profile site.json`。
该离线预检不会生成密钥或镜像。

B10 实测占空比评分需提供 `--timebase timebase.csv`。使用
[采集标记模板](../../tools/fixtures/bench/timebase.csv.example)，每个串口流从同一采集时钟导出
相同的起止标记。保留原始波形。工具核对标记及射频包络范围。同步和校准仍须用仪器记录证明。
[仪器摘要模板](../../tools/fixtures/bench/instruments.csv.example)保留已有字段。

- PASS 表示所给证据满足该项判据。
- FAIL 表示判据或证据一致性检查失败。
- BLOCKED 表示射频数据符合占空比限值，但缺少共同时基标记。
- NOT MEASURED 表示缺少完整实测。命令返回零仍可能包含该结果。

按 B10 操作从仪器记录导出 `instruments.csv`。每板一行，填写 5 V
供电路径的实测最低电压、电源额定值、空闲和发射电流、扣除测量路径
影响后的最大传导功率和最差时序。网关为时钟参考，填写 0 ppm，
客户端填写相对网关实测漂移。保留原始波形。

对 `PHYSICAL` 评分，保存每块板卡的 `CONFIG`、`RF_CONFIG`、`RF_PROFILE`、
`SECURE_PROFILE` 和 `STATUS`，并使用同一组已绑定配置的 AL08 凭据。用当前工具重新生成联合 CSV。
若无法确定客户端启动段或网关会话，Grant 记为 unknown。仪器 CSV 的请求功率、天线增益和馈线损耗须与日志一致。
标为 NOT MEASURED 的项目仍待验证。

```text
stream,supply_v_min,supply_capacity_ma,idle_ma,tx_ma,requested_dbm,conducted_dbm_max,antenna_gain_dbi,feeder_loss_db,retune_us_max,turnaround_us_max,rearm_us_max,relative_drift_ppm
```

```powershell
& $python tools/bench_acceptance.py $run (Join-Path $run 'frames.csv') `
    --timing (Join-Path $run 'timing.csv') --instruments (Join-Path $run 'instruments.csv')
```

B11 可追加 `--reliability reliability.csv`，表头为 `case,metric,value`。
从专用故障夹具记录导出每项的整数观测值。以实际动作作为耗时零点，
多个板卡或时刻合并时取最差值。保留原始证据并按
[英文 A1–A8 字段表](../en/BENCH_RUNBOOK.md#score-a-hardware-acceptance-run)
填写各指标。

B13 添加 `--deliveries (Join-Path $run 'deliveries.csv')`。使用 P1
字段 `node_id,period_s,sample_id,rx_s,generated_s`，以负载开始作为
零点并保留预热期交付。每个客户端的样本 ID 重复数须为 0。工具报告
每个客户端的平均归一化年龄和超过两倍周期的时间占比。配对观测需要
延长时，在两次运行记录的 `mixed_observation_seconds` 填相同的
预热后计划时长，并比较两次年龄结果。

| 判定项 | 数值目标 |
|---|---|
| 交付和重复 | 同一网关会话、帧、客户端和客户端启动 ID 的应用回调重复数为 0。稳态运行要求 100% 完整轮询有应用接收和客户端 ACK；混合流量和复位运行以网关看到的有效 Request 为分母。每台客户端都须交付。 |
| 时序 | 串口时序故障为 0，单会话 Beacon 的相对发射偏差范围小于 60 ms。有完整探针记录时，每次 SET_TX 须满足从时隙开始（含）到结束（不含）；Beacon、Request 和 DATA 为 60 ms，Grant 和 Bitmap 为 220 ms。TX_DONE 不得比标称结束提前超过 80 ms，Request 和 DATA 的迟到量小于 80 ms，签名控制帧的迟到量小于 240 ms。时长偏差不超过一个符号加 1 ms。 |
| 空中时间 | 每台板卡的滑动窗口符合所选区域限制。`ID_920_923` 在任意 3600 s 内最多 36.000 s。串口 `toa_us` 是理论值，实体判定用至少覆盖一个完整窗口的探针边沿。 |
| 轮询间隔 | 每个 ID 在同一会话至少出现两次。只计网关按时完成发送的信标。ROTATION 连续按注册顺序选组，最大间隔为 `N` 个已发 Beacon。FRESHNESS 用保守上限 `3N − 1`，因为每帧至少容纳一个客户端。1、4、8 台客户端分别为 1、4、8 帧或 2、11、23 帧。 |
| 复位恢复 | 指定板卡恰有一次 BOOT。每个受影响的客户端在复位后最多八次可用轮询内完成交付和 ACK，并观察到新的网关会话或客户端启动 ID。计数排除客户端的法规启动暂停。 |
| 日志隐私 | 带时间戳的协议事件及 `APP_PAYLOAD` 不得带额外字段；字节转储、密钥字段和原固件合成载荷标记出现数均为 0。 |

退出码 0 表示已评分项均未失败。配置检查接受 `band_filter=0` 和 `band_filter=1`。
操作人员在第 13 步核实滤波器。[台架验证](#validate-the-radio-on-the-bench)

缺少仪器 CSV 或未计划复位的判定项显示
`NOT MEASURED`。B4 三次稳态运行都须通过采集、配置、交付、重复、
轮询、时序、区域空中时间和隐私检查。B11 在相应夹具上通过计划复位及
A1–A8。B13 两种规则都须通过链路和调度检查，并使用 P1 样本年龄导出
进行配对比较。把实体仪器结果附入发布门槛 6 的证据。
`tools/fixtures/bench` 中的样例为 HOST 证据。

<a name="validate-the-radio-on-the-bench"></a>

## 台架射频验证

本流程把[时序预算](RF_PROFILES.md#timing-budget)中的暂定射频和时序数值变为实测值。在一轮测试通过之前，
下列各项均为 NOT MEASURED。第 1–4 步使用屏蔽箱或传导连接，不得接辐射天线。

**仪器及最低规格。**

| 仪器 | 要求 |
|---|---|
| 频谱分析仪 | 9 kHz–3 GHz，RBW 1 kHz–1 MHz，RMS 检波，信道功率，99 % 占用带宽，零跨度分辨率 ≤ 10 µs，幅度精度 ±0.5 dB 或更好，可接外部 10 MHz 参考 |
| 频率参考 | 10 MHz，≤ 0.1 ppm，例如 GPS 驯服振荡器，接到频谱仪 |
| 平均功率探头 | 800 MHz–1 GHz，−30 至 +20 dBm，±0.2 dB，用于核对频谱仪信道功率 |
| 衰减器与线缆 | 50 Ω，DC–3 GHz，额定 ≥ 2 W，30 dB 加 10 dB，含 U.FL 转 SMA 跳线；用跟踪源或矢量网络分析仪测量测试频率下整条路径的损耗并记录 |
| 逻辑分析仪 | ≥ 4 通道；边沿计时 ≥ 25 MS/s；占空比测试 ≥ 1 MS/s，存储或流式记录 ≥ 2 小时；3.3 V 门限 |
| 电源 | 稳压 5 V，≥ 500 mA，带电流读数 |
| 滤波器检查（`ID_920_923` 下的网关） | 矢量网络分析仪或带跟踪源的频谱仪，测量已安装的带通滤波器在 915 MHz 和 925 MHz 的抑制 |

**测量点。** SX1262 的 NSS（GPIO 8）、BUSY（GPIO 13）和 DIO1（GPIO 14），在 ESP32-S3 引脚或最近焊盘上测量，
地线接射频屏蔽罩；射频信号从板卡天线接口经跳线和衰减器引出；以及 5 V 供电电流。漂移和收发切换步骤中，
网关和客户端接在同一台逻辑分析仪上并共地。

**采集格式与文件名。** 原始采集保存在 Git 之外，放在[保存结果](#save-the-results)的本轮目录中。文件命名为
`<test>-<board>-<sf>-<power>.<ext>`，例如 `toa-gateway-sf9-14dbm.csv`。逻辑分析仪导出 CSV，列为
`time_s,nss,busy,dio1`；频谱仪曲线导出 CSV，列为 `frequency_hz,level_dbm` 或 `time_s,level_dbm`，另附截图；
功率读数导出 CSV，列为 `time_s,power_dbm`。在[试验记录](../../logs/test/RUN_RECORD_TEMPLATE.md)中记下固件哈希、
区域配置、每个衰减器和线缆的损耗、仪器设置以及两块板的串口采集。

**步骤、样本数与验收标准。**

| 步骤 | 测量量 | 方法 | 样本 | 验收 |
|---:|---|---|---|---|
| 1 | 传导功率 | 125 kHz 信道功率，RMS；在站点使用的各请求功率以及 −9、0、14、22 dBm 下，分别用 SF7、SF9、SF10；加回路径损耗 | 每种设置 10 个报文 | 每个读数 ≤ 请求功率 + 1.0 dB（`txPowerAllowanceDdb`）。否则记录错误条目，在任何辐射使用前提高该余量。 |
| 2 | EIRP | 第 1 步结果 + 天线增益 − 馈线损耗，天线增益取自数据手册或经校准的测试场 | 每个安装 | ≤ 该区域配置对本角色的 EIRP 限值。辐射 EIRP 测量需要经校准的天线测试场，不在本流程内。 |
| 3 | 占用带宽 | 99 % OBW，RBW 1 kHz，SF7 和 SF10 | 每个 SF 10 次扫描 | ≤ 该区域配置的最大信道宽度，且中心频率 ± OBW/2 位于配置频段内 |
| 4 | 频率误差 | 以 10 MHz 参考测量峰值或解调载波，使用配置的频率 | 每块板 10 个报文，分别在上电 1 分钟和 30 分钟后 | \|误差\| 使占用信道仍在配置频段内；记录 ppm 值 |
| 5 | 空口时间 | 逻辑分析仪：SET_TX 后 NSS 上升沿至 DIO1 上升沿（TX_DONE）；用频谱仪零跨度核对 5 个报文 | 每类报文 30 个：Beacon、Request、Grant、位图、SF7–SF10 的 DATA | 与该长度的 `lora::timeOnAirUs` 相差不超过一个符号加 1 ms |
| 6 | 占空比 | `ID_920_923`、登记 8 个客户端、合成负载，用逻辑分析仪记录网关和一个客户端的 DIO1 与 NSS ≥ 2 小时；以 1 秒步长滑动，统计每个 3600 秒窗口内的发射时间 | 每个角色一次连续记录，≥ 2 小时 | 每个窗口每个角色 ≤ 36.000 秒；复位后前 3656.25 秒内无发射 |
| 7 | SF 切换 | 第一条 SetModulationParams 的 NSS 至接收就绪后 BUSY 变低；SF9 到各 DATA SF 并返回 | 每个方向和 SF 30 次 | 最坏值小于 20 ms 切换提前量；报告 p50、p99 和最大值 |
| 8 | 收发切换 | DIO1 TX_DONE 至 SetRx 后 BUSY 变低；DIO1 RX_DONE 至下一次 SET_TX 的 NSS | 各 30 次 | 最坏收发切换加最坏 SF 切换 ≤ 80 ms 射频保护间隔 |
| 9 | 接收重启 | DIO1 RX_DONE 或被拒绝的发射结束，至下一次 SetRx 后 BUSY 变低 | 30 次 | ≤ 80 ms 接收半窗 |
| 10 | 迟发 | 将 SET_TX 的 NSS 边沿与根据时隙表和共同时基重建的时隙起点比较（[P3（英文）](../en/EXPERIMENT_PROCEDURES.md#p3-check-timing-against-the-production-windows)） | 第 6 步中的每次 DATA 和控制发射 | 不得在时隙起点加发射窗口之时或之后发出 SET_TX。Beacon、Request 和 DATA 为 60 ms，Grant 和 ACK 位图为 220 ms。 |
| 11 | 漂移 | 同一逻辑分析仪上，网关 Beacon 的 TX_DONE 对比客户端 Beacon 的 RX_DONE | ≥ 240 帧或 2 小时 | 相对漂移 × 15 秒 ≤ 1 ms；报告 ppm |
| 12 | BUSY | 每条命令的最长 BUSY 高电平 | 第 5–9 步的全部命令 | 记录最大值；超过 1 ms 的值须记录错误条目 |
| 13 | 带通滤波器 | 已安装的滤波器在 915 MHz 和 925 MHz 相对 921.5 MHz 的 S21 | 每个滤波器 1 次 | 抑制 > 50 dB（Kepmen 05/2024，Lampiran Bab II angka 7） |

任一步骤未通过，即停止在该区域配置下的辐射使用。在构建记录中写明结果、仪器设置和日志文件名；只有通过的测试
才能更新[时序预算](RF_PROFILES.md#timing-budget)中的标注。
