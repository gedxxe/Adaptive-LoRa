# 安装与现场测试

[首页](../../README.zh-CN.md) · [协议](SCHEDULED_LINK.md) · [配置](CONFIGURATION.md) · [区域射频配置](RF_PROFILES.md) · [运行](OPERATIONS.md) · [English](../en/BENCH_RUNBOOK.md)

本页从开箱的两块板开始，到完成一次有评分的现场测试为止。英文页为准。首次测试只需两块
Heltec WiFi LoRa 32 V3.4（902–928 MHz 型号）、配套天线、两根 USB 数据线和一台电脑。
需要其他设备的步骤标有“需要……”。目前没有任何空口实测，板卡上的距离、射频时序和交付均为 NOT MEASURED。

首次测试约需 4 小时。使用 `ID_920_923` 时，板卡每次复位后最多静默 3656.25 s（61 min），
之后 1 % 的占空比限制每小时约允许九帧。[原因](#what-a-duty-cycle-limited-test-looks-like)

<a name="before-powering-a-board"></a>

## 上电前

1. 每次都先接天线再上电，只用一块板时也一样。已配置的板卡可能在启动时发射，无天线发射可能损坏功放。
   通电时不要拆下天线。
2. 核对标签为 902–928 MHz 型号，并确认天线在 U.FL 接头上扣紧。配套偶极天线的标称增益约 3 dBi，未经测量。
3. 每块板由一个 USB 口或 USB 电源供电，5 V 下至少 500 mA。不要接电池或第二个电源。
4. 两块板至少相距 2 m，从最低功率 −9 dBm 开始。不要用电缆直接连接两块板的天线口。
5. 确认可以在该地点发射：频率、功率、空口时间和设备。固件检查不能代替许可。`ID_920_923` 还要求网关装有
   带通滤波器。没有滤波器时固件仍会发射，但该测试不符合法规的这一条，须写入测试记录。
   [区域射频配置](RF_PROFILES.md#profiles)

<a name="prepare-the-computer"></a>

## 准备电脑

1. 按[工具链配置（英文）](../agents/VERIFY.md#prerequisites)安装项目 Python 和 PlatformIO。
   下文的 `python` 指该 Python。所有命令在仓库根目录运行。
2. 接上一块板，运行 `pio device list`，记下出现的端口，再对另一块板重复。命令中的 `COMx` 换成该端口。

   | 系统 | 端口 | 没有端口时 |
   |---|---|---|
   | Windows | `COM5` 等 | 安装 [CP210x 驱动](https://www.silabs.com/software-and-tools/usb-to-uart-bridge-vcp-drivers) |
   | macOS | `/dev/cu.usbserial-…` | 换一根线：许多线只供电 |
   | Linux | `/dev/ttyUSB0` 等 | 将用户加入端口所属的组，通常是 `dialout` |

3. 凭据安装工具使用 PlatformIO 为 ESP32 构建保留的 Python。首次构建固件后它才存在。

   macOS 和 Linux：

   ```sh
   ESP_PYTHON="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/penv/bin/python"
   "$ESP_PYTHON" tools/install_secure_nvs.py --help
   ```

   Windows PowerShell：

   ```powershell
   $pioCore = if ($env:PLATFORMIO_CORE_DIR) { $env:PLATFORMIO_CORE_DIR } else { Join-Path $env:USERPROFILE '.platformio' }
   $espPython = Join-Path $pioCore 'penv/Scripts/python.exe'
   & $espPython tools/install_secure_nvs.py --help
   ```

4. 在仓库外选一个私有目录存放配置文件、密钥和采集数据，不得提交到 Git。命令中的文件名和目录名换成完整路径，
   含空格时加引号。

<a name="flash-the-firmware"></a>

## 烧录固件

网关和客户端使用同一镜像，由凭据决定角色。不加选项构建一次，上传前关闭串口监视器。每块板各上传一次。

```sh
pio device list
pio run -e heltec_wifi_lora_32_V3_secure
pio run -e heltec_wifi_lora_32_V3_secure -t upload --upload-port COMx
```

记录提交号和 `.pio/build/heltec_wifi_lora_32_V3_secure/firmware.bin` 的 SHA-256：macOS 用
`shasum -a 256`，Linux 用 `sha256sum`，PowerShell 用 `Get-FileHash`。

上传写入引导程序、分区表和应用程序，保留存放角色和凭据的 `alora_nvs`。新板报告 `CONFIG_INVALID` 和
`PROVISIONING`（`result=radio_disabled`），射频保持关闭。工具支持未开启 Secure Boot 和闪存加密的
8 MB 板卡。凭据以明文存放在闪存中。

<a name="provision-a-new-network"></a>

## 配置新网络

1. 将以下内容存为私有目录中的 `SITE_PROFILE.json`。它描述一个网关（ID 1）和一个客户端（ID 2），使用最低功率。

   ```json
   {
     "profile_version": 2,
     "network": 1,
     "gateway": 1,
     "clients": 1,
     "frequency_khz": 921500,
     "tx_power_dbm": -9,
     "rf_profile": "ID_920_923",
     "antenna_gain_dbi": 3.0,
     "feeder_loss_db": 0.0,
     "band_filter": false,
     "payload_bytes": 32,
     "workload": "synthetic",
     "interval_ms": 3000
   }
   ```

   只有网关装有滤波器时才把 `band_filter` 设为 `true`。增益 3.0 dBi、无馈线损耗时，工具最多接受 16 dBm：
   16 dBm 加 1.0 dB 余量再加 3 dBi，等于客户端的 EIRP 上限 20 dBm。天线增益未经测量，应使用更低的功率。
   [全部字段](CONFIGURATION.md#deployment-profiles) · [空白模板](../../tools/profiles/site-template.json.example)

2. 检查文件，再生成镜像。输出目录必须尚不存在。

   ```sh
   python tools/secure_provision.py --check --profile SITE_PROFILE.json
   python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile SITE_PROFILE.json
   ```

   配置不允许该网络时，工具拒绝生成并给出原因，例如 `rf_eirp_exceeds_limit`。

3. 每块板安装一个镜像：一块装 `gateway-1.bin`，另一块装 `client-2.bin`。此处的 `python` 是安装工具的
   Python：`"$ESP_PYTHON"` 或 `& $espPython`。先不加 `--apply` 运行，它只检查芯片、分区表和已烧录的固件，不写入。

   ```sh
   python tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin
   python tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin --apply
   ```

   安装工具只写 `alora_nvs` 并回读比对。已有凭据的板卡需要 `--replace`。工具报告数据无法确定时，保持板卡原样并
   [离线恢复](OPERATIONS.md#replace-or-revoke-credentials)。

镜像含有密钥。每块板只能取得自己的镜像。

<a name="migrate-a-board-provisioned-before-030"></a>

## 迁移 0.3.0 之前配置的板卡

首次测试可跳过，按上一步配置新网络更简单。要保留旧凭据，先上传当前固件，再复制旧的 `nvs` 分区。
先不加 `--apply` 运行。

```sh
python tools/install_secure_nvs.py --port COMx --from-default-nvs --apply
```

仅在 `alora_nvs` 未使用时可行。复制的记录还需要区域射频配置才能启动射频。
[旧记录](OPERATIONS.md#add-a-regional-rf-profile-to-an-older-record)

<a name="check-both-boards"></a>

## 检查两块板

打开串口监视器，按 RESET，发送 `status`。其他工具使用端口前关闭监视器。

```sh
pio device monitor --port COMx --baud 115200
```

| 串口行 | 两块板的预期 |
|---|---|
| `STATUS` | `fw=0.3.0-alpha.1`、`protocol=7`、`profile=secure`、`radio=ready`、`loop_watchdog=1` |
| `SECURE_PROFILE,schedule_version=4` | 两块板的 `generation` 相同，`profile_binding=bound`，客户端 `auto_sample=1` |
| `CONFIG` | `role` 和 `node_id` 正确，`stored_schema=3`，频率、功率和 `payload_ceiling_bytes=32` 相同 |
| `RF_PROFILE` | `profile=ID_920_923`、`tx_allowed=1` |
| `AIRTIME` | `airtime_wait`、`available_us` 和窗口内已用时间。第一小时内 `available_us=0` 属于正常。 |
| `SCHEDULE_CONFIG`，仅网关 | `period_us=15000000`、`registered_count=1`、`max_group=8`、`adr_rule=LEGACY`、`adr_options=none`、`scheduler=ROTATION` |
| `DELIVERY_MODE` | 两块板均为 `on`。[交付模式](CONFIGURATION.md#delivery-mode) |

<a name="what-a-duty-cycle-limited-test-looks-like"></a>

## 占空比限制下的测试过程

板卡没有复位后仍保持的时钟，所以每次复位后都把每小时限额按已用完计算。只有一个客户端时，测试随后分段进行。
下列数值按固件的 `ID_920_923` 空口时间规则计算：

| 上电后时间 | 现象 |
|---|---|
| 0–61 min | 不发射。网关显示 `AIR WAIT`，客户端显示 `SEARCH`。 |
| 61–63 min | 约九帧，每 15 s 一帧。每帧占用网关空口时间 3.426 s，每小时限额为 36 s。 |
| 63–122 min | 再次静默。客户端 120 s 未收到 Beacon 后报告 `state=LINK_LOST`，此处属于预期。 |
| 122–125 min | 下一组九帧 |

- 任一板复位后，该板的 61 min 重新开始。打开串口可能使板卡复位。先启动采集，再等待。
- 先给客户端上电。网关先启动时，会把空口时间用在无人应答的 Beacon 上。
- 防止电脑休眠：macOS 用 `caffeinate -i COMMAND`，Linux 用 `systemd-inhibit COMMAND`，Windows 中关闭睡眠。

<a name="confirm-delivery"></a>

## 确认交付

1. 两块板相距 2–5 m，中间无遮挡。将测试描述存为私有目录中的 `steady.json`：

   ```json
   {"evidence":"PHYSICAL","case":"steady","client_ids":[2],"scheduler":"ROTATION","rf_profile":"ID_920_923"}
   ```

2. 按[保存结果](#save-the-results)启动 9000 s 的采集，覆盖两段发射。
3. 在第一段发射期间比较两份日志。连续三帧中，同一 `frame_id` 在网关上有 `APP_PAYLOAD`（`bytes=32`），
   在客户端上有 `V3_PAYLOAD_RESULT`（`result=accepted`），即表示这对板卡工作正常。32 B 包括 6 B 记录头和 26 B 测试样本。
4. 然后另开一次运行，重启网关，确认空口等待结束后恢复交付。再分别对客户端和两块板同时重启做同样检查。

`probe` 在客户端上额外排入一个测试样本，返回 `SECURE_PROBE`（`result=queued`）。由应用提供样本的客户端使用
`"workload": "application"`，显示 `auto_sample=0`。编译选项 `ADAPTIVE_LORA_SECURE_APP_ONLY=1` 只改变默认负载。

<a name="read-the-display"></a>

### 读取屏幕

| 显示 | 含义 |
|---|---|
| `SYNC` / `SEARCH` | 客户端近期收到经验证的 Beacon / 正在监听 |
| `LAST WAIT` / `LAST STALE` | 尚无经验证的 Grant 或 ACK 位图 / 上一次距今至少两帧 |
| `GROUP WAIT` 和 `SYNC` | 当前帧轮询其他客户端 |
| `TX SF8` | 上次发送 DATA 的 SF。失去联系后仍保留。 |
| `ACKED DATA SF8` | 上次由网关确认的 DATA 的 SF |
| `NO GRANT` | Request 已发送，未收到匹配的 Grant |
| `REQ FAIL`、`NO TX` | Request 未发送，或已授权的 DATA 未发送 |
| `APP MISSING` / `APP UNKNOWN` | 网关未列出该 DATA / 未收到有效的 ACK 位图 |
| `AIR WAIT` | 空口时间限制推迟了下一次发射 |

<a name="if-the-pair-does-not-deliver"></a>

### 不能交付时

| 现象 | 检查 |
|---|---|
| `CREDENTIAL MISSING`、`CREDENTIAL INVALID`、`PROFILE MISMATCH` | 该板的镜像、角色和 `generation`，再重装它自己的镜像 |
| `RF PROFILE REFUSED`、`RF PROFILE MISSING` | `CONFIG_INVALID` 中的原因。[检查项](RF_PROFILES.md#checks-before-the-radio-starts) |
| `RADIO FAULT`、`RADIO_INIT` 的 `result=failed` | USB 供电、板卡型号。保留 `code` 值。 |
| 发射期间客户端一直显示 `SEARCH` | 频率和 `generation` 是否相同、天线、距离 |
| `NO GRANT` 或 `APP UNKNOWN` | 按 `frame_id` 比较两份日志。客户端接收网关的信号不够好。 |
| `security_launch_late`、`radio_launch_late` | 该板错过了一个发送时隙。保留日志并检查下一帧。 |

<a name="run-the-field-test"></a>

## 现场测试

近距离运行通过后再做。网关与电脑固定在一处。客户端用 USB 移动电源供电并随身携带，读取其屏幕。
有些移动电源在低负载时会关断，使板卡复位。

1. 选择功率，例如 14 dBm。改变功率需要为两块板生成新代次：

   ```sh
   python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile SITE_PROFILE.json --previous PRIVATE_OLD_DIRECTORY
   ```

   两块板都用 `--replace` 安装，检查命令和 `--apply` 命令都要加。同一组距离测试中，功率、天线及其朝向保持不变。
2. 每段发射测一个位置，约每小时一个。在静默时间移动，不要关闭客户端。从近处开始，之后例如每次距离加倍。
3. 每个位置记录时间、距离、天线高度和朝向、障碍物、`RSSI`、`SNR`、`TX SF` 和 `ACKED DATA SF`。
   最近六次轮询中 DATA SF 有变化时，多停留一段发射。
4. 交付停止时，回到上一个正常位置，确认链路恢复。`SEARCH` 或 `NO GRANT` 指向 SF9 控制报文丢失，
   `APP MISSING` 指向 DATA 丢失。
5. 比较两种设置前，在另一天或以相反方向重复。比较模式、SF 规则或功率时，路线、固件提交和客户端设置保持相同。

<a name="stop-conditions"></a>

### 停止条件

出现以下任一情况时停止，先保存日志再做任何更改：

- 发射被拒绝，或 `AIRTIME` 不能解释等待；
- 板卡发热、无命令复位或天线脱落；
- 两块板的日志显示不同的设置或代次；
- 同一网关会话内，同一样本两次到达应用；
- 串口日志有缺失，或 `log_dropped` 不为 0；
- 时序故障（`timing=invalid`）反复出现；
- 场地或频段的负责人要求停止。

<a name="more-clients"></a>

### 更多客户端

需要更多板卡。一对板卡通过后，依次使用四个和八个客户端。修改 `clients`，用 `--previous` 生成新代次，
并安装到每块板。至少采集两轮，一轮指所有客户端各轮询一次。SF7、32 B 时一帧容纳三个客户端，
因此八个客户端每轮需要三帧。有客户端始终不能交付时停止。只登记实际存在的客户端：缺席的客户端仍占用轮询。
[容量表](SCHEDULED_LINK.md#rotating-schedule)

<a name="save-the-results"></a>

## 保存结果

每次运行使用新目录。有多个客户端时，按 ID 顺序重复 `--client`。

macOS 和 Linux：

```sh
run="$HOME/alora-runs/pair-steady-1"
python tools/capture_bench.py --gateway GATEWAY_PORT --client CLIENT_PORT --seconds 9000 --metadata steady.json --out "$run"
python tools/capture_join.py "$run" --out "$run/frames.csv"
python tools/bench_acceptance.py "$run" "$run/frames.csv"
```

Windows PowerShell：

```powershell
$python = (Get-Command python -CommandType Application | Select-Object -First 1).Source
$run = Join-Path $env:LOCALAPPDATA 'alora-runs/pair-steady-1'
& $python tools/capture_bench.py --gateway COM_GATEWAY --client COM_CLIENT --seconds 9000 --metadata steady.json --out $run
& $python tools/capture_join.py $run --out (Join-Path $run 'frames.csv')
& $python tools/bench_acceptance.py $run (Join-Path $run 'frames.csv')
```

采集保存每块板的原始串口字节、时间记录和含校验和的 `capture.json`。它只在开始和结束时发送 `status`。
不要编辑或重命名这些文件。附上填写好的[测试记录](../../logs/test/RUN_RECORD_TEMPLATE.md)和镜像哈希。

`frames.csv` 中每个客户端、每个网关帧占一行：

```text
run_id,gateway_boot,frame_id,node_id,client_boot,grant_seen,payload_bytes,data_sf,first_tx,first_received,app_accepted,client_ack,attempts,rssi_dbm,snr_db,rx_us,timing,segment
```

距离测试时，用 `--board COMx` 单独记录网关。把其 `board.log` 以 `gateway.log` 为名复制到新目录，再合并该目录。
如果另一台电脑记录了客户端，把那份 `board.log` 以 `client.log` 为名放入同一目录。没有它时，客户端各列为 `unknown`。
按位置报告 `app_accepted=yes` 的行所占比例，并给出行数、RSSI、SNR 和 DATA SF。

阅读各行时注意：

- `timing=invalid` 是板上的调度故障，不是无线丢失。
- `V3_LINK_SAMPLE` 中的 `app=refused` 表示网关日志队列已满。统计丢失前先查 `log_dropped`。
- 仅凭缺少一行不能判断原因。排除采集首尾不完整的帧。

<a name="score-a-hardware-acceptance-run"></a>

## 硬件验收评分

`bench_acceptance.py` 检查一次覆盖全部板卡的采集。一次运行只用一个镜像和一个凭据代次。

| 运行 | 操作 | `case` | `ID_920_923` 的 `--seconds` |
|---|---|---|---|
| 近距离 | 无 | `steady` | 9000 |
| 网关重启 | 第一段发射中确认两个样本后按 RESET | `reset-gateway` | 13000 |
| 客户端重启 | 对客户端做同样操作。加入 `"reset_client_id": 2`。 | `reset-client` | 13000 |
| 同时重启 | 对两块板同时操作。加入 `"reset_client_id": 2`。 | `reset-both` | 13000 |

四个或八个客户端时，延长采集，直到等待结束后每个客户端都轮询两次。没有占空比限制的配置，一个客户端需要 120 s，
四个需要 180 s，八个需要 300 s。

| 检查 | 通过条件 |
|---|---|
| 设置 | 网络、频率、功率、载荷上限和代次相同，schema 3，`log_dropped=0` |
| 交付 | 稳定运行中每次完整轮询都被接收并确认。复位运行中，每次有有效 Request 的轮询都如此。此目标用于近距离，不用于距离测试。 |
| 重复 | 同一会话、帧、客户端和客户端启动内，重复的 `APP_PAYLOAD` 为 0 |
| 轮询间隔 | `N` 个客户端时，轮换模式最多 `N` 个已发送帧，新鲜度模式最多 `3N − 1` 个 |
| 串口时序 | 时序故障为 0，Beacon 起始时间的离散小于 60 ms |
| 空口时间 | `ID_920_923` 下任意 3600 s 内计算值不超过 36.000 s，复位后最初 3656.25 s 不发射 |
| 复位 | 被复位的板恰好一条 BOOT，其他客户端没有，八次轮询内恢复交付 |
| 日志保密 | 日志中没有载荷或密钥字段 |

工具对每项输出 PASS、FAIL、BLOCKED 或 NOT MEASURED。退出码 0 表示没有失败项。没有仪器文件时，
`tx_slots`、`measured_airtime`、功率、供电和故障测试保持 NOT MEASURED。采集开头出现 BOOT 行，表示打开串口使板卡复位，
复位检查随之失败：换用不会使板卡复位的连接重测，或报告失败及其原因。
[仪器文件（英文）](../en/EXPERIMENT_PROCEDURES.md#files-for-the-scorer)

<a name="validate-the-radio-on-the-bench"></a>

## 用仪器验证射频

需要频谱仪、衰减器、逻辑分析仪和功率检波器。首次测试不需要。此流程通过前，传导功率、EIRP、带宽、频率误差、
空口时间、占空比和射频保护时间均为 NOT MEASURED。占空比使用公共时钟上检波射频信号的边沿，不使用数字信号的边沿。
[射频验证（英文）](../en/EXPERIMENT_PROCEDURES.md#rf-validation)
