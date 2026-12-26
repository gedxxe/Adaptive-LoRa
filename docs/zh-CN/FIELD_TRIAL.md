# 首次现场试验

[台架与仪器](BENCH_RUNBOOK.md) · [运行记录](../../logs/test/RUN_RECORD_TEMPLATE.md) · [English](../en/FIELD_TRIAL.md)

1. **准备双板（requires hardware，需要硬件）。** 核对 902–928 MHz 版 Heltec WiFi LoRa 32 V3.4 和 U.FL 接口。上电前接入合适的 50 Ω 天线或负载。每块板只用一路额定至少 500 mA 的稳压 5 V 电源，并为 CP210x 串口连接 USB 数据线。记录最低供电电压、空闲电流和发射电流。双板使用带衰减的传导链路，或在传导检查后使用获准的辐射环境。B8 由所有者决定现场授权、频段、功率、天线和滤波器。

   | 固件配置 | 当前镜像和板卡的检查结果 |
   |---|---|
   | `ID_920_923` rev 1 | 检查 920–923 MHz、功率和 1 h 内 1 % 的占空比。记录网关滤波器声明。上电后约等待 61 min 才可发射，运行中也可能等待预算。 |
   | `US_FCC_15_249` rev 1 | 检查信道和估算的 −1.3 dBm EIRP 上限。所有者须提供场强和发射限值的测量证据。 |
   | `US_FCC_15_247_FHSS` rev 2 | 拒绝，原因 `rf_hopping_required`。 |
   | `EU_868_SRD` rev 2 | 拒绝，原因 `rf_band_outside_board`。 |

   表中列出固件检查。未经核实的限值禁止发射。**915.0 MHz、22 dBm 是暂定台架设置。** 默认安装参数无法通过表中任何配置。写入前先填入所有者确认的现场参数。[射频配置与来源](RF_PROFILES.md)

   使用 `ID_920_923` 时，在 `band_filter` 中声明网关是否装有法令要求的滤波器。两种声明下固件均可发射。未装滤波器的运行不符合该条款，运行记录须注明。装有滤波器时，按台架验证第 13 步确认 915 MHz 和 925 MHz 处抑制 > 50 dB。[台架验证](BENCH_RUNBOOK.md#validate-the-radio-on-the-bench)

2. **编译和生成。** 在仓库根目录运行 PowerShell。将生成目录置于仓库外的受保护存储。复制模板并按实际配置修改 `rf_profile`、`frequency_khz`、`tx_power_dbm`、`antenna_gain_dbi`、`feeder_loss_db` 和网关 `band_filter` 声明。首轮保持网关 1、客户端 2、`clients=1`、`payload_bytes=32`、`workload=synthetic`、`interval_ms=3000`。

   ```powershell
   $pio = Join-Path $env:USERPROFILE '.platformio/penv/Scripts/pio.exe'
   $python = Join-Path $env:USERPROFILE '.platformio/penv/Scripts/python.exe'
   $private = Read-Host 'Path to existing protected storage'
   $profile = Join-Path $private 'trial-profile.json'
   $images = Join-Path $private 'pair-images'
   & $pio run -e heltec_wifi_lora_32_V3_secure
   Get-FileHash .pio/build/heltec_wifi_lora_32_V3_secure/firmware.bin
   Copy-Item tools/profiles/bench-pair.json $profile
   # Edit and save $profile before continuing. $images must be new.
   & $python tools/secure_provision.py --bin --out $images --profile $profile
   ```

   检查每个退出码。同一次运行的所有板使用同一默认镜像和凭据代。私下保管镜像和清单。板上已有凭据代时，生成命令加 `--previous` 指向前一代保存目录，两次安装命令均加 `--replace`。仍使用默认 NVS 且需保留旧配置时按 B9 迁移。[迁移](BENCH_RUNBOOK.md#migrate-a-board-provisioned-before-030)

3. **刷写、配置和检查（requires hardware，需要硬件）。** 运行 `& $pio device list`。逐板将 `$port` 设为实际 COM 口，`$image` 设为 `$images` 下该板的 `gateway-1.bin` 或 `client-2.bin`。刷写和安装前关闭串口监视器。

   ```powershell
   & $pio run -e heltec_wifi_lora_32_V3_secure -t upload --upload-port $port
   & $python tools/install_secure_nvs.py --port $port --image $image
   & $python tools/install_secure_nvs.py --port $port --image $image --apply
   & $pio device monitor --port $port --baud 115200
   ```

   预检通过后运行 `--apply`。按 RESET 后发送 `status`。空板显示 `CONFIG_INVALID` 和 `PROVISIONING`，其中 `result=radio_disabled`。成功配置后显示 `BOOT` 和 `result=0.3.0-alpha.1`、`CONFIG_VALID`、`RADIO_INIT`，以及带正确角色、`radio=ready` 和 `loop_watchdog=1` 的 `STATUS`。对照两板的 `SECURE_PROFILE` 凭据代及调度版本 4、`RF_PROFILE` 和 `RF_CONFIG`。核对设定频率、功率、`control_sf=9`、网关 `sf_policy=LEGACY` 和客户端 `sf_policy=gateway_grant`。检查 `SCHEDULE_CONFIG` 的 `scheduler=ROTATION` 和注册数量。两块板的 `DELIVERY_MODE` 必须一致。

4. **采集和评分（采集 requires hardware，需要硬件）。** 关闭监视器。用实际端口填写 `$gatewayPort` 和 `$clientPorts`，客户端端口按节点 ID 排序。没有占空比等待时，1、4、8 个客户端的 `$seconds` 分别设为 120、180、300。有占空比上限时，等待 `airtime_resumed` 后采集至少两小时并覆盖两个完整轮询周期。将 `$run` 设为新的私有目录。双板时按下列命令写入元数据。扩容时更新客户端 ID。

   ```powershell
   $metadata = "$run.json"
   $rf = (Get-Content -LiteralPath $profile -Raw | ConvertFrom-Json).rf_profile
   @{evidence='PHYSICAL'; case='steady'; client_ids=@(2); scheduler='ROTATION'; rf_profile=$rf} |
       ConvertTo-Json -Compress | Set-Content -LiteralPath $metadata -Encoding utf8
   $ports = @('--gateway', $gatewayPort)
   foreach ($port in $clientPorts) { $ports += @('--client', $port) }
   & $python tools/capture_bench.py @ports --seconds $seconds --metadata $metadata --out $run
   & $python tools/capture_join.py $run --out (Join-Path $run 'frames.csv')
   & $python tools/bench_acceptance.py $run (Join-Path $run 'frames.csv')
   ```

   双板需有连续三次网关 `APP_PAYLOAD` 对应客户端 `V3_PAYLOAD_RESULT` 的 `result=accepted`。以帧 ID 和启动分段匹配。OLED 第 1 页显示客户端 `SYNC` 和网关 DATA 接收，第 2 页显示 `APP ACCEPTED` 和 `ACKED DATA SF`，第 3 页显示 ACK 位图。另取 `case=reset-gateway` 的采集。没有占空比限制时采集 300 秒，在第 60 秒按 RESET。有占空比限制时在两个完整轮询后按 RESET。确认静默超帧和空中时长等待结束后恢复交付。扩到 4 个再到 8 个客户端时，修改配置的 `clients`，按第 2 步命令生成新凭据并加 `--previous` 指向前一代。重复第 3 步，已有凭据的板两次安装命令均加 `--replace`。两个完整轮询周期内所有 ID 都应有交付。若客户端无交付、应用收到重复数据、意外复位、串口缺失或出现无解释的时序异常，停止扩容。缺少探头和仪器文件的项目会显示 NOT MEASURED。[验收输入](BENCH_RUNBOOK.md#score-a-hardware-acceptance-run)

5. **恢复（requires hardware，需要硬件）。** 保存双板串口记录，发送 `status` 和 `health`。遇到 `CREDENTIAL MISSING`、`CREDENTIAL INVALID` 或 `PROFILE MISMATCH`，先核对板的镜像、角色、凭据代和射频字段再重装。遇到 `RF PROFILE UNVERIFIED` 或 `RF PROFILE REFUSED`，在 `CONFIG_INVALID` 中查看原因，确认 B8 后再改配置。遇到 `RADIO FAULT` 和 `RADIO_INIT,result=failed`，查看同一行的 `code`，检查供电与硬件版本，并使用射频故障夹具。遇到 `AIR WAIT`，查看 `AIRTIME`、`airtime_wait` 和 `airtime_refused`，保持通电让窗口到期。遇到 `SEARCH`、`NO GRANT` 或 `APP UNKNOWN`，对照双板记录、地区与网络字段，以及 `SECURITY_TIMING`、`ADR_TIMING`。反复重启时先记录 `RESTART HOLD`。回退前保存采集，确认旧镜像支持已安装凭据格式、分区、调度和已授权射频设置。从已验证的旧版本目录对每块板执行第 3 步的刷写命令，保留 `alora_nvs` 和 `alora_ses`。遇到不兼容版本，按隔离台架的迁移和回退步骤操作。[恢复](OPERATIONS.md#recovery-procedures) · [回退](SECURE_DEPLOYMENT.md#migrate-or-roll-back-firmware)

## 双板复位和停止条件

发射前完成 B8 授权。先以一台网关和一台客户端完成 B10 台架实测并保留共同时基的波形。
确认连续三次不同样本交付且客户端均收到对应 ACK。分别采集仅网关复位、仅客户端复位和双板同时复位，
等待启动保护和空口预算等待结束后再判断恢复。双板全部通过后，先扩至四台客户端，再扩至八台。
若出现拒绝、原因不明的等待、漏交付、重复交付、意外复位、证据丢失、配置不一致，或射频及时序超出授权限值，
停止测试。仅回退固件前先保存记录，确认旧镜像支持当前凭据代次、角色架构、调度和射频配置。
