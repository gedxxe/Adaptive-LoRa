# 运行

[首页](../../README.zh-CN.md) · [安装与现场测试](BENCH_RUNBOOK.md) · [协议](SCHEDULED_LINK.md) · [威胁模型](THREAT_MODEL.md) · [English](../en/OPERATIONS.md)

在此查找状态字段、板卡恢复步骤和应用接口。适用于固件 `0.4.0-alpha.1`、空口 v11、调度版本 8，英文页为准。
主机测试在 PC 上运行编译后的固件，射频由模拟器提供。板卡行为和栈用量只在一对近距离板卡上检查过，
其余验收项目在实测前均为 NOT MEASURED。[板卡运行记录（英文）](../en/BUILD_MEMORY.md#iteration-104-board-runs)

| 要查什么 | 入口 |
|---|---|
| 状态和计数的含义 | [健康状态](#health)、[失效状态](#failure-states) |
| 出现故障时应检查什么 | [诊断故障](#diagnose-a-fault) |
| 故障或重启后如何恢复 | [恢复步骤](#recovery-procedures) |
| 如何换板或更换凭据 | [更换或撤销凭据](#replace-or-revoke-credentials)、[更换故障客户端](#replace-a-defective-client-board)、[恢复网关会话](#recover-a-gateway-session) |
| 如何迁移固件或退役板卡 | [迁移或回退固件](#migrate-or-roll-back-firmware)、[退役板卡](#decommission-a-board) |
| 如何提交、存储或采集记录 | [接入应用](#connect-an-application)、[交付语义](#delivery-semantics)、[采集应用记录](#collect-application-records) |
| 网络容量及验证方法 | [运行限值](#operational-limits)、[验收标准](#acceptance-criteria) |

<a name="health"></a>

## 健康状态

`status` 输出一行 `HEALTH`。`health` 命令另外输出 `DELIVERY`，有队列的板卡还输出 `QUEUE`。以下是格式示例，不是测量结果：

```text
event=HEALTH,state=OK,reset=watchdog,abnormal_streak=1,abnormal_total=1,watchdogs=1,panics=0,brownouts=0,history_writes=1,history=ok,hold_ms=0,radio=ok,radio_restarts=0,radio_restart_failures=0,stall_restarts=0,unreachable_clients=0,first_unreachable=0,beacon_missed_periods=0,beacons_unprepared=0
```

| 字段 | 含义 |
|---|---|
| `reset` | 上次复位：`power_on`、`software`、`watchdog`、`panic`、`brownout` 或 `other` |
| `abnormal_streak`、`abnormal_total` | 自上次 10 min 稳定运行以来的异常复位次数，以及总数 |
| `history_writes`、`history` | 复位记录的写入次数及最近的错误 |
| `radio`、`radio_restarts`、`stall_restarts` | `ok`、`recovering` 或 `degraded`，以及射频重启次数 |
| `unreachable_clients`、`first_unreachable` | 网关：沉默的客户端数量及其中最小的 ID |
| `beacon_missed_periods` | 客户端：距上次经验证的 Beacon 的整帧数，每帧 7.5 s。1 % 限制下不超过 18 属正常。 |
| `beacons_unprepared` | 网关：到发射时刻仍未准备好的 Beacon 数。连续发生时，第一个另记录一行 `V11_BEACON_TX`，`result=prepare_late`。 |
| `result=table_refused` | `V11_BEACON_TX`：网关生成了 Beacon 无法携带的时隙表，并在不用名单的情况下重新生成一次。正常情况下不应出现（ERR-265）：请保留日志并报告。 |
| `auth_drops` | 认证失败的报文，或启动号低于该客户端先前启动号的报文 |
| `lower_boots`、`V11_LOWER_BOOT` | 网关：认证有效但启动号较低的报文，也计入 `auth_drops`。日志行的 `source_id` 指出客户端。见[两块板使用同一客户端镜像](#two-boards-with-one-client-image) |
| `frame_duplicates`、`record_duplicates` | 同一帧内的重复，以及网关已计数记录的重复 |
| `ack_frame`、`ack_slots`、`ack_echoes` | 上一个 Beacon 所确认跨度的第一帧、该跨度的表内时隙数、启动后获得确认的客户端数 |
| `worst_sink_us` | 网关接收回调的最长耗时 |
| `rejected_full`、`evicted`、`oldest_age_ms` | `QUEUE`：因队列满而拒绝的样本、按溢出规则删除的样本，以及最老样本的等待时间 |
| `held`、`held_delivered` | `QUEUE`：被拒后保留在 RAM 中等待后续时隙的样本，以及为它们收到的 ACK，样本已被更新的样本取代后收到的也计入。二者不计入 `submitted` 和 `delivered`。 |
| `sector`、`skipped` | `DELIVERY_SECTOR`：队列无法写入或读回 `alora_fifo` 的该扇区，将使用下一个扇区；并给出自启动以来的失败次数。遇到该扇区的调用返回 `STORE_FAILED`，请再次提交。每次重启后都出现同一扇区，说明它已磨损或损坏：请计划更换该板。 |
| `sampled_ms`、`lost` | `SAMPLE_LOST`：内置采样器在下一个样本到期前未能存储该样本。给出该样本的采样时间（自启动起）和自启动以来丢失的样本数 |

<a name="two-boards-with-one-client-image"></a>
### 两块板使用同一客户端镜像

每个客户端镜像只属于一块板。第二块板安装同一镜像后，两块板在相同时隙发送。网关接受较高的启动号，丢弃较低的，
计入 `lower_boots` 并记录 `V11_LOWER_BOOT`，`hint=possible_twin`。闪存被擦除过的客户端也会产生同样的迹象，直到网关重新启动。

客户端无法发现这种情况。确认只指明时隙，不指明板卡，因此客户端可能把网关从未收到的样本计为 `delivered`。
如果网关只解出启动号较高的那块板，就不会出现日志行。因此 `lower_boots=0` 不能证明没有第二块板。

只保留一块使用该 `node_id` 的板卡，关闭其余板卡，并为另一块板安装它自己的客户端镜像。
第二块板启动之后，该客户端的样本不计入结果。

<a name="failure-states"></a>

### 失效状态

`state` 显示最严重的状况。

| 状态 | 含义 | 何时结束 |
|---|---|---|
| `PROVISIONING` | 角色、凭据或区域射频配置缺失或被拒绝。射频关闭。 | 安装有效记录并重启 |
| `RESTART_HOLD` | 连续第三次或更多次异常复位。推迟射频启动，控制台可用。 | 30 s 后，每多一次复位加倍，最长 15 min |
| `RADIO_DEGRADED` | 三次射频重启后仍没有稳定工作满一分钟，重启成功也计入。之后两次尝试至少相隔 300 s。 | 射频正常工作 60 s；若因发射故障重启，还须完成一次发射 |
| `RADIO_RECOVERING` | 射频已重启或尚未启动 | 同 `RADIO_DEGRADED`。发射故障后没有数据可发的板卡保持此状态。 |
| `LINK_LOST` | 客户端超过其掉线阈值，或网关把所有客户端标为不可达 | 收到经验证的 Beacon。网关侧：在表内时隙或 SF9 开放时隙收到 DATA |
| `PEERS_UNREACHABLE` | 至少一个客户端未在其表内时隙应答。其他客户端正常服务。收不到 Beacon 的客户端即使其记录经救援时隙到达，仍保持此状态（ADR-125）。 | 该客户端在表内时隙或 SF9 开放时隙发送有效 DATA |
| `OK` | 以上均不成立 | |

在 1 % 限制下，237 B 的满长 Beacon 需要相隔 18 帧（135 s）。例如，观察到的间隔为 67.5 s 时，`LINK_LOST` 阈值为 202.5 s。
阈值为观察到的 Beacon 间隔的三倍，但不低于 60 s，也不低于客户端最近收到的跨度长度的三倍，从最近一个验证通过的 Beacon 到达时起算。阈值结束时应到的 Beacon 另有 1.43 至 1.50 s 的接收时间，因此无线电重启不会切断它（ERR-270）。阈值为 $`T`$ 时，这段时间为 80 ms + $`T`$ 的 100 ppm + 3 × 60 ms + 1.168384 s。经过的时间超过两者之和时，状态才改变。
观察到的间隔以该射频配置下满长 Beacon 的间隔为上限。在客户端尚无连续时间基准前，直接采用此间隔。1 % 时，最近的跨度不超过 18 帧则阈值最长 405 s，最长跨度 32 帧之后为 720 s。加上最后一个 Beacon 的接收时间，分别为 406.469 s 和 721.500 s。
[Beacon 节拍](RF_PROFILES.md#beacon-pacing)

网关复位后空口时间账户从空开始。1 % 时，满长 Beacon 及看门狗预留约需累积 347 s。诊断前先查网关的 `airtime_wait`。
网关把所有客户端标为不可达时会重启射频：若客户端在最近一次 DATA 之后预告的样本已逾期 480 s，则重启，否则在 4,200 s 没有 DATA 之后重启。此后每 600 s 重复一次，直到再次收到客户端。会话、时隙安排和网关已知的客户端状态继续有效。客户端很少上报时，网关在两次上报之间可能显示 `LINK_LOST`。
客户端达到阈值时重启射频一次，之后沉默每持续 600 s 再重启一次，因为接收机也可能在网关关闭期间停止工作。两种角色的这些重启都计入 `stall_restarts`。除非客户端拒绝了同一会话中签名有效、但不符合时间基准的更新 Beacon，否则会话和时间基准继续有效。客户端已接受过的 Beacon 不会触发这一变化。客户端错过的 Beacon 若被迟到重放，则会触发（ADR-117）。

<a name="diagnose-a-fault"></a>

## 诊断故障

### 板卡停留在配置模式

发送 `status`。`mode=PROVISIONING` 时，查看 `CONFIG` 中的 `validity`。`RF_PROFILE` 显示与 `validity` 相同的原因。
迭代 100 之前的镜像在此处对所有原因都显示 `rf_profile_missing`。`nvs_missing_or_unreadable` 对新板属于正常：安装它的镜像。
`validity` 为 `rf_profile_missing` 且 `stored_schema=1` 或 `2` 时，需要[区域射频配置](#add-a-regional-rf-profile-to-an-older-record)。
`security_missing` 或 `security_invalid_record` 时，需要该板自己的镜像。
`delivery_store_unavailable` 表示存有旧凭据的样本、读取出错或存储已损坏。先不要擦除：
见[样本存储无法打开时](#if-the-sample-store-does-not-open)。

### 认证失败或应用拒收计数增加

发送 `health`。`auth_drops` 增长：比较两块板的 ID 和 `generation`。[更换客户端板卡](#replace-a-defective-client-board)后，在网关上按 RESET。`app_refused` 增长：网关应用拒绝样本。
统计缺失的日志行前先查 `log_dropped`。

### 客户端报告 `LINK_LOST`

客户端处于 `LINK_LOST`：先检查网关，再检查天线和距离。网关也显示 `LINK_LOST` 时，检查其天线和 `radio`。

### 队列已满或新样本替换旧样本

`rejected_full` 增长，或使用 `delivery off` 时 `superseded` 增长：客户端产生的样本多于其时隙所能承载，或链路中断。

### 应用回调耗时过长

`worst_sink_us` 接近 10,000：应用阻塞了射频循环。把存储工作[移出回调](#connect-an-application)。

### 更换网关后客户端持续沉默

更换网关后客户端仍沉默：比较 `SECURE_PROFILE` 中网关的 `session` 和客户端的 `session_floor`。`session` 较低时，
需要[恢复会话](#recover-a-gateway-session)。`V11_SESSION` 的 `result=unavailable` 表示网关无法启动会话，并保持静默。先按一次 RESET，短暂的读取故障会就此消失；若该行再次出现，则恢复会话。
客户端上的 `result=boot_unavailable` 表示它未能保存启动号，因此不发送。客户端显示 `floor_saved=0` 或 `session_floor` 变小，表示它未能保存该会话号。
客户端仍能工作，但复位后可能再次接受旧 Beacon。它每 600 s 重试一次，并记录 `FLOOR_SAVE`，结果为 `saved` 或 `failed`。若 `floor_saved=0` 持续超过 20 分钟，或该值变小，则停止测量，按标签确认客户端板卡或只连接该板，确认端口并关闭串口监视器。
先运行[样本存储无法打开时](#if-the-sample-store-does-not-open)第 2 步的前两条命令，确认分区表完全匹配，再备份含密钥的 `alora_nvs`。
遇到第一条失败的命令即停止。
`esppython -m esptool --chip esp32s3 --port COMx read-flash 0x670000 0x5000 PRIVATE_DIRECTORY/alora-nvs.bin`。
重新安装凭据不能查出存储故障。对客户端按 RESET，等待一条 `V11_ACK` 显示
`result=accepted`，再按一次 RESET，然后将启动 `SECURE_PROFILE` 中的 `session_floor` 与网关的 `session` 比较。
只有两者相等才继续。故障再次出现时，更换该板。

### 屏幕长时间显示 `SESS HOLD`

屏幕长时间显示 `SESS HOLD`：客户端在发送，但没有 Beacon 确认其启动。比较 `generation`，并在网关上查找该客户端的
`V11_DATA_RX` 行（看 `source_id`）。没有有效 DATA 的表内时隙显示为 `V11_SLOT`。会话过旧或时间不对的 Beacon 会被忽略，不产生日志。


<a name="recovery-procedures"></a>

## 恢复步骤

| 情况 | 固件 | 运维人员 |
|---|---|---|
| 看门狗、异常或欠压复位 | 计数。连续第三次起射频等待。 | 根据 `reset` 查找原因。`brownout` 时在发射状态下检查电缆和电源。 |
| 运行中射频故障，或连续两次发送失败 | 3 s 后重启，之后在上次尝试结束 1 s 和 4 s 后重启。三次尝试之间若未连续正常工作 60 s，或发射故障后未完成一次发射，则显示 `degraded`，故障持续时两次探测至少相隔 300 s。 | 检查电源和模块。`reboot` 重新开始。 |
| 启动时射频无应答 | 按相同的时间重启和探测。每次尝试期间暂停看门狗。 | 同上 |
| `RADIO_INIT` 或 `RADIO_RESTART` 显示 `result=failed`，代码为 -705 | 芯片的 BUSY 保持高电平过久。本次尝试会自行结束（模型中最多约 6 s），之后按相同的时间继续（ERR-269）。 | 同上。若持续出现，请短暂断电。 |
| 网关关闭 | 客户端保留队列。已确认的客户端可在[规定的限制](#limits-that-remain)内使用[预留开放时隙和救援时隙](SCHEDULED_LINK.md#open-slots)。 | 恢复网关。最新样本与较旧的样本轮流送达，每个时隙一个。 |
| 客户端沉默 | 获得的时隙越来越少，另可使用其他客户端不需要的位置。每三个中有一个使用 SF10。 | 现场检查，或用[新代次](#replace-or-revoke-credentials)移除 |
| 复位记录 | 一份损坏：使用另一份。两份都丢失，例如擦除默认 `nvs` 后：重新计数。 | 无。角色和凭据在 `alora_nvs` 中。 |

每次复位也清除空口时间记录。有占空比限制时，板卡启动时没有积累的发射时间，须等待其增长到足够。
`ID_920_923` 下载荷为 32 B 时，客户端在 SF7 下 233 s 后、SF10 下 311 s 后可以发送，网关约 5 至 6 min 后发送第一个 Beacon（ANALYTICAL）。
不要为了加快而复位正在等待的板卡。[空口时间核算](RF_PROFILES.md#airtime-accounting)

<a name="replace-or-revoke-credentials"></a>

## 更换或撤销凭据

板卡丢失或被盗、移除客户端，或更改频率、发射功率、载荷上限或区域射频配置时，执行此步骤。这四个值属于凭据的一部分，
因此每块板都需要新镜像。

镜像会替换整个 `alora_nvs` 分区，包括网关的会话号和客户端的 `session_floor`。`alora_fifo` 中的队列会保留，
而旧凭据的样本会使客户端停止，因此必须在更换前发完。[交付模式](CONFIGURATION.md#delivery-mode)

1. 在网络仍运行时清空队列。向每个客户端发送 `delivery off`，保持监视器打开，直到 `DELIVERY_CHANGE` 显示 `result=saved` 或 `result=unchanged`（原来已是 `off`）。
   若需切换模式，客户端不再接收新样本，发完已存样本后重启。有占空比限制时可能需要许多分钟，Beacon 或 DATA 丢失时更久。
   `workload=application` 时，先停止样本来源。重启后客户端在 RAM 中保留一个样本，断电时该样本丢失。
2. 向每块板发送 `status`。记下网关的 `session` 和每个客户端的 `session_floor`。命令中的 `SESSION_FLOOR` 为其中最大值加 10，
   因为网关每次复位使 `session` 加一。工具接受 0 至 4294967294。相加后超出范围，或某个值远大于至今的复位次数时，
   停止并先查明原因：本步骤不能修复已用尽的计数。然后关闭网关。
3. 编辑部署配置文件。要移除客户端，把其 ID 加入 `revoke`，例如 `[3]`。它不能再发送，但其位置仍偶尔占用一个时隙。
4. 以当前代次为基础生成新代次，以保留以前的撤销。其目录须保密并加密保存。

   ```sh
   python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile PROFILE.json --previous PRIVATE_OLD_DIRECTORY --gateway-session-floor SESSION_FLOOR
   ```

5. 更改任何客户端之前，先检查新的数值。只连接网关，运行以下命令（不写入），然后断开网关。`esppython` 是
   [闪存工具的 Python](BENCH_RUNBOOK.md#first-build)。使用轮换模式镜像时，
   此处和第 6 步都加 `--build-dir .pio/build/heltec_rotation`。

   ```sh
   esppython tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/gateway-1.bin --replace
   ```

   必须输出 `Checks passed`。如果提示镜像会降低已安装的会话顺序，用更大的 `SESSION_FLOOR` 在新目录中重复第 4 步。
6. 为每块板安装自己的镜像，先客户端，最后网关。一次只连接一块板，每次重新确认端口。两条命令逐条运行，
   只有第一条输出 `Checks passed` 后才运行第二条。出现 `Installed into alora_nvs`，或第一条命令说明所选镜像已在其中后，才处理下一块板。
   已完成的客户端在第 7 步之前不要通电：通电后它会存入新样本，再换一个代次时这些样本就无法发送。
   任何一步失败时，保持网关关闭，并按下文处理。

   ```sh
   esppython tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/client-2.bin --replace
   esppython tools/install_secure_nvs.py --port COMx --image PRIVATE_NEW_DIRECTORY/client-2.bin --replace --apply
   ```

7. 先重启客户端，再重启网关。执行[状态检查](#check-every-board)，并确认每个客户端有一个样本被接收。
   每块板启动时记录交付都是开启的。客户端原先使用 `delivery off` 时，在各客户端上重新设置。

**安装中途停止。** 排除原因，用同一个 `PRIVATE_NEW_DIRECTORY` 继续。已完成的板卡会回答镜像已在 `alora_nvs` 中。
只有某块板始终拒绝该代次时，例如网关因会话顺序拒绝，才需要另一个代次。
此时用更大的 `SESSION_FLOOR` 重复第 4 至第 7 步。`--previous` 应使用任一板卡上已安装的最新代次，而不是旧代次：板卡拒绝并非其自身代次后代的代次。
仍为旧代次的板卡也能接受它。

**只有一块板报告 `security_profile_mismatch`。** 如果有人在控制台改过它的设置，把 `frequency-khz`、`tx-power-dbm`、
`payload-bytes` 和 `rf-profile` 改回该代次的值，再发送 `config save` 和 `reboot`。板卡保留会话号和样本。
否则用 `--replace` 安装它在同一代次中的镜像。对于客户端，随后在网关上按 RESET：该客户端的启动号从新的随机值开始，而运行中的网关拒绝比之前更小的启动号。
板上保存的会话号大于镜像中的数值时，安装工具会拒绝。客户端镜像中为 0，网关镜像中为其 `SESSION_FLOOR`。
因此，确认过会话的客户端和启动过会话的网关都会被拒绝，此时整个网络需要新代次。

<a name="replace-a-defective-client-board"></a>

### 更换有故障的客户端板卡

此步骤保留当前代次。仅当旧板仍在手中且不再通电使用时才可执行。旧板丢失或被盗时，应生成[新代次](#replace-or-revoke-credentials)。

1. 关闭旧板。其队列中的样本不会转移到新板。
2. 在新板上[烧录固件](BENCH_RUNBOOK.md#flash-the-firmware)，并安装当前代次中同一客户端 ID 的镜像。
   安装工具会拒绝，因为该镜像属于旧板。在两条命令中都加上 `--allow-second-board`。
3. 在网关上按 RESET。新板的启动号从随机值开始。若它小于旧板的启动号，运行中的网关会拒绝新板的所有 DATA，`auth_drops` 随之增长。
   只有新的网关会话才能结束这种状态。有占空比限制时，按 1 % 计算，所有客户端都要等待[约 5 至 6 分钟](#recovery-procedures)才有第一个 Beacon。
4. 确认新板有一个样本被接收：`V11_ACK` 显示 `result=accepted`。

<a name="installer-refusals"></a>

### 安装工具的拒绝

安装工具拒绝以下情况：镜像与 `generation.json` 不符，代次并非板上代次的后代，会话号更低，网关镜像重新登记已撤销的客户端，镜像已安装在另一块板上。
下列选项可跳过检查。在测试记录中写明原因。

| 选项 | 用途 |
|---|---|
| `--allow-identity-change` | 更改板卡的角色、网络或 ID |
| `--allow-unrelated` | 安装没有共同祖先的代次 |
| `--allow-reinstate` | 重新登记已撤销的客户端。生成工具需要 `--reinstate ID` 和 `--previous`。 |
| `--allow-second-board` | 安装 `installed-boards.json` 中登记给另一块板的镜像。仅限那块板已擦除或停用时。 |
| `--legacy-image` | 安装清单出现之前生成的镜像 |

<a name="if-the-installer-reports-ambiguous-data"></a>

### 安装工具报告数据无法确定时

信息为 `alora_nvs contains ambiguous data`、`an NVS live entry has an invalid header` 或
`the session record could not be read safely`。以上选项均不适用。常见原因是 `--apply` 被中断：`alora_nvs` 中只有新镜像的一部分，完整镜像仍在私有目录中。
若安装曾中断，按标签确认目标板卡或只连接该板，确认端口并关闭串口监视器。在该端口对同一镜像再运行一次检查。
只有芯片、分区表和固件的检查均通过后又出现同样的数据错误，才继续。在该端口备份并擦除 `alora_nvs`，再重新执行检查和安装。
从备份起逐行运行，遇到第一条失败的命令即停止。

```sh
esppython -m esptool --chip esp32s3 --port COMx --after no-reset read-flash 0x670000 0x5000 PRIVATE_DIRECTORY/alora-nvs.bin
esppython -m esptool --chip esp32s3 --port COMx --after no-reset erase-region 0x670000 0x5000
```

只使用安装被中断的那个镜像。分区为空时安装工具无法比较，因此也会接受旧代次或更低的会话号。
没有发生过安装中断，或同样信息再次出现时，保持板卡原样并检查副本。
对于使用中的网关，这表示其存储已丢失：[恢复其会话](#recover-a-gateway-session)。

<a name="if-the-sample-store-does-not-open"></a>

### 样本存储无法打开时

`delivery_store_unavailable` 对应多种原因：旧凭据的样本、闪存读取出错，或 `alora_fifo` 中的数据损坏或来自其他固件。
串口日志不说明是哪一种。旧凭据的空队列不会引起它，也不需要擦除。
从未作为本固件客户端工作过的板卡没有需要保存的样本：直接执行第 4 步。

1. 停止测量。记下 `CONFIG` 中的 `role` 和 `node_id`，以及 `SECURE_PROFILE` 中的 `generation`，并与该板以前的代次比较。
2. 关闭串口监视器，只连接已确认身份的板卡，并确认端口。使用已验证的安全固件构建生成的本地分区镜像。
   [分区表](../../partitions.csv)中 `alora_fifo` 位于 `0x680000`，大小为 `0x40000`。
   先读取板上的分区表并确认完全匹配，再将队列读取两次到私有目录。副本包含未加密的载荷。
   逐行运行，遇到第一个失败即停止。两次读取之间板卡留在引导加载器中。
   [Espressif 重置选项](https://docs.espressif.com/projects/esptool/en/latest/esp32s3/esptool/advanced-options.html#reset-after-operation-after)

   ```sh
   esppython -m esptool --chip esp32s3 --port COMx --after no-reset read-flash 0x8000 0xc00 PRIVATE_DIRECTORY/partitions-read.bin
   python -c "from pathlib import Path; import sys; a,b=(Path(p).read_bytes() for p in sys.argv[1:]); print('Partition table matches') if len(a) == 0xc00 and a == b else sys.exit('STOP: partition table differs')" PRIVATE_DIRECTORY/partitions-read.bin .pio/build/heltec_wifi_lora_32_V3_secure/partitions.bin
   esppython -m esptool --chip esp32s3 --port COMx --after no-reset read-flash 0x680000 0x40000 PRIVATE_DIRECTORY/queue-1.bin
   esppython -m esptool --chip esp32s3 --port COMx --after no-reset read-flash 0x680000 0x40000 PRIVATE_DIRECTORY/queue-2.bin
   python -c "from pathlib import Path; import sys; a,b=(Path(p).read_bytes() for p in sys.argv[1:]); print('Both copies are equal') if len(a) == 0x40000 and a == b else sys.exit('STOP: the copies differ')" PRIVATE_DIRECTORY/queue-1.bin PRIVATE_DIRECTORY/queue-2.bin
   ```

   只有出现 `Partition table matches` 和 `Both copies are equal` 后才继续。
   某一行输出 `STOP` 或错误时，保留板卡和文件供检查。
3. 有人需要这些样本时，查看网关的代次。
   - 网关仍为样本所属的代次：重新安装该客户端在该代次中的镜像。因为这是回退，需要 `--replace --allow-unrelated`，
     并在测试记录中写明，然后按 RESET。客户端随后发送其样本。按[更换凭据](#replace-or-revoke-credentials)的第 1 步清空队列，
     再重新安装新镜像。使用旧镜像仍出现同样原因时，说明存储已损坏。
   - 网关已有新凭据：这些样本无法发送。安装工具会因会话顺序拒绝网关的旧镜像。保留原始副本。本仓库没有工具能从中读取样本。
4. 擦除会永久删除板上的样本。只有数据负责人决定放弃这些样本后才执行，并把该决定写入测试记录。
   确认仍连接同一块板。断开过板卡或跳过了第 2 步时，先执行第 2 步的分区表比较。逐行运行，遇到第一个失败即停止。

   ```sh
   esppython -m esptool --chip esp32s3 --port COMx --after no-reset erase-region 0x680000 0x40000
   esppython -m esptool --chip esp32s3 --port COMx --after no-reset read-flash 0x680000 0x40000 PRIVATE_DIRECTORY/erased.bin
   python -c "from pathlib import Path; import sys; print('Region is empty') if Path(sys.argv[1]).read_bytes() == bytes([255]) * 0x40000 else sys.exit('STOP: region is not empty')" PRIVATE_DIRECTORY/erased.bin
   ```

   出现 `Region is empty` 后按 RESET。同样原因再次出现时，更换该板。

<a name="recover-a-gateway-session"></a>

## 恢复网关会话

网关把会话号保存在 `alora_nvs` 中。每个客户端保存其确认过的最大会话号，并拒绝更小的值。上传固件会保留两者。
网关存储丢失或更换网关时，读取每个在用客户端的 `session_floor`；旧网关仍能应答时，还读取其 `session`。最大值为 `N`。
`N` 等于 4294967295 时停止，因为计数已用尽。

**保留代次**：条件是其他人不可能得到密钥，且被更换的网关永久关闭。客户端无需更改，并保留其样本。

1. 安装工具对该网关报告数据无法确定时，按上文[确认板卡、检查、备份并擦除](#if-the-installer-reports-ambiguous-data)。
2. 安装客户端所用代次的网关镜像。其会话从 `generation.json` 中的 `gateway_session_floor` 加 1 重新开始，客户端起初会拒绝。
3. 按 RESET，等待 `V11_SESSION` 显示 `result=started`，重复到其 `session` 大于 `N`。每次启动加一。
   会话号会重复，但密钥不会重复。[威胁模型（英文）](../en/THREAT_MODEL.md#cryptographic-design)

**生成新代次**：网关丢失或被盗，或 `N` 太大而无法靠复位达到时使用。

1. 若安装工具无法读取该网关的会话记录，先完成[备份并擦除步骤](#if-the-installer-reports-ambiguous-data)。在此之前它拒绝所有镜像。
2. 会话下限取 `N`，继续使用旧网关时取 `N` 加 10。确认该值不超过 4294967294 后，从第 3 步起按
   [更换或撤销凭据](#replace-or-revoke-credentials)操作，将所选值传给 `--gateway-session-floor`。
3. 客户端队列中等待的样本已无法发送。有这种样本的客户端显示 `delivery_store_unavailable`：
   见[样本存储无法打开时](#if-the-sample-store-does-not-open)。空队列不需要擦除。
4. 确认网关的 `session` 大于 `N`。

<a name="migrate-or-roll-back-firmware"></a>

## 迁移或回退固件

网络中的所有板卡须使用相同的版本和调度版本。更改前停止网络。空口 v7、v8、v9、v10 和 v11 互不兼容，
因此重新启动网络前，先把网关和客户端的所有板卡都烧录完，并在所有板卡上使用同一调度模式（[原因](CONFIGURATION.md#build-options)）。空口 v7 至 v10 的凭据以及 NVS 中的记录仍然有效。
不同空口版本的镜像可能显示相同的版本 `0.4.0-alpha.1`，因此须比较 `STATUS` 中的 `protocol`。

旧固件以另一种方式核算空口时间。有占空比限制时，在旧固件最后一次发射与本固件首次启动之间，须让射频关闭一个窗口，仅一次，
`ID_920_923` 下为 1 h。[空口时间核算](RF_PROFILES.md#airtime-accounting)

**更新。** `0.3.0` 之前配置的板卡先备份旧数据再上传，并[迁移受支持的旧版空口 v7 记录](BENCH_RUNBOOK.md#migrate-a-board-provisioned-before-030)。
其他每块板记录提交号和镜像哈希，然后[上传](BENCH_RUNBOOK.md#flash-the-firmware)。上传保留 `alora_nvs`。
确认每个客户端有一个样本被接收。

**清除旧的核心转储。** 旧固件可能把栈内容写入闪存。按标签确认板卡或只连接该板，确认端口并关闭串口监视器。
只有在安全固件成功上传并通过验证，或按[样本存储无法打开时](#if-the-sample-store-does-not-open)第 2 步的前两条命令确认板上分区表完全匹配后，
才在同一板卡和端口上擦除该区域一次。逐行运行，遇到第一条失败的命令即停止。

```sh
esppython -m esptool --chip esp32s3 --port COMx erase-region 0x7F0000 0x10000
esppython -m esptool --chip esp32s3 --port COMx read-flash 0x7F0000 0x10000 PRIVATE_DIRECTORY/coredump.bin
python -c "from pathlib import Path; import sys; print('Region is empty') if Path(sys.argv[1]).read_bytes() == bytes([255]) * 0x10000 else sys.exit('STOP: region is not empty')" PRIVATE_DIRECTORY/coredump.bin
```

必须输出 `Region is empty`。之后删除该文件。

**回退。** 保存采集数据。先发完所有已存记录，再把两种角色切换到旧镜像支持的[交付模式](CONFIGURATION.md#delivery-mode)。
旧镜像必须支持角色 schema 3、`AL08` 凭据和相同的分区表。否则擦除板卡，用该提交的工具重新配置，并只在隔离的台架上使用：
旧镜像不执行空口时间限制。不要恢复旧的闪存副本，它会带回已撤销的密钥和旧会话号。

<a name="add-a-regional-rf-profile-to-an-older-record"></a>

## 为旧记录添加区域射频配置

schema 1 或 2 的角色记录没有区域射频配置。板卡显示 `rf_profile_missing`、`scope=needs_rf_profile` 和 `tx_allowed=0`。
整个网络应生成新代次。单块板可用控制台：

```text
config set rf-profile ID_920_923
config set antenna-gain-dbi 3.0
config set feeder-loss-db 0.0
config set band-filter none
config show
config save
reboot
```

需要更改时，在保存前设置 `frequency-khz` 和 `tx-power-dbm`。只有装有滤波器时才用 `band-filter fitted`。
等到 `CONFIG_SAVED` 显示 `result=verified_reboot_required` 后再发送 `reboot`。

<a name="check-every-board"></a>

## 逐板检查

| 字段 | 预期 |
|---|---|
| `STATUS` `protocol` | 每块板均为 `11` |
| `SECURE_PROFILE` `schedule_version` | 每块板均为 `8` |
| `SECURE_PROFILE` `generation` | `generation.json` 中 `generation` 的前八位十六进制数 |
| `SECURE_PROFILE` `profile_binding` | `bound`。较旧的 `AL07` 格式显示 `legacy`。 |
| `SECURE_PROFILE` `session`、`session_floor` | 网关值每次启动加一。客户端值随之更新，`floor_saved=1` 时复位后保留。 |
| `RF_PROFILE` | 现场的区域配置，`tx_allowed=1` |

板卡应放在无法接触 USB 口的外壳中。Secure Boot 和闪存加密均未开启，能接触该端口的人可以读出密钥（ADR-074）。
[残余风险（英文）](../en/THREAT_MODEL.md#residual-risks)

试点前，用同一提交构建全部板卡，记录镜像哈希，并检查[依赖版本](../../SECURITY.md#dependency-security-inventory)的已知漏洞。
尽可能在网关首次会话前安装客户端。
发现安全漏洞时，按[安全政策（英文）](../../SECURITY.md#report-a-vulnerability)私下报告，不要在 issue 中公开细节。

<a name="decommission-a-board"></a>

## 退役板卡

1. 生成撤销该板的新代次，除非整个网络停用。没有在用代次需要其镜像时，删除该镜像。
2. 只连接这块板，并确认没有人需要其队列中的样本。擦除整个闪存，此操作不可撤销：
   `pio run -e heltec_wifi_lora_32_V3_secure -t erase --upload-port COMx`。
3. 在私有目录中回读四个数据区并检查。

   ```sh
   esppython -m esptool --chip esp32s3 --port COMx read-flash 0x670000 0x5000 alora_nvs.bin
   esppython -m esptool --chip esp32s3 --port COMx read-flash 0x9000 0x5000 nvs.bin
   esppython -m esptool --chip esp32s3 --port COMx read-flash 0x680000 0x40000 alora_fifo.bin
   esppython -m esptool --chip esp32s3 --port COMx read-flash 0x7F0000 0x10000 coredump.bin
   python -c "from pathlib import Path; files = {'alora_nvs.bin': 0x5000, 'nvs.bin': 0x5000, 'alora_fifo.bin': 0x40000, 'coredump.bin': 0x10000}; print('All four regions are empty') if all(Path(name).read_bytes() == bytes([255]) * size for name, size in files.items()) else exit('STOP: a region is not empty')"
   ```

   必须输出 `All four regions are empty`。保存结果并删除文件。

<a name="delivery-semantics"></a>

## 交付语义

| 阶段 | 含义 | `DELIVERY` 中的计数 |
|---|---|---|
| 收到 | 网关射频收到报文 | `rx_packets` |
| 已认证 | 报文的密钥、时隙、帧和会话与客户端相符 | `authenticated` |
| 已接收 | 网关应用取走样本。 | `app_accepted` |
| 已保存 | 网关应用已写入持久存储 | `app_persisted`，仅网关 |

ACK 指示客户端移除记录，可对应应用接收、确认重复记录或永久拒收。网关只把最后一种，即 `DISCARDED`，计入 `app_discarded`。
若要求 ACK 表示记录已持久保存，写入完成后才返回 `PERSISTED`，只对已经保存的记录返回 `DUPLICATE`，其他情况返回 `REFUSED`。
只有应用决定放弃该记录时才返回 `DISCARDED`。[各结果及其 ACK 位](SCHEDULED_LINK.md#delivery-semantics)

<a name="connect-an-application"></a>

## 接入应用

1. 固定 Adaptive-LoRa 的提交，沿用其编译标志、依赖版本和分区表。客户端用 `workload=application` 配置。
2. 数据采集放在协议之外。定义字节格式，包括版本、单位、字节序、采样时间和永不重复的测量标识。记录头占用载荷上限中的 6 B。
3. 在固件循环中调用 `submitPayload`，并处理每种 `SubmitResult`。闪存中的客户端队列可存八条记录。确定队列满时如何处理新样本。
4. 告诉链路下一个样本何时就绪：用微秒时间调用 `setNextSampleAt`。网关据此安排时隙。不调用时，网关学习该客户端的上报速率。
5. 在 setup 之前为网关挂接 `RecordSink`。默认固件只记录元数据，不保存样本。用网络、客户端 ID 和测量标识识别重复样本，
   因为 16 位记录序号在 65,536 个值后重复。客户端先发送最新的记录，再发较旧的记录，因此记录可能不按顺序到达。按自己的采样时间或测量标识排序。
6. 先在 PC 上测试：队列满、写入后 ACK 丢失、存储不可用、单侧和双侧重启。在板上测量回调时间，因为它在射频时隙内运行。
7. 写入对回调来说太慢时，把样本复制到有上限的缓冲区并返回 `REFUSED`，在回调之外写入。客户端再次提供相同测量标识时，
   只有写入已完成才返回 `DUPLICATE`。网关把这次重发视为下一帧到期，并把该记录在 `app_accepted` 和 `app_persisted` 中各计一次。因此每条记录至少占用两个时隙。写入结果不确定时，先检查存储。

[接口和返回值](SCHEDULED_LINK.md#integration)

<a name="collect-application-records"></a>

### 采集应用记录

参考输出为每条记录发送一行 `ALORA1` 文本，使用独立的应用接口，不经过串口控制台。
[行格式](SCHEDULED_LINK.md#separate-application-output)

```sh
python tools/app_ingest.py capture.stream --out received-records
```

每次使用新的输出目录和单一网关的数据流。`-` 读取标准输入。每个 `client-<id>.csv` 保存各记录的首个副本，
含启动标识和十六进制正文。遇到损坏的行，或同一记录的字节不同时，工具停止。它列出已收到记录之间的序号缺口。
它看不到第一条之前或最后一条之后的丢失，
也不能为相差 32,768 个或更多序号的记录排序。缺口不说明原因：检查客户端的 `QUEUE` 和网关的 `DELIVERY`。这些文件含有样本内容，应保密。与真实仪表或数据库的配合为 NOT MEASURED。

<a name="operational-limits"></a>

## 运行限值

| 限值 | 数值 | 来源 |
|---|---|---|
| 每个网关登记的客户端 | 128 | `kPopulationLimit` |
| 帧和跨度 | 每帧 7.5 s，自适应模式每个跨度 2 至 32 帧，轮换模式最多 16 帧 | `kFrameUs`、`kMinFrames`、`kMaxFrames` |
| 时隙 | 每个 Beacon 最多 64 个表项，每个跨度最多 128 个表内时隙，有名单时为 62 个表项和 216 个时隙。每帧最多 32 个，每个客户端在一帧内最多一个。空闲时间为 SF9 开放时隙，自适应模式下每第 3 帧有一个 SF10 救援时隙，Beacon 要求时每帧都有。[容量](SCHEDULED_LINK.md#frame-capacity) | `kMaxEntries`、`kPlainSlots`、`kMaxSlots`、`kMaxFrameSlots` |
| 每个样本的发送次数 | 客户端收到的相邻两个 Beacon 之间 1 次，前提是该尝试属于[最近 64 次](SCHEDULED_LINK.md#open-slots)。丢失的样本若仍在队列中，可在下一个 Beacon 之后重发。 | |
| 启动后获得确认的客户端 | 每个 Beacon 最多 6 个 | `kMaxEchoes` |
| 每个样本的载荷 | 由配置决定，最多 64 B，含 6 B 记录头 | 角色记录 |
| 客户端队列中的样本 | 1–8 | `kPayloadQueueDepth` |
| 重复判定窗口 | 网关 RAM 中每个客户端有四个窗口，每个窗口记录一个流中的 64 个序号。[限度](SCHEDULED_LINK.md#bounded-queue-and-duplicate-filter) | `kRecordWindow` |
| 串口日志队列 | 10,240 B，含换行符。单行正文超过 638 B 或剩余空间不足时，丢弃整行并计数。 | `kLogQueueBytes`、`kLogLineBytes` |
| 循环看门狗 | 5 s，随后复位 | `ADAPTIVE_LORA_LOOP_WATCHDOG` |
| 客户端 `LINK_LOST` | 按观察到的间隔错过三个 Beacon，且未收到经验证的 Beacon 的时间至少为 60 s 和最近一个跨度长度的三倍 | `kLinkLostBeacons`、`kLinkLostPeriods` |
| 网关报告客户端不可达 | 连续 8 个时隙无有效 DATA，且其中至少 8 个有预期样本，或该客户端已被视为沉默。网关在每个跨度结束时检查。 | `kUnreachableTurns` |

只有一个网关，没有接替它的第二个网关。网关关闭时不传递样本，每个客户端最多保留其队列中的样本。网关复位会丢失重复判定窗口、
每个客户端的 SF 和上报速率，以及应用已接收但未保存的样本。

<a name="limits-that-remain"></a>

### 仍存在的限制

| 限制 | 操作 |
|---|---|
| 上报很少的正常客户端也可能被标为不可达，此时其时隙使用 SF10 的次数多于链路所需。空口 v8 的模型从约 64 min 的上报间隔起出现这种情况。当前格式的界限未实测（NOT MEASURED）。 | 先对照配置的上报间隔，确认供电和采样正常，再判断是否为射频故障。如需使用可达性指示，请缩短上报间隔。 |
| 序号跳过约 65,500 个且网关未收到其中任何记录时，新记录可能被误判为重复。 | 长时间离线后，按应用的测量标识核对收件结果。重要样本须另存副本。发现记录缺失时，先排空旧队列，再用新的客户端流重新提交。 |
| 默认闪存队列可存八条记录。队列拒绝新样本时，内置采样器在 RAM 中保留最新的被拒样本。保留样本可在适用的时隙中重发，直至收到 ACK 或被更新的样本取代。尝试次数没有上限。最新样本与已存记录[轮流发送](SCHEDULED_LINK.md#secure-wire-v9)。每次尝试的上限按最多 16 个可用的非救援 DATA 计，没有经过时间的保证。 | 在应用中处理 `QUEUE_FULL`。在 `QUEUE` 中检查 `rejected_full`、`store_errors` 和队列深度。队列持续排满时，降低采样频率或合并读数。 |
| 已存记录的轮次会牺牲一些新鲜度。轮次使旧记录不会一直被搁置，但最新样本因此更常需要等待。队列为八条时，四个客户端、限制为 1 %、丢失 20 % 的 Beacon、周期为 5 至 60 s 时，数据年龄平均为没有轮次时的 1.237 倍，最差为 1.448 倍。21 个稳定场景中平均为 1.064 倍，最差为 1.252 倍。两者都没有达到事先设定的限值，即平均不超过 1.03 倍和 1.01 倍。多种扰动同时出现的网络中，轮次使数据明显更新鲜，为 0.415 [0.373, 0.465] 倍（`MODEL`，[ADR-126（英文）](../en/DECISIONS.md)）。空口未测量（NOT MEASURED）。 | 只需要最新值时使用容量为一条的 [`LATEST_VALUE`](SCHEDULED_LINK.md#bounded-queue-and-duplicate-filter)。新值会替换旧值，DATA 轮次不用来清理积压。[队列结果（英文）](../../logs/test/iteration-096-default-queue.md) |
| 限制为 1 % 时，中断期间排满的队列排空较慢。主机运行中，中断 10 min 后，周期 30 s、SF7 时从第 30 min 起，周期 60 s、SF9 时从第 60 min 起，队列在每个 10 min 内都会降至最多一条记录（`HOST_SM`，ADR-128）。时隙表拥挤（时隙数少于样本所需的 80 %）时，或上报周期短于客户端的一个休止间隔时，队列仍可能一直排满。已接受的记录保留在默认闪存队列中直到收到 ACK，但每条记录都会迟到。队列排空期间，在接近满载的混合网络中，上报周期较长的客户端数据可能变旧，96 个客户端、周期 60 s 和 300 s 时为 1.156 倍，在迄今最差的网络中为 1.252 倍（`MODEL`，ERR-293）。 | 若 `QUEUE` 显示队列持续数小时排满，降低采样频率；只需要最新值时使用 `LATEST_VALUE`。未包含 ERR-291 修复的网关仍须用 31 s 代替 30 s，用 61 s 代替 60 s。 |
| 队列闪存写入失败时，射频正常的客户端仍可发送新样本。连续八次写入失败后继续重试，若再次失败，内置采样器把该样本保留在 RAM 中。此后每个新样本只在允许写入时尝试一次。写入失败的样本可从 RAM 发送，未存入闪存。`STORE_FAILED` 仍计入 `QUEUE.store_failed`。一次写入成功即恢复常规重试。若连续 32,000 个样本均未被接受，序号限制会停止保留新样本。每 60 s 采样一次约需 22 天，每 10 s 一次约需 3.7 天。闪存若仍无法写入，须重启才能恢复保留（ERR-290）。 | 即使仍有新数据到达，也应检查队列的失败计数。 |
| 未收到当前 Beacon 时，已确认的客户端可在上一已知跨度结束后的非救援帧使用预留开放时隙。上一跨度须长于 2 帧，发射窗口不得晚于最近收到的 Beacon 开始后 480 s 结束。计划发射时刻距 Beacon 结束超过 480 s 且在 2,400 s 时限内时，客户端可用 SF10 救援时隙（有[时钟估计值](SCHEDULED_LINK.md#measured-clock)时最长 4 h）。尚未确认启动号的客户端可在退避结束后使用救援时隙。两类时隙中，只要客户端仍[跟踪该次尝试](SCHEDULED_LINK.md#open-slots)，两次接受的 Beacon 之间每条记录最多尝试一次。 | 丢失 Beacon 后会有停顿。样本留在队列中。 |
| 未收到 Beacon 的多个客户端按概率共享救援时隙。每个救援帧的发送概率为 1/2 至 1/16，由客户端最近接受的 Beacon 决定。之后的规则变化对此客户端无效。模型和主机射频测试中，冲突的两个报文均丢失。空口冲突行为未测量（NOT MEASURED）。 | 多个客户端同时收不到 Beacon 时，不要依赖该时隙。先恢复 Beacon。 |
| 网关重启后，仍收不到 Beacon 的客户端可按旧网格发送救援 DATA。自适应网关在首个 Beacon 的等待期和该 Beacon 公布的跨度内尝试找到旧网格。损坏的报文也可用于确定网格。若网关未听到报文，旧 DATA 仍可能与新 Beacon 或表内时隙重叠，最长 4 h。只有一两个客户端收不到 Beacon 时，第二段监听在多数测试情形中降低了发生重叠的重启比例。只有一个客户端收不到 Beacon 时，网关仍在 44.8 至 76.0 % 的重启中未听到旧报文，具体比例取决于救援时隙的间隔（ADR-124，`HOST_SM`）。 | 先查看网关日志中的首个 Beacon 及 `result=old_grid` 的 `V11_SESSION` 行，再检查哪些客户端仍收不到新 Beacon。重启或关闭这些客户端：重启后的客户端在收到 Beacon 前不发送。见[帧网格](SCHEDULED_LINK.md#frame-grid)。 |
| 使用闪存队列（默认）时，没有新 Beacon 的客户端对符合条件的记录各尝试一次，前提是该次尝试仍在跟踪中。救援时隙优先发送符合条件的保留样本。没有此类样本时，按条件选择最新记录或队首。已存记录若因长度被拒，仍保留原来的位置。发生一次这种拒绝后，客户端跳过所有超出当前载荷上限的已存记录（ERR-301）。内置采样器调用 `holdSample`。只调用 `skipSample` 的应用发完八条记录后，直到下一个 Beacon 都不发送。`delivery off` 时，它继续发送每个新样本。 | 静默数分钟后先检查网关。记录留在队列中。 |
| 0.35 % 限制下，故障或网关重启后，个别客户端可能数小时没有新记录。在该限制下，237 B 的满长 Beacon 的标称发送间隔为 60 帧（450 s），且每个最多确认 6 个客户端。在此前注入故障的主机测试中，3 h 平静阶段结束时仍静默的客户端为：64 个客户端时 128 例中 1 例，128 个客户端时 256 例中 6 例。无故障时，128 个客户端中有一个链路为 -13 dB 的客户端静默 18,338 s。1 % 限制或无限制时，平静阶段结束时没有客户端静默。 | 法规允许时使用 1 % 限制，或减少客户端。两次主机测试中，128 个客户端首次全部确认需 2.5 至 3.6 h，期间不要再次重启网关。 |
| 网关复位或重复判定窗口被重新使用后，同一记录可能交付两次（ERR-242）。负载过高时，丢失 ACK 的记录排到队尾。网关可能在它下次发送前就忘记它。 | 按应用的测量标识去重。 |

<a name="resource-analysis"></a>

## 资源分析

以下来自主机分析和编译器输出，没有板卡数值。

- SX1262 无应答时，一次射频重启最多可阻塞循环约 20 s（ERR-098，来自源码）。期间看门狗暂停。
- 网关接收回调在 DATA 时隙内运行。应用队列的其他工作每次循环最多处理八条记录。
- 网关为每个客户端保留四个重复判定窗口，客户端队列使用固定存储。[内存限制](CONFIGURATION.md#schedulability-and-memory)
- 每次异常复位，以及其后的每次稳定运行，写入 40 B 复位记录。加上重启等待，每天最多约 200 次写入，
  每个闪存页每天少于两次擦除。假定寿命为 100,000 次，则超过 100 年。磨损未经测量。
- 客户端的闪存队列每接受一个样本擦除一个 4 KiB 扇区，移除样本时最多再擦除一个，64 个扇区轮流使用。
  假定（ASSUMED）寿命为 100,000 次，每 60 s 一个样本时为 6.1 至 12.2 年，每 7.5 s 一个样本时为 0.8 至 1.5 年（计算值）。磨损未经测量。
  队列会跳过写入失败的扇区，最多连续八个，并记录 `DELIVERY_SECTOR`。
- 显示屏始终点亮且不会变暗。页面每 5 s 切换，但标题和故障画面位置不变，可能烧屏。未经测量。

<a name="acceptance-criteria"></a>

## 验收标准

检查在板卡上完成前，这些行为只有主机测试依据。“装置”指制造故障的镜像或电路。每项测试都须接好天线或 50 Ω 负载。
评分工具所需的记录见[故障测试（英文）](../en/EXPERIMENT_PROCEDURES.md#record-the-fault-tests)。

| ID | 需要 | 步骤 | 通过条件 |
|---|---|---|---|
| A1 | 使循环停止的装置 | 连续三次看门狗复位 | 第三次启动显示 `mode=RESTART_HOLD`，`hold_ms` 从 30,000 递减，控制台 1 s 内应答，30 s ± 1 s 后出现 `RADIO_INIT` |
| A2 | 使 SX1262 保持复位或 BUSY 为高的装置 | 启动已配置的板卡 | `RADIO_INIT` 的 `result=failed`，`mode=RADIO_FAULT`，控制台可用。三次 `RADIO_RESTART` 的 `result=failed`，第三次在 `RADIO_INIT` 之后 8 至 75 s，该范围为临时验收限值，待按 [STATE B6（英文）](../agents/STATE.md#on-boards) 实测检测耗时。计划等待共 8 s，检测耗时尚未测量（ERR-098）。然后为 `RADIO_DEGRADED`，两次尝试至少相隔 300 s，无看门狗复位。 |
| A3 | 具有持久存储的应用 | 通信期间十次切断网关电源 | 每条记录保存一次，没有缺失，`store_errors=0` |
| A4 | 两块板 | 关闭网关，时间超过掉线阈值 | 每个客户端错过三个预期的 Beacon 且至少等待 60 s 后显示 `LINK_LOST`。最后一个已知跨度结束后，检查预留 DATA 是否在非救援帧的 246 或 247 时隙用 SF9 发送。发射窗口须在 Beacon 开始后 480 s 内结束。救援 DATA 须在帧号为 3 的倍数的帧内使用 246 时隙和 SF10。最近一个 Beacon 的 `rescue_every=1` 时，每帧都可使用。计划发射时刻距 Beacon 结束须超过 480 s，且不得超过[救援时限](SCHEDULED_LINK.md#rescue-slot)。无时钟估计值时为 2,400 s。有估计值时取决于[两个 Beacon 的基线时长](SCHEDULED_LINK.md#measured-clock)，最长为 4 h。在前 65 个 DATA 内每条记录最多尝试一次。只有上一跨度长于 2 帧的已确认客户端才用预留时隙。到 `LINK_LOST` 的时间为[阈值](#failure-states)加最后一个 Beacon 的接收时间，1 % 限制下合计最长 721.500 s。A4 评分工具为下一条 `health` 行另留一帧（ERR-297）。固件循环延迟尚未测量（NOT MEASURED）。 |
| A5 | 两个客户端，上报间隔不超过 75 s | 拔掉一个 | 在它的 8 个时隙内出现 `PEERS_UNREACHABLE` 及其 ID，另一个客户端继续交付 |
| A6 | 目标应用 | 正常通信 | `worst_sink_us` 小于 10,000 |
| A7 | 两块板 | 无故障运行 24 h | `history_writes` 和 `log_dropped` 不变 |
| A8 | 可调电源 | 三次欠压，然后恢复正常电压 | 每次都计数，第三次起等待，板卡恢复 |
| A9 | 使用真实 `RecordStore` 的应用 | 把队列容量设为低于已存记录数，启动，再恢复 | 队列拒绝启动并保留记录，之后全部送达，最新的在先。工具不评分。 |
| A10 | 一块未投入使用的板 | 用 `erase-region` 擦除默认 `nvs` 区（`0x9000`、`0x5000`），复位记录也会被删除 | 角色和凭据仍能载入（ERR-023） |

<a name="security-checks"></a>

### 安全检查

1. 每块板都显示[逐板检查](#check-every-board)中的值。
2. 三次网关复位使 `session` 各加一。客户端复位后保留 `session_floor`。
3. 需要能录制和发送的第二个射频设备：在 1 s 和 6 s 后重放 Beacon。客户端不记录第二条 `V11_BEACON_RX`，且当时不发送 DATA。
4. 客户端 `SECURITY_TIMING` 中的 `rx_us_max` 在 24 h 内小于 300,000，最好使用八个客户端。
5. 安装工具拒绝旧代次的镜像，以及重新登记已撤销客户端的镜像。
6. 退役的板卡回读为空。

<a name="properties-checked-in-the-host-tests"></a>

### 主机测试检查的性质

| 性质 | 测试 |
|---|---|
| 网关应用接收后，客户端才得到 `ACCEPTED` | `refusing_sink_never_produces_an_ack` |
| 同一网关会话内不会再次交付 | `lost_ack_resend_reaches_the_application_once` |
| 应用检查标识时，网关复位前后不会保存第二份 | `gateway_reset_before_the_ack_is_absorbed_by_the_record_id` |
| 队列有上限，每个样本只经由一个计数器离开 | `queue_matches_its_reference_model` |
| 干扰下不在时间表之外发射 | `prolonged_interference_sends_nothing_unscheduled` |
| 不接收重放和迟到的报文 | `replayed_packets_are_never_delivered`、`late_events_never_produce_a_false_ack` |
| 中断的复位记录写入最多丢失本次更新 | `interrupted_or_corrupt_writes_keep_the_previous_history` |
