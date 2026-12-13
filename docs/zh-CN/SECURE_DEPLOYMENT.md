# 安全部署

[首页](../../README.zh-CN.md) · [威胁模型（英文）](../en/THREAT_MODEL.md) · [安全策略（英文）](../../SECURITY.md) · [现场测试](BENCH_RUNBOOK.md) · [English](../en/SECURE_DEPLOYMENT.md)

供运维人员部署 `0.3.0-alpha.1`、调度修订版 4 网络时使用的检查表。每一步都写明需要记录的内容。
[威胁模型](../en/THREAT_MODEL.md)说明每一步的原因以及仍未受保护的部分。本项目不声称符合 IEC 62443
或任何其他标准。

## 配置之前

1. 用同一提交为所有板卡构建固件：`pio run -e heltec_wifi_lora_32_V3_secure`。记录提交、`PLATFORM:`
   行（`Espressif 32 (55.3.311)`）、`firmware.bin` 的 SHA-256、编译选项和主机操作系统。同一提交在
   Linux 与 Windows 上构建时，`firmware.bin` 内嵌的 ELF 摘要可能不同（ERR-116）。
   [工具链配置（英文）](../agents/VERIFY.md#prerequisites)
2. 按[依赖清单](../../SECURITY.md#dependency-security-inventory)逐项核对各依赖的安全公告。
3. 准备一台离线主机生成凭据。输出目录放在仓库之外的加密存储上，仅运维人员可读。

<a name="generate-a-credential-generation"></a>

## 生成凭据代次

1. 首个网络：`python tools/secure_provision.py --bin --out NEW_DIR --profile PROFILE.json`。每次运行都创建
   新目录和新代次，已存在的目录会被拒绝。
2. 轮换或撤销：加上 `--previous OLD_DIR`。新的 `generation.json` 把旧代次记为祖先，并沿用其撤销记录。
   将待撤销的 ID 加入配置文件的 `revoke` 列表。`--revoke ID` 用于省略 `--profile`、通过命令行设置网络的方式。
   确需解除撤销时，从配置文件列表移除该 ID，并同时传入 `--previous` 和 `--reinstate ID`。
3. 记录 `generation.json` 中的 `generation` 值，其前八位十六进制数字即各板卡报告的代次标签。
   清单中的 `network_profile` 给出每条凭据绑定的频率、发射功率、载荷上限和区域配置 ID。
4. 切勿把密钥材料、镜像或清单复制到仓库、工单或聊天中。

<a name="install"></a>

## 安装

更换已识别的板卡身份需单独指定 `--allow-identity-change`。安装工具拒绝降低同一身份的网关计数。
同一代次或同一网关签名密钥下，客户端的会话下限也不得降低。写入中断后应保留无法识别的内容并先做离线恢复。

1. 每次只连接一块板卡，上传选定的构建。使用实测端口，并关闭串口监视器。[台架烧录](BENCH_RUNBOOK.md#flash-the-firmware)
2. `python tools/install_secure_nvs.py --port COMx --image NEW_DIR/client-N.bin` 会检查芯片、分区表、
   `app0`、芯片保护状态、`generation.json` 中的镜像摘要和网络配置、板上的代次以及网关的撤销记录。网关使用 `gateway-N.bin`。
   对应的 `firmware.bin` 和 `partitions.bin` 不在 `.pio/build/heltec_wifi_lora_32_V3_secure` 时传入 `--build-dir`。
   检查与安装采用相同参数。有意替换已安装的代次时，两次都加 `--replace`。检查通过后再加 `--apply` 重跑。
   仅检查也会打开实板串口。无板卡时运行 `python tools/install_secure_nvs.py --help` 和
   `python -m unittest discover -s tools -p test_secure_provision.py -v`。
3. 没有书面理由时，不要使用 `--allow-unrelated`、`--allow-reinstate` 或 `--legacy-image`，理由须写入运行记录。
4. 尽量在网关首个会话之前安装所有客户端：从未确认过会话的客户端会以退避方式响应任何会话的重放信标（RR3）。

<a name="select-the-installer-python"></a>

### 选择安装工具使用的 Python

安装工具从当前 PlatformIO 核心的 `packages/tool-esptoolpy` 目录导入 esptool。独立的项目虚拟环境可能缺少它的
Python 依赖。安装工具和随附的 `esptool.py` 使用 ESP32 构建准备的 pioarduino Python。接板前先在 PowerShell 中检查。

```powershell
$pioCore = if ($env:PLATFORMIO_CORE_DIR) { $env:PLATFORMIO_CORE_DIR } else { Join-Path $env:USERPROFILE '.platformio' }
$espPython = Join-Path $pioCore 'penv/Scripts/python.exe'
$espTool = Join-Path $pioCore 'packages/tool-esptoolpy/esptool.py'
& $espPython $espTool --help
& $espPython tools/install_secure_nvs.py --help
```

安装命令中的 `python` 换成 `& $espPython`。Linux 上在当前核心目录下使用 `penv/bin/python`。
生成工具和 Python 测试继续使用项目 Python。

## 逐板检查

运行 `status` 并保存输出。

| 字段 | 期望值 |
|---|---|
| `SECURE_PROFILE` 的 `schedule_version` | 所有板卡均为 `4` |
| `SECURE_PROFILE` 的 `generation` | 清单中 `generation` 的前八位十六进制数字 |
| `SECURE_PROFILE` 的 `profile_binding` | 新代次为 `bound`。旧凭据报告 `legacy`，启动时记录 `legacy_unbound_profile`。 |
| `SECURE_PROFILE` 的 `session` | 网关：使用已保存的计数器开始新会话时加一 |
| `SECURE_PROFILE` 的 `session_floor` | 客户端：收到匹配的 Grant 后等于网关会话号；保存成功后，复位仍保留 |
| `RF_PROFILE` | `tx_allowed=1`，且为现场所用配置 |
| 日志 | `V3_DROP` 报告原因，并在有帧数据时给出帧元数据。运行记录不得包含密钥或载荷字节。 |

## 运行

- 把板卡放在无法接触 USB 口的外壳中。闪存加密关闭时，能接触该端口的人可以读出全部密钥（RR1）。
- 关注 `V3_DROP` 中的 `stale_beacon` 或 `beacon_off_lattice`、客户端显示的 `SESS HOLD`，以及 `DELIVERY`
  和 `SECURITY_TIMING` 行中的 `auth_drops`。数值上升时，核对两端的代次、网络 ID 和近期会话变化。
- 丢失或被盗的板卡视为已被攻破：生成撤销该板卡的新代次，并安装到其余所有板卡。

<a name="re-provision-the-network-profile"></a>

## 重新配置网络

1. 停止网络运行。如果仅一块板卡报告 `security_profile_mismatch`，核对它的清单和网络的代次。
   网络配置未变时，使用 `--replace` 重新安装当前代次中该板卡的正确镜像。恢复运行前核对其状态和送达结果。
2. 修改频率、发射功率、载荷上限或区域配置 ID 时，更新 `PROFILE.json`，然后运行
   `python tools/secure_provision.py --bin --out NEW_DIR --profile PROFILE.json --previous OLD_DIR`。
   以当前代次作为 `OLD_DIR`，保留撤销记录。需要使新网关从已记录的会话下限之后开始时，执行
   [会话恢复流程](#recover-a-gateway-session)。旧凭据升级时，两种清单格式都可作为父代。
   如果旧代次早于清单机制，将已知的撤销记录加入 `PROFILE.json`，生成时省略 `--previous`，并记录本次替换需要
   `--allow-unrelated` 的原因。
3. 向每块板卡上传支持 `AL08` 的固件，用 `--replace` 安装 `NEW_DIR` 中对应的镜像。
   用 `status` 核对代次、`profile_binding=bound` 和射频设置。恢复运行前确认一个样本已送达并收到确认。

<a name="recover-a-gateway-session"></a>

## 恢复网关会话

只重装固件时，保留 `alora_nvs`。网关的计数器存于 `alora_ses/gateway`，每个客户端的会话下限存于 `alora_ses/floor`。
网关丢失计数器会从 1 开始编号。会话下限更高的客户端会拒收其信标（ADR-071）。

必须替换网关 NVS 时，用 `--previous OLD_DIR` 为整个网络轮换当前代次。每次生成都会创建新密钥。若要为新代次指定
会话号下限，读取所有活动客户端的 `session_floor`，取最大值 `N`，在生成命令中加 `--gateway-session-floor N`。
将该代次安装到每块活动板，并核对网关的 `session` 大于 `N`。[更换或撤销凭据](BENCH_RUNBOOK.md#replace-or-revoke-credentials)

<a name="migrate-or-roll-back-firmware"></a>

## 迁移或回退固件

1. 暂停整个网络运行。记录当前和目标提交、固件哈希、空口版本、调度修订版、NVS 布局和已保存的角色架构。
   私下保存当前的部署配置文件和凭据代次。带有未知或较旧镜像的板卡上电前要接射频负载或采用隔离的传导台架。
2. 向所有板卡上传当前版本。默认 `nvs` 中的旧空口 v7 凭据仅在确定需要保留且该分区完好时使用迁移方式。
   架构 1 和 2 的设置会被暂存，板卡报告 `rf_profile_missing`。在每块迁移板卡上保存校验后的架构 3 记录，
   或为整个网络安装新代次。旧记录或凭据缺失时采用新代次。恢复运行前核对调度修订版 4 和射频配置，
   并确认一份样本已交付且收到 ACK。[迁移与架构升级](BENCH_RUNBOOK.md#migrate-a-board-provisioned-before-030)
3. 只回退固件前，先用兼容两端排空并核对客户端 FIFO。保留分区表及两个 NVS
   分区，按[交付模式回退](CONFIGURATION.md#delivery-mode)操作。确认目标支持已安装的角色架构及凭据，并采用相同的 NVS 布局和会话顺序记录。
   只接受 `AL07` 的目标会拒绝 `AL08` 凭据。此类回退使用下方的隔离台架流程。
   从目标检出目录构建并上传到每块板卡，保留 `alora_nvs`。恢复运行前按目标版本检查状态与交付。
4. 只读架构 1 或 2 的目标版本无法使用架构 3 角色记录。读默认 `nvs` 的目标版本在首次启动时可能读到迁移前的旧凭据。
   不兼容的回退只在隔离台架上进行。保存恢复所需设置后，对每块要重建的板卡执行[整片擦除与回读流程](#decommission-a-board)，
   然后按目标检出目录中的指南和安装工具，构建、上传并生成新的台架凭据。当前版本的 `--from-default-nvs` 只会将数据单向复制到
   未使用的 `alora_nvs`。若目标副本字节完全相同，无需写入。替换已安装代次时，使用生成的镜像并检查谱系。
   使用目标版本的安装工具处理其布局。未实施区域空口时间限制的版本只在隔离台架上运行。
5. 台架板卡恢复到当前版本时，重新构建当前镜像，为所有板卡安装沿用已保存撤销记录的全新架构 3 代次，再逐板检查。
   恢复流程不使用旧闪存快照。原始快照会恢复已撤销的密钥，并可能回退会话计数器或下限。

### 升级时清除已有的核心转储

当前固件会阻止 SDK 写入新的核心转储。升级后，旧固件写入的字节仍留在闪存中。曾运行旧固件的板卡上传当前镜像后，
先核对当前分区表，再擦除从 `0x7F0000` 起的整个 64 KiB `coredump` 区域，然后恢复运行。使用已确认的端口和上文
的 esptool 解释器。在私有工作目录中核对两条命令的退出码，并确认回读的每个字节都是 `0xFF`。

```powershell
& $espPython $espTool --chip esp32s3 --port COMx erase-region 0x7F0000 0x10000
& $espPython $espTool --chip esp32s3 --port COMx read-flash 0x7F0000 0x10000 coredump.bin
python -c "from pathlib import Path; raise SystemExit(Path('coredump.bin').read_bytes() != bytes([255]) * 0x10000)"
```

保留校验结果并删除回读文件。回退到旧镜像后，固件可能写入新的核心转储。再次升级后重复此步骤。

<a name="decommission-a-board"></a>

## 退役板卡

1. 除非整个网络停用，先生成撤销该客户端 ID 的新代次（见上文）。
2. 擦除整片闪存：`pio run -e heltec_wifi_lora_32_V3_secure -t erase --upload-port COMx`。这会清除固件、
   `alora_nvs`、默认 `nvs`、`alora_fifo` 交付记录以及可能含有栈内容的 `coredump` 分区（RR2）。
3. 将当前 8 MB 布局的四个数据区域回读至仓库外的私有目录。使用上述 esptool 解释器，将 `COMx` 换为已确认的端口。
   检查每个命令的退出码。

   ```powershell
   & $espPython $espTool --chip esp32s3 --port COMx read-flash 0x670000 0x5000 alora_nvs.bin
   & $espPython $espTool --chip esp32s3 --port COMx read-flash 0x9000 0x5000 nvs.bin
   & $espPython $espTool --chip esp32s3 --port COMx read-flash 0x680000 0x40000 alora_fifo.bin
   & $espPython $espTool --chip esp32s3 --port COMx read-flash 0x7F0000 0x10000 coredump.bin
   python -c "from pathlib import Path; files = {'alora_nvs.bin': 0x5000, 'nvs.bin': 0x5000, 'alora_fifo.bin': 0x40000, 'coredump.bin': 0x10000}; raise SystemExit(any(Path(name).read_bytes() != bytes([255]) * size for name, size in files.items()))"
   ```

   仅当四个文件长度均符合预期且每字节均为 `0xFF` 时，最后一个命令才通过。保留检查结果并删除回读文件。
   若目标使用其他布局，对额外的数据区域按该目标的分区表核对。
4. 当在用代次不再使用该板卡的镜像时，从离线主机删除这些镜像。

## 硬件安全功能

ESP32-S3 支持 Secure Boot、闪存加密、NVS 加密、禁用 JTAG 和安全下载模式，本构建均未启用
（[平台表](../en/THREAT_MODEL.md#esp32-s3-platform-security)）。每项都会烧写 eFuse，且不可撤销。项目负责人
已决定研究阶段任何板卡都不启用这些功能（ADR-074）。应改为把板卡放在无法接触 USB 的外壳中，并在板卡退役时擦除
整片闪存。

## 实板验收

每项检查都要保存日志。在此之前，对应要求在硬件上保持 NOT VERIFIED。

1. 每块板卡报告预期的 `schedule_version`、`generation`、`session` 和 `session_floor`（见上表）。
2. 复位网关三次：`session` 每次加一，客户端随之跟进。复位一个客户端：其 `session_floor` 不变。
3. 用第二台射频设备录制一个信标，并在 1 s 和 6 s 后重放：客户端记录 `V3_DROP`，且不在重放时刻发送 Request。
4. 八个客户端运行 24 h，记录每个客户端 `SECURITY_TIMING` 中 `rx_us_max` 的最大值，须低于 300 ms 的验签预算。
5. 尝试安装旧代次的镜像，以及重新登记已撤销客户端的镜像：安装工具应拒绝两者。
6. 退役一块板卡并保存回读检查结果。
