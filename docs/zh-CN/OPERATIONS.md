# 运行

本页说明已部署的 Adaptive-LoRa 网络如何交付数据、遵守哪些限值、报告哪些健康值、如何失效以及运维人员如何恢复。适用于含第 055 次迭代可靠性改动的固件 `0.3.0-alpha.1`。英文页为准。[English](../en/OPERATIONS.md)

证据：本页关于行为的陈述均由下列原生测试在主机上验证（HOST VERIFIED），或由带种子的浸泡和压力运行模拟（SIMULATED）。本页没有任何数值在板卡上测量。ESP32-S3 上的时序、电流、闪存写入时间和栈深度在[验收标准](#验收标准)中的台架项目完成前均为 NOT MEASURED。

## 交付语义

一个样本经过四个阶段。固件分别报告每个阶段，从不根据较早阶段推断较晚阶段。[集成](SCHEDULED_LINK.md#交付语义)

| 阶段 | 由谁确认 | 显示位置 |
|---|---|---|
| 射频接收 | 网关射频收到形状正确的报文 | `DELIVERY` 的 `rx_packets` |
| 认证接收 | 报文在该客户端的时隙内、当前会话中用其密钥验证通过 | `DELIVERY` 的 `authenticated` |
| 应用接收 | 网关应用返回 `ACCEPTED`、`PERSISTED` 或 `DUPLICATE`，此时才置位 ACK | `app_accepted`；客户端的 `PayloadResult::ACCEPTED` |
| 持久保存 | 网关应用返回 `PERSISTED` | 仅网关上的 `app_persisted` |

客户端只能得知第三个阶段：v7 空口没有回传持久化结果的字段。因此客户端的 `ACCEPTED` 表示“网关应用已接收”，不表示“已保存”。若网关应用要求 ACK 等同于持久保存，应对未能保存的数据返回 `REFUSED`。网关从 ACK 与重试掩码中排除该位置。客户端应用可按自身队列策略重新提交。

## 运行限值

| 限值 | 数值 | 来源 |
|---|---|---|
| 每个网关注册的客户端 | 128 | `kPopulationLimit` |
| 每帧客户端 | 8 | `kMaxClients`，单字节掩码 |
| 帧周期 | 15 s | `kAdaptivePeriodUs` |
| 每帧每个样本的 DATA 尝试 | 4（一次首发，三轮重试） | `kAttempts` |
| 每轮重试时隙 | 4，共享 | `kRetrySlots` |
| 每个样本的载荷 | 配置的上限，最大 64 B；使用记录头时少 6 B | 角色记录，`kRecordHeaderBytes` |
| 链路中的样本 | 每个客户端 1 个 | `PayloadPort` |
| `PayloadQueue` 中的样本 | 1–8，由应用设置 | `kPayloadQueueDepth` |
| 一个排队样本可使用的帧数 | 1–32，存储转发可不设上限 | `kPayloadAttemptLimit` |
| 每个客户端流的重复判定窗口 | 32 个序号，每个客户端两个流 | `kRecordWindow`，`RecordFilter` |
| 串口日志队列 | 16 行，每行最多 640 B；队列满时整行丢弃并计数 | `kLogQueueLines`，`kLogLineBytes` |
| 循环看门狗 | 5 s，触发后复位 | Arduino 核心，`ADAPTIVE_LORA_LOOP_WATCHDOG` |
| 进入 `degraded` 前的射频重启 | 3 次，间隔 1 s 和 4 s，之后每 300 s 探测一次 | `RadioSupervisor` |
| 重启保持 | 连续两次异常复位不保持，之后 30 s，逐次加倍至 15 min | `RestartGuard` |
| 复位记录写入 | 正常启动不写；每次异常复位最多一次，每次稳定运行最多一次 | `RestartGuard` |
| 客户端 `LINK_LOST` | 8 个周期（120 s）未收到经验证的信标 | `kLinkLostPeriods` |
| 网关判定客户端不可达 | 该客户端连续 8 次轮到时没有有效请求 | `kUnreachableTurns` |

## 健康指标

`status` 在适用于该板卡的配置和空口时间行之后输出一行 `HEALTH`。控制台命令 `health` 输出 `HEALTH`，链路存在时输出 `DELIVERY`，应用挂接队列时输出 `QUEUE`。

```text
event=HEALTH,state=OK,reset=watchdog,abnormal_streak=1,abnormal_total=1,watchdogs=1,panics=0,brownouts=0,history_writes=1,history=ok,hold_ms=0,radio=ok,radio_restarts=0,radio_restart_failures=0,stall_restarts=0,unreachable_clients=0,first_unreachable=0,beacon_missed_periods=0
event=DELIVERY,role=gateway,ack_meaning=gateway_application,rx_packets=40,authenticated=38,auth_drops=1,app_accepted=12,app_persisted=0,app_refused=0,frame_duplicates=1,record_duplicates=0,worst_sink_us=210
event=QUEUE,active=1,depth=2,high_water=5,in_flight=1,head_attempts=1,submitted=60,rejected_full=0,store_failed=0,superseded=0,evicted=0,delivered=58,retried=3,expired=0,not_admitted=0,restored=0,store_errors=0,oldest_age_ms=14200
```

以上数值只是格式示例，不是测量结果。

| 字段 | 含义 |
|---|---|
| `state` | 节点状态，见下文 |
| `reset` | 上次复位类别：`power_on`、`software`、`watchdog`、`panic`、`brownout` 或 `other` |
| `abnormal_streak` | 自上次 10 min 稳定运行以来的异常复位次数 |
| `abnormal_total`、`watchdogs`、`panics`、`brownouts` | 复位记录中的累计值 |
| `history_writes`、`history` | 复位记录的成功写入次数（该记录造成的闪存磨损），以及 `ok` 或最近一次记录错误 |
| `hold_ms` | `RESTART_HOLD` 期间距射频启动的剩余时间 |
| `radio`、`radio_restarts`、`radio_restart_failures`、`stall_restarts` | 射频健康（`ok`、`recovering`、`degraded`）和重启次数 |
| `unreachable_clients`、`first_unreachable` | 网关：连续 8 次轮到仍无请求的注册客户端数量及其中最小 ID |
| `beacon_missed_periods` | 客户端：距上次经验证信标的整周期数 |
| `frame_duplicates` | 同一帧内网关已收到的 DATA 重传 |
| `record_duplicates` | 应用已接收过的记录，再次 ACK 但不再交付 |
| `worst_sink_us` | 网关接收回调的最长耗时 |
| `oldest_age_ms` | 队列中最老样本的等待时间 |

每个计数器为 32 位并会回绕，均不参与协议决策。

## 失效状态

`state` 给出最严重的状况。显示屏和原有状态字段不变。

| 状态 | 含义 | 仍可使用 | 何时结束 |
|---|---|---|---|
| `PROVISIONING` | 角色或凭据缺失、无效或版本更新 | 控制台；射频关闭 | 安装有效记录并重启 |
| `RESTART_HOLD` | 连续第三次或更多次异常复位；推迟射频启动 | 控制台、`status`、`health`；拒绝 `config save` | 保持时间结束后射频启动 |
| `RADIO_DEGRADED` | 三次射频重启失败 | 控制台；每 300 s 探测一次射频 | 某次探测成功且射频持续健康 60 s |
| `RADIO_RECOVERING` | 射频已重启或尚未启动 | 控制台 | 射频持续健康 60 s |
| `LINK_LOST` | 客户端 8 个周期未收到经验证信标；或网关 8 次轮换未听到任何注册客户端 | 节点继续监听；客户端不发送 | 收到经验证的信标或请求 |
| `PEERS_UNREACHABLE` | 网关正常服务，但至少一个注册客户端沉默 | 其他客户端正常交付；该沉默位置获得 SF10 请求时隙（收到请求时记录 `REQUEST_SF`） | 该客户端发送有效请求 |
| `OK` | 以上均不成立 | 全部 | — |

链路沉默时每次只重启一次射频，以防接收机停滞。它不会使射频进入 `degraded`，因为重启无法让缺席的对端恢复。

## 不变量

以下不变量由主机测试检查，信道为模型。

| 不变量 | 检查者 |
|---|---|
| 无虚假 ACK：只有网关应用接收后，客户端才得到 `ACCEPTED`，存储转发记录才离开存储 | 浸泡的 `checkResult`、`test_fault_injection` 中的 `CheckedStore`、`refusing_sink_never_produces_an_ack` |
| 同一网关会话内不向应用重复交付 | 浸泡的 `receive`、`lost_ack_resend_reaches_the_application_once`、压力运行 |
| 幂等应用跨网关重启不重复保存 | `gateway_reset_before_the_ack_is_absorbed_by_the_record_id`、压力运行 |
| 队列有界：队列不超过容量；队列满时以 `QUEUE_FULL` 拒绝 | `queue_matches_its_reference_model`、`gateway_outage_backpressures_and_recovers_in_order` |
| 无隐藏丢失：每个样本只经由一个计数器离开队列 | `assertAccounting`、基于模型的队列测试 |
| 重试有界：每帧每个样本最多四次 DATA 尝试，无信标不发送，每日射频重启次数有界 | 压力运行、`prolonged_interference_sends_nothing_unscheduled`、`radio_attempts_per_day_stay_bounded` |
| 遵守时隙表且报文不重叠 | 浸泡的 `checkSchedule`、`LinkPair` 重叠检查 |
| 认证完整：重放和迟到报文从不交付 | `replayed_packets_are_never_delivered`、`late_events_never_produce_a_false_ack` |
| 恢复期间对端公平：每个客户端都得到服务，任一客户端的速率不低于另一客户端的一半 | 压力运行 |
| 中断或损坏的记录写入最多只丢失本次更新 | `interrupted_or_corrupt_writes_keep_the_previous_history`、`restart_history_matches_its_model_under_random_faults` |

信标落在会话格点上（ADR-069）。若本会话信标的起始时间偏离预测格点超过 80 ms 加间隔的 100 ppm，客户端拒收，因此事后重放的漏收信标最多使其时隙表偏移该界限（ERR-103，已在主机上修复，`missed_beacon_replay_moves_the_request_at_most_by_the_tolerance`）。压力运行会重放此前的所有报文，包括各会话的信标。较早网关会话的信标所带会话号低于客户端保存的下限，即使在复位后也会被拒收（ERR-105、ADR-071、`replayed_old_session_beacons_are_refused_by_the_session_floor`）。从未确认过会话的客户端没有下限，其对未确认会话的 Request 按 1 至 16 个周期退避（`requests_to_an_unconfirmed_session_back_off`）。

## 诊断步骤

1. 运行 `status`。`mode=PROVISIONING` 时查看 `CONFIG` 中的 `validity` 和 `RF_PROFILE` 中的 `reason`。
   `rf_profile_missing` 且 `stored_schema=1` 或 `2` 时须升级架构。`security_missing` 或 `security_invalid_record`
   时安装该板对应的镜像。`mode=RESTART_HOLD` 或 `state=RESTART_HOLD` 时查看 `reset`、`abnormal_streak` 和各类累计值。
   [迁移或回退固件](SECURE_DEPLOYMENT.md#migrate-or-roll-back-firmware)
2. 运行 `health`，用 `DELIVERY` 比较 `rx_packets`、`authenticated`、`auth_drops`、`app_accepted` 和 `app_refused`。
   收包可能落在预期时隙之外，因而不会进入认证。`auth_drops` 增长时，核对两端的 ID 与代次。按会话、帧和客户端跟踪
   `V3_LINK_SAMPLE`。`app=refused` 表示应用拒绝，`timing=invalid` 表示调度时序故障。统计缺失的串口行前检查 `log_dropped`。
3. 客户端处于 `LINK_LOST`：先检查网关。网关的 `state` 为 `LINK_LOST` 表示听不到任何客户端，检查其天线和射频（`radio`、`radio_restarts`）。网关处于 `PEERS_UNREACHABLE` 时，`first_unreachable` 给出最小的沉默客户端 ID。
4. `QUEUE` 中 `rejected_full` 增长：客户端产生样本的速度超过其轮换能承载的速度，或链路中断。`oldest_age_ms` 表示队列滞后的时间。
5. `worst_sink_us` 接近时隙保护间隔：网关应用阻塞了射频循环。把存储工作移出回调。
6. 新网关启动后客户端仍沉默时，比较 `SECURE_PROFILE` 中网关的 `session` 与客户端的 `session_floor`。
   网关会话低于下限时执行会话恢复。网关的 `V3_SESSION` 报告 `result=unavailable` 时无法启动会话。客户端报告
   `result=floor_write_failed` 时，新下限仍在 RAM 中，保存成功后才能跨复位保留。[恢复网关会话](SECURE_DEPLOYMENT.md#recover-a-gateway-session)

## 采集应用记录

按[独立应用输出](../en/SCHEDULED_LINK.md#separate-application-output)
配置现场应用回调，从独立的应用接口采集 `ALORA1` 数据流。
将采集文件和 CSV 保存在私有位置。诊断控制台和 `capture_bench.py`
只传递元数据。`capture_join.py` 和 `bench_acceptance.py` 使用诊断采集文件。

```sh
python tools/app_ingest.py capture.stream --out received-records
```

每次导入使用新的输出目录，数据来自同一已配置网络中的单一网关。
使用 `-` 可从标准输入读到 EOF。每个 `client-<id>.csv` 按首次到达
顺序保存每个记录标识对应的一行，保留首次到达时的启动标识和十六进制正文。
帧格式错误，或同一记录标识对应的正文不一致时，命令报错。

摘要按已观测记录报告网关和客户端启动标识的变化，重复记录也参与判断。
空闲期间的复位可能无法观测。缺号范围只统计同一客户端数据流中已观测
序号之间的缺口，并计入迟到的记录。导入工具使用 16 位序号顺序处理回绕。
缺口或乱序跨度须小于 32,768 个序号，缺口端点是 16 位值。
首条之前和末条之后的缺号情况未知。
可通过客户端的 `QUEUE` 和网关的 `DELIVERY` 排查过期、逐出、替换及拒收。

重复记录仍可确认并增加重复记录计数，但不会再产生 `APP_PAYLOAD` 事件。
HOST_SM 测试覆盖两端复位、DATA 和反馈丢失、重复记录及 CSV 导入。
与真实仪表或应用存储的板卡集成仍为 NOT MEASURED。

<a name="recovery-procedures"></a>

## 恢复步骤

| 情况 | 自动动作 | 运维动作 |
|---|---|---|
| 看门狗、异常或欠压复位 | 计数；连续第三次起射频等待 30 s，逐次加倍至 15 min | 根据 `reset` 查找原因。`brownout` 时在发射负载下测量电源（见 AGENTS.md 台架规则）。上电复位从不保持射频；在有占空比限制的配置文件下，仍适用下文的空口时间等待。 |
| 运行中射频故障 | 故障持续 3 s 后重启，之后间隔 1 s 和 4 s；三次后为 `degraded` | 检查射频模块、电源和 SPI 接线。`reboot` 开始新一轮尝试。 |
| 启动时射频无应答 | 同样的重启，每次暂停循环看门狗（ERR-098） | 同上；两次尝试之间控制台可用 |
| 网关中断 | 客户端保留样本，报告 `LINK_LOST`，不发送。存储转发队列在客户端重启后仍保留记录。 | 恢复网关。样本按顺序送达，每个客户端每次轮到一个。 |
| 客户端不可达 | 保留其轮换位置；网关报告 | 现场检查客户端。只能通过重新配置凭据将其移出代次（[撤销](BENCH_RUNBOOK.md)）。 |
| 复位记录损坏 | 使用另一份副本；两份都损坏时不做退避，绝不阻止启动 | 无；下次异常复位时重写 |
| 复位记录丢失（默认 `nvs` 被擦除） | 计数从零开始 | 角色、凭据和会话顺序位于 `alora_nvs`。该分区也被擦除时，按部署恢复流程处理。 |

**复位与空口时间。** 复位同时清除空口时间记录。在有占空比限制的配置文件下，计时器在启动时按整窗限额计入（[射频配置文件](RF_PROFILES.md#airtime-accounting)），因此任何复位（包括上电复位）之后，板卡要等窗口释放才能再次发射：`ID_920_923` 下为 3656.25 s。上表的重启保持只在更长时才延长这一等待。没有占空比限制的配置文件（如 `US_FCC_15_249`）没有这一等待。

恢复期间保持全网的空口和调度修订版一致。重连前比较 `schedule_version`、`stored_schema`、`generation` 和区域射频设置。
镜像和记录来自不同版本时，按迁移与回退流程处理。[迁移或回退固件](SECURE_DEPLOYMENT.md#migrate-or-roll-back-firmware)

## 单网关失效边界

网络只有一个网关。没有第二个网关，没有故障切换，没有状态复制，也没有高可用。

- 网关停机期间，没有样本能够传递。客户端最多缓存其队列深度的样本，放在内存或应用的 `RecordStore` 中。
- 网关应用已接收但尚未保存的数据，在网关断电时丢失。只有 `PERSISTED` 能保留。
- `RecordFilter`、每个客户端的 SF 状态和可达性计数都在网关内存中，每次网关重启都会丢失。重启后，客户端对已接收记录的重传对过滤器而言是新记录；持久接收端应按配置网络、客户端 ID 和应用测量标识识别已提交的样本。同一流内的 16 位序号会回绕。
- 重启后网关先监听一个周期再发送首个信标，客户端重新逐级调整 SF（TD6）。
- 客户端的 `ACCEPTED` 不覆盖网关应用之后的路径。

## 资源分析

仅为主机分析和编译器输出。板上数值为 NOT MEASURED。

**执行时间（按构造）。** 每条新增循环路径都由固定次数限定：`PayloadQueue::submit` 和结果处理最多移动 8 个 72 B 槽位；`pump` 复制一个最多 64 B 的样本；`RecordFilter` 执行常数次操作；`RadioSupervisor::review` 为常数时间；网关的可达性检查在每帧信标前遍历一次 128 个注册位置。`RestartGuard::boot` 在射频启动前读取两份 40 B 记录，写入一份并回读。主机计时见第 055 次迭代的资源日志，不能作为 ESP32-S3 的证据。

**阻塞调用。** 新增三个可能阻塞的调用。射频重启调用 `RadioDriver::begin`：SX1262 无应答时，RadioLib 的检测重试最长约 20 s（ERR-098，源码分析），因此重启期间暂停循环看门狗，控制台等待。复位记录写入是 NVS blob 写入，闪存时间为 NOT MEASURED（ERR-008），因此稳定运行后的写入等待时隙表中 200 ms 的空闲窗口，启动时的写入在射频启动前完成。网关接收回调在 DATA 时隙内运行，其耗时记为 `worst_sink_us`。

**日志。** `HEALTH` 最长约 430 B，`DELIVERY` 约 260 B，`QUEUE` 约 300 B。115200 波特率下 430 B 约占 37 ms 的串口时间，每个循环输出 128 B，因此不会阻塞循环。每行的最宽情况都针对 640 B 日志槽进行了测试。

**堆。** 新模块不分配内存，所有缓冲区都是固定大小的成员。RadioLib 使用静态 SPI 缓冲区构建（ERR-009）。

**静态内存。** 固件 RAM 和闪存占用取自构建输出：默认镜像使用 49,848 B RAM 和 459,532 B 闪存，改动前的 `main` 为 49,512 B 和 453,116 B（+336 B，+6,416 B；编译证据，见第 055 次迭代的构建日志和基线日志）。`RecordFilter`（3 KiB）和 `PayloadQueue`（主机上 728 B）只在应用创建时存在。链路增加 128 B 的可达性计数。

**栈。** `tools/stack_report.py` 列出使用 `-fstack-usage` 构建时编译器给出的栈帧大小。第 055 次迭代的构建中所有栈帧均为静态；最大的是原有的 `SerialLogger::event`，1,056 B；新增代码中最大的是 `FirmwareRuntime::reportHealth`，864 B（含一行 640 B），只在 `status` 和 `health` 时运行。它报告单个栈帧；最深调用链需要调用图。板上循环栈的剩余量由 `SECURITY_MEMORY` 报告，本版本为 NOT MEASURED。

**争用。** 应用队列在每个循环中、链路之前推进一次，从不等待。显示、复位记录写入和日志只使用链路报告的空闲窗口。网关接收回调是唯一位于射频截止时间内的应用路径。

## 闪存磨损

复位记录写入默认 `nvs`。每次异常复位写入一份 40 B 副本并回读，随后连续稳定运行 10 min 再写一次。有重启保持时，即使故障使板卡尽快复位，第一小时之后每天最多约 100 次异常复位，即每天最多约 200 次记录写入。估算（解析模型，未测量）：40 B blob 约占四个 32 B 的 NVS 条目，每天 200 次写入约填满六个 4 KiB 页，分布在 20 KiB 默认 `nvs` 分区的四个可用页上，每页每天擦除不到两次。按 SPI 闪存数据手册的典型寿命 100,000 次计算，复位记录可用超过 100 年。会话顺序使用 `alora_nvs`，网关开始会话或客户端确认更新的会话时各写入一次 4 B 记录。上述估算只覆盖默认 `nvs`。[会话顺序](CONFIGURATION.md#lifecycle)

## 验收标准

每项都是由负责人执行的台架检查。执行前，相关行为只有主机证据。

| 编号 | 步骤 | 通过条件 |
|---|---|---|
| A1 | 故障夹具（B6）：让循环停止，使看门狗连续复位板卡三次 | 第三次启动显示 `mode=RESTART_HOLD`。`hold_ms` 从设定的 30,000 ms 倒计时。控制台在 1 s 内应答，从保持开始后 30 s ± 1 s 出现 `RADIO_INIT`。 |
| A2 | 在 SX1262 保持复位时启动（B6） | 验收目标为 15 s 内有三次 `result=failed` 的 `RADIO_RESTART`，之后进入 `state=RADIO_DEGRADED`，每 300 s 探测一次，看门狗复位次数为零。记录首次 `RADIO_INIT` 失败、各次检测时长与退避。RadioLib 的检测时长可能影响此项（ERR-098）。 |
| A3 | 业务进行中切断网关电源十次，客户端使用存储转发，应用按记录 ID 建立键 | 每条记录只保存一次；`store_errors=0`；网关恢复后无记录缺失 |
| A4 | 关闭网关 3 min | 每个客户端在 135 s 内报告 `LINK_LOST`。从 `LINK_LOST` 到网关恢复前，`result=started` 的 `V3_REQUEST_TX` 与 `V3_DATA_TX` 均为零。 |
| A5 | 从运行中的双客户端网络拔下一个客户端 | 网关在该客户端 8 次轮到内报告 `PEERS_UNREACHABLE` 及其 ID。另一客户端继续交付。 |
| A6 | 使用目标网关应用正常运行 | `worst_sink_us` 低于 10,000 |
| A7 | 无故障运行 24 h | `history_writes` 不变；启动后 `log_dropped` 不变 |
| A8 | 降低电源电压直至发生欠压，然后恢复 | `brownouts` 逐次计数；连续第三次起启用保持；电源恢复后板卡恢复 |
