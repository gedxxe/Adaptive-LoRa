# 架构决策补充

英文 `docs/en/DECISIONS.md` 为完整规范记录。ADR-001–008 已确定：一份 NVS 选角色固件、LLCC68/RadioLib 7.8.1、先固定 PHY HELLO/ACK、后续 Gateway TDMA/bitmap/保守 ADR、M0–M2 不做云端/电表集成，以及薄 main.cpp 架构。

## ADR-009 — M2 有界存储、解析、去重和诊断

- 接受日期：2026-11-12；实现候选，实物验证待完成。
- NVS schema 1：显式 24 字节小端单 blob（magic/schema/role/IDs/interval/reserved/FNV-1a）。完整性校验检测存储损坏，不是无线校验或认证；保存验证完整配置并读回，失败加载保持 UNSET；重启后才激活暂存配置。
- Console：128 字节行、最多 6 token、每 loop 64 字节。新增 `config set hello-interval-ms <1000..3600000>`，默认事务结束后等待 5000 ms。角色编辑保留 ID；Network 65535 合法，广播保留值适用于节点地址。
- HELLO Payload 为 0–68 不解释字节，当前 Client 发空；ACK 恰好 9 字节、仅 status=0。M2 拒绝广播、未来类型及非零 frame/config/schedule 字段，v1 Header 不变。
- 去重：8 个 session，每个 64 sequence 窗口；更旧序号视为 stale。旧 session 淘汰或 Gateway 重启会丢历史，不提供持久化/认证重放保护，不实现 DATA。
- 固定 SF7、sync 0x12、XTAL、LDO，保留默认内部 DIO2 RF-switch 控制；TXEN/RXEN 不接 MCU，须核实实际模块。原生 USB CDC 和全部引脚仍为暂定。
- 日志：16 行有界队列，非阻塞排空；status 报告丢弃计数。丢日志时重做验收。库未公开匹配芯片标识字符串，不能伪造检测结果；未知指标使用 N/A。

## ADR-010 — 用最小 transport 引用验证生产 M2 状态机

- 接受日期 2026-11-12。先只读审查和提出方案，再实现 6 个现有 radio 方法的 RadioTransport；RadioDriver 保持唯一 LLCC68/SPI/IRQ owner，Runtime 保持具体 driver 的 begin/poll/stop。无 factory、堆所有权或额外调度框架。
- Native 编译实际 app/codec/tracker/config/logger；只替换 transport 完成事件、ESP 计时及 Serial 字节适配。它不是 LLCC68/RF/ISR/NVS 仿真。Runtime/NVS 本次为静态审查，不声称被 app integration tests 执行。
- 不添加 M2 自动重传。测试重放完全相同字节；超时后的新事务使用新序号。去重缓存和 Gateway 重启丢历史的现有边界保持。
- 更正 ADR-009 非阻塞表述：有界队列不证明 SDK USB 调用非阻塞；NVS/BUSY/USB 延迟、RadioLib 临时堆分配仍是未验证的边界。
- 实际库存两个模块/一个 MCU/无制作天线，未组装双设备。全部实物门槛保留，后续 MAC 不实施。

## ADR-011 — Adaptive-LoRa 独立身份和发布边界

- 2026-11-12 接受；固件 0.2.0-alpha.1、协议 1 不变。
- 项目为 Adaptive-LoRa；研究标题为 Reliability-aware TDMA Scheduling and Link Adaptation for Single-Radio LoRa Industrial Energy Monitoring Networks。工业能耗是通用动机，不是协议依赖或部署关系。
- 按明确授权脱敏历史公开副本的身份/路径，保留顺序、时间戳、版本、结果、错误及解决状态。原始私有副本在发布树外，旧 hash 仍标识原工件；公开 digest/脱敏清单，不把改名解释为重新验证。
- 仅机械改 C++ namespace/native 宏；旧 NVS namespace 字节用数值兼容常量保留，schema/key/blob、空中字段、pins/PHY/状态逻辑不变，不做存储迁移或协议升级。
- 保持现有 RadioTransport/LLCC68 owner，明确 platform/application API 缺口，不声称已有通用 payload/event、跨 MCU 服务或 SX1262 实现；电表/回传/数据库/UI 必须在协议外。
- 只在项目根初始化 main，保留远端已有提交，审查全部脱敏暂存文件后发布到明确授权仓库。远端当前为空，不需要 unrelated-history merge；不强推、不改可见性、不自动打 tag。
- 排除 SDK/二进制/本地配置/私有原件，保留开发日志；项目许可证待选择，保留依赖许可，不上传无再分发授权的论文全文。

## ADR-012 — 以单一硬件引用验证生产 RadioDriver

- 2026-11-12 接受，iteration 009；固件 0.2.0-alpha.1 / 协议 1 不变。先完成只读审查/方案，见英语 RADIO_DRIVER_AUDIT.md。
- RadioDriver 保留状态、长度校验、deadline 和事件/错误优先级；Llcc68Hardware 唯一拥有 Module/LLCC68/SPI/GPIO/ISR。RadioHardware 是非拥有引用，Runtime 先构造唯一 adapter 再构造 driver；无堆所有权、factory/task 或第二种 radio。
- RadioTransport 应用接口不变。Native 编译实际 driver.cpp，有界 fake 仅注入返回码、IRQ 锁存/电平/flags、payload 和显式 uint32 时间，不复制 driver 状态机。生产编译用 static_assert 核对固定 status/raw IRQ 值与 RadioLib 7.8.1 一致。
- 固定 PHY/RX 参数和只置 flag 的 ISR 原样移动。保留 HEADER_VALID 条件、timeout 优先级、再次 begin 失败后既有 initialized 标志，以及 read 成功但 finishReceive 失败时保留的 metrics；不改变恢复策略。
- Host 不执行真实 adapter/SPI/BUSY/ISR 并发或 RadioLib 内部；同步等待/分配、NVS/RF 实物门槛仍未验证，不宣称完整通用 PHY/平台服务。

## ADR-013 — 通过五个存储操作验证生产配置策略

- 2026-11-12 接受，iteration 010；先审查/方案后改源码，见 CONFIG_STORE_AUDIT.md。从已核实的 Iteration 009 remote HEAD 创建分支，不从后来合并的 main 开始。
- ConfigStorage 只有 begin/getBytesLength/getBytes/putBytes/end；NvsConfigStore 保存非拥有引用，单一 PreferencesConfigStorage 拥有 Preferences 并原样转发 namespace/key/返回值，无配置策略。Runtime 先构造 adapter 后 store；只支持现有串行非重入调用，每次成功 begin 显式 end 后才重开 readback。
- 实际 store 保留验证、编解码、错误字符串/顺序和读回比较；native 执行生产 store/DeviceConfig。有界 fake 只有存储字节、返回计划和调用轨迹，不复制 schema/codec/load/save 模型；无堆所有权、factory/文件系统/通用框架。
- 数值 namespace 初始化表达式保留在 NvsConfigStore 且逐字节不变，不解码历史标签。device key、schema 1、24-byte LE/FNV 格式、验证规则不变；固件 0.2.0-alpha.1、协议 1、RadioLib 7.8.1、radio/app/PHY/console/runtime dispatcher 受保护。
- 保存失败不承诺回滚或持久性；readback 失败原样传播 load 错误，不一律改为 verify。有效但不同配置仍为 nvs_verify_failed。失败 load 不改调用方配置，运行配置仍由原重启流程生效。
- Native 仅验证模拟响应下的 store 策略，不验证真实 Preferences/NVS/Flash commit、断电、重启/损坏恢复、磨损/保持时间。防御性 encode-false 分支保留但不虚称注入覆盖；依赖等待/分配和硬件门槛保留。

## ADR-014 - 用 native SDK 适配执行唯一生产协调器

- 2026-11-12 接受，iteration011；先审查/方案后修改，见 RUNTIME_AUDIT.md。固件0.2.0-alpha.1/协议1不变。
- FirmwareRuntime 接受现有 ConfigStorage/RadioHardware 引用，仍拥有实际 store/driver/console/logger/可选 role apps；无新 lifecycle/platform 接口、factory/task 或第二协调器。Esp32Firmware 先构造具体 Preferences/LLCC68 owner，再构造唯一 runtime，生命周期覆盖引用；main 15行仅委托。
- runtime.cpp/freshBootId 策略原样保留，仅换 C++ cinttypes 兼容旧 host；扩展 native Arduino/esp_timer 适配，提供有界串口输入、micros、reset/reason/raw random。同一生产 app/store/driver/codec/logger 执行；这些 header 不是硬件模型或通用生产 MCU 端口。
- 固件使用标准 optional；已安装 GCC6.3 缺少该 header 时由项目 namespace alias 选择 experimental optional，仍原地 emplace/bool/dereference，无 namespace std 改写或堆所有权。复现 ERR-017 后在 native 全局启用 UNITY_SUPPORT_64，保留完整64位断言，不截断/删除。
- 保留既有策略：app update 先于串口解析，未 init 的 poll/stop 不访问硬件，save 仅暂存直到新启动，stop失败仍可 reset，100ms捕获时间 deadline 不等待日志排空，以及非零/previous-ID 拒绝循环；随机源失败活性/跨启动碰撞未解决。
- 低层响应+实际协调器仅证明软件顺序；对象重建/虚拟reset/raw random/串口容量不证明真实 NVS/重启/USB/熵/SPI/IRQ/RF，不增加后续 MAC 或外部集成。

## ADR-015 — 有界session更新与runtime边界时间刷新

ACCEPTED2026-11-12，Iteration012。修改前审查/有限RED复现见DEPENDENCY_BUDGET_AUDIT.md与ERR-019/020。生产generator每次最多8次raw调用，失败返回0；保留uint32(previous)签名，明确0为失败，不增加平台接口层。SequenceCounter.renew拒绝0/previous，失败保持旧boot与已耗尽计数。两个app记录SESSION_ERROR/boot_id_unavailable、禁止普通TX，每1s按尝试开始时间重试；恢复记录identity_recovered。pending reboot禁恢复。无可预测fallback、逐包NVS写、schema/boot-counter变更或自动熵源启用。有限调用数假设SDK调用返回，不等于实测WCET/唯一性/认证。

实际延迟注入复现过期ACK被接受、ACK窗口起点偏早、reset等待缩短及检查陈旧。poll后刷新app时间，stop完成后起100ms计时，drain后用当前时间判reset；保留app先串口、stop失败仍reset、不等日志排空及driver/app调用内观察/恢复语义，依赖仍不可抢占。旧266源码/结果不变且通过，新增24通过，ESP32 PASS。静态RAM+16、flash+466，无新增显式分配/task/framework，main不变15行。

wire/NVS/版本/PHY/单镜像兼容。IDF5.5.5不支持无条件熵保证，32位ID跨启动可碰撞；持久counter需另行版本化断电/磨损设计。STATIC_ONLY保持0，避免未经验证的栈/容量变更，HAL/SDK分配仍存在。上游BUSY-ramp及SDK锁/flash/USB时延未解决，未建立硬实时或实物验收。

## ADR-016 - 备份门槛与采集证据契约

ACCEPTED2026-11-13，Iteration013。firmware/native及53输入与012逐字节一致，无架构/协议/PHY/watchdog/库改动。流程/软件准备不等于实物验收；硬件/布线/授权、ERR-021及controlled fixture保持阻挡。无radio的合法角色仍先init LLCC68；单MCU持久性用Gateway暂存、radio物理缺席、ROM私有同板备份/恢复。无备份不擦/覆盖配置，secure/encrypted/不兼容layout另审查。ERR-023 SDK可在Runtime前格式化NVS，仅记录并设backup gate，不改SDK。

Capture schema2保留pair/status-only，增加单板、DTR/RTS开口意图（不保证无reset）、time/offset journal、hash/碎行、有界metadata、初末状态/中断错误结果。13 fake-port测试针对复现的false-success和证据缺口（ERR-022），不是新增固件覆盖。末status/tail尽力，缺snapshot/歧义就阻挡，file hash不能消除host读取前丢失，私有备份/身份须审核后方能发布。

CSV使用关闭HELLO cohort，区分A/T/R/ACKstart/done/C；A含启动失败，PDR以R交完成T，分母0/关联未知保留N/A。host观察时间/firmware transaction_us不是实测RF。正常>=200完整HELLO、干预和注入另跑，不虚构/覆盖历史实物记录。

## ADR-017 - Iteration013 合并后的 canonical main 基线

2026-11-13 按用户明确要求接受。通过 PR #3 将已核实 e431e3f8ffd6e2d95dc126bb68e8231723a13c4d 及011/012历史用普通 merge commit 合入 main。初始 main5bc607cd1a86e5d86ff0fc95ba7a3cd31159b861 独有两个合并记录，但其 tree 与共同010祖先相同；无冲突候选 tree 等于013。保留双亲历史、全部历史分支和既有记录；本次仅新增整合文档与实际验证日志，不改生产/测试/工具输入。

成功合并后 main 为规范开发基线，后续分支从最新 main 开始。合并前 ESP32、290 native 和13 fake-serial capture 全部重跑通过，最终核对 merge tree/输入。固件0.2.0-alpha.1、协议1、NVS schema1/namespace/key/24-byte blob、RadioLib7.8.1、固定PHY及暂定pins相对013不变。保留既有011/012修正，不新增功能；不声称实物验证，不 squash/rebase/强推/删除历史分支。

## ADR-018 - 单一Heltec V3.2 HF生产目标

2026-11-17客户端日期接受，Iteration014。用户在原audit-only附件后明确授权立即实施、保留工程历史，并要求push/普通merge。只保留Heltec WiFi LoRa 32 V3.2 HF活动目标，替换adapter/environment，不保留双生产目标；历史记录/分支不删改。

安装平台55.03.311已有官方板定义，无需升级。S3FN8/SX1262、Radio GPIO8–14、DIO3 TCXO1.8 V、DC-DC；RadioLib7.8.1 begin已设DIO2切换。保留Driver header/CRC重设、全部状态/错误策略。CDC_ON_BOOT=0选择CP2102/UART0，board自带USB_MODE不等于启用CDC。OLED/Vext/电池功能不做；36低有效、37高使能仅保留资源。

固件0.2.0-alpha.1、协议1、NVS namespace/key/schema/blob、app/codec/session/driver策略和15行main不变，driver标签改SX1262。保留915 MHz/10 dBm/固定PHY，Moxon为设计基线，未捏造匹配/gain/RF。ERR-021继续开放，不改第三方库/watchdog，不做TDMA/ADR/应用集成。

实际adapter通过有界测试专用SPI/RadioLib调用记录器编译，原290保留、新增12；只有旧driver标签断言更新。首次fixture重复声明失败保留，修正后302和capture另13全部通过。测试不证明真实chip/IRQ/TCXO/DC-DC/RF。单板radio也集成，操作前接RF终端，先同板ROM私有备份，不跨MCU恢复完整镜像。


## ADR-019 — 当前合同与仅主机调度研究

2026-11-18，Iteration 015 接受。AGENTS 精简并链接规范 PROGRESS、模块归属、验收与
历史记录；CODEX_START_PROMPT 明确归档，当前进度与历史快照分开。小型 checker 从
生产/配置读取版本、板环境，检查选定当前文档链接/状态并排除历史，不永久固定测试数/SHA。

新增 Python 标准库 airtime/预留预算工具和一份双语 TDMA_FEASIBILITY。未知时间保持
显式，ACK 包含完整头/metadata，retry 每轮包含 ACK；结果仅分析假设。不激活预留
消息、scheduler、bitmap/retry/ADR，不改版本/生产策略。表征八 session 缓存，不扩容；
按 admission/schedule 维护状态留给 M4。ERR-021 无已证实缓解而继续开放，历史记录保留。
仅发布指定分支/PR 供审查，不自动合并规范 main。


## ADR-020 — 可选板载 OLED 诊断

2026-11-19。保留原 V3 环境作为关闭 OLED 的参考，候选环境沿用 board、版本、RadioLib、
PHY 和 NVS 布局。使用框架自带 Wire 和项目内 SSD1306 命令/字形，无需引入 Heltec 库或
全像素 framebuffer。控制器/地址和 variant alias 有 V3 参考，V3.4 电路及 RF SKU 待测。

Esp32Firmware 持有显示。Runtime 启动 Vext/复位，在 radio、应用和串口服务后传入只读
快照，每次处理一段变化页，TX、Client 等 ACK 及重启期间暂停。I²C 失败停止更新并记录
一次。Wire 使用 SDK 锁并分配缓冲区，请求时限与实际延时分别记录。遥测分别统计 ACK
开始/完成，接收指标保留有效位，计数按 2^32 回绕、重启归零，单调时钟判断新鲜度。
保留协议字节和 schema 1，审批前不更改研究频点。M2 仍需实物证据。

## ADR-021 — 独立 v2 研究镜像并恢复固定 PHY

2026-11-20。默认和 OLED 模式继续使用 v1，单独的 PlatformIO 研究镜像使用 v2。
两种镜像继续使用原 NVS 角色和 schema 1，分别校验各自的线格式，均使用固定 SF7 与
同一无线驱动。v2 以实际处理 Beacon 完成事件的时间为锚，按授权载荷计算一个 Client
的时隙。收到零位或等不到有效反馈时，可在下个分配时隙重发同一 DATA 字节。正反馈须
核对 Client boot ID 和序号。按用户确认的预算，初次发送加最多三次重传。

恢复用户确认的 10000 ms 上报默认值和 M2 ACK 超时，已有 NVS 周期继续生效。
v2 的反馈窗口在该时限内。恢复请求 22 dBm，RadioLib `begin()` 保留 60 mA 后明确设置
140 mA 高功率 OCP。PA 限流不能用于推断板卡输入电流。V3.4 继续以 V3.2 为电气参考。
实际功率和试验保护时间需要实测，ADR 仍待实施。

## ADR-022 — 按实际长度授权及共享重传

2026-11-20。保留 v1、v2 线格式，新增独立 v3 环境。Gateway 的 Beacon、授权及反馈
允许组播，请求和 DATA 由 Client 单播。名单最多八个 Client，按实际请求长度授权，
名单顺序决定时隙和位图索引。应用提交复制到有界缓冲，Gateway 回调同意后才设正反馈。
每轮最多四个共享重传时隙，供欠缺位置使用。丢反馈时等待新授权，累计位图可恢复确认。

默认上报 3000 ms、M2 ACK 超时 1000 ms，已有 NVS 值继续生效。v3 以 1000 ms 为目标，
按名单最坏载荷计算周期，上限 10000 ms，50 ms 保护值仍需实测。v2 保留独立的 10 秒反馈
预算。两种研究镜像均固定 SF7，PHY 协调切换须另有版本、生效边界及回退协议。

## ADR-023 — v3 无线活动结束后刷新 OLED

2026-11-20。保留 v3 带屏和无屏镜像。OLED 使用经过协议校验的只读遥测。运行时先
处理无线和串口，只在帧尾空闲、无待处理 IRQ 时刷新。Client 自身完成后仍保护其他节点
的 DATA、反馈和重传窗口。没有可用 Beacon 锚点时继续监听。配置模式可独立显示。

每步预留 10 ms，另在下一 Beacon 前保留半个无线保护间隔。若实际步骤超出 10 ms，停止
显示服务直至重启。保持原 v3 时序和帧格式。Wire 超时及主机测试不能确定实板上已开始调用的时延上限。

## ADR-024 — v3 保留一个固件构建目标

2026-11-20。按用户要求移除独立的无屏 v3 ESP32 环境。带屏环境直接继承 Heltec 基础板卡，
保留 v3 与 OLED 构建选项。两套 v3 主机测试继续分别验证带屏和无屏运行路径。以往构建
记录保留当时存在的目标与结果。

## ADR-025 — Client 先显示开机状态再监听 Beacon

2026-11-20。无线初始化成功后，v3 OLED Client 在无线待机期间最多用 400 ms 绘制
第一幅 WAIT 画面。主循环仍处理串口。屏幕就绪、报错或超时后立即开始监听。
启动后继续使用原有帧尾刷新规则，Gateway 的 Beacon 调度保持原样。

## ADR-026 — v3 OLED 完成整页后再开始计时

2026-11-20。整页画完后至少停留五秒。先画新页正文，再更新标题，分段刷新从上一次
停下的位置继续。自动计算 OLED Gateway 周期时，若未超上限，在无线预留后增加
150 ms。默认名单周期由 6516 ms 变为 6666 ms。相对无线时隙、保护时间、帧格式和
持久配置保持原样。每步仍检查待处理 IRQ、I²C 预算与下一次 Beacon 的时间。

## ADR-027 — Gateway 确认位图发送完成后才开放重传

2026-11-20。在上一轮反馈收到 TX_DONE 前，下一轮接收位图保持清零。完成事件须与帧
及重传轮次匹配，并在首个重传时隙开始前或起点处理。后续位图仍可累计确认，沿用现有
无线事件和 v3 线格式。

## ADR-028 — v3 搜索 Beacon 时保持诊断显示

2026-11-20。保护活动时隙和下次预计 Beacon 接收完成后 25 ms。过期时隙不可授权
Client 发射。搜索时保持接收，每个 OLED 步骤之间检查待处理 IRQ。收到新的有效 Beacon
后恢复时隙保护。Gateway 在 Beacon 或授权发射失败后保留可能发生对端活动的时段，
再使用剩余帧尾更新显示。旧会话标识继续用于重放检查。

自动计算周期且不超过 10 秒上限时，保留 250 ms 显示余量，默认周期为 6766 ms。
显示故障后等待至少两秒，在允许的窗口内复位重绘。Wire 已初始化时只复位屏幕，
保持 Vext 供电且不重建总线。v3 线格式仍最多支持八个 Client，70 节点需要调整容量与控制帧格式。

## ADR-030 — 区分无线完成时间与发射启动时间

2026-11-21。DIO1 首个边沿由 ESP 计时器记录，主循环在短临界区内取出时间戳。
只有引脚电平可用时采用轮询入口时间。v3 以完成时刻校验接收并同步 Beacon 和授权，
发射仍按当前时间判断，避免过期时隙发送。开发名单为 Gateway 1 和 Client 2–9。

## ADR-031 — 默认多 Client 镜像与离线 ADR

2026-11-21。默认 v3 镜像包含板载屏幕，同时保留 v1 和 v2 对照构建。最后一轮位图成功
后记录各授权节点的上行结果。离线 SF 建议使用实验给出的阈值和滞回参数。空口保持 SF7，
等待控制协商、恢复方案和切换耗时实测。

## ADR-032 — 共用控制 PHY 和当帧 DATA SF 授权

2026-11-22。走测使用独立的 v4 线格式，控制帧固定 SF9。Gateway 在 Grant 中将 DATA SF
与帧号和 Client boot ID 绑定。DATA 及其重传使用同一 SF。Client 在后续请求中回报最近确认
的帧号，Gateway 须收到同 SF 的回执并观察到稳定的首轮交付后才锁定。Client 在 SF9 上重入，
PHY 状态只保存在内存。保留固定 SF 的 v3 对照，NVS schema 1 不变。

按八个 Client 的最大载荷预留时序，每轮共用四个重传槽。升 SF 先检查预算，降 SF 试用期间
保留原配置以便退回。初始周期 15 秒，时隙间隔 80 ms，提前 20 ms 切换，帧尾预留 300 ms。
分别测量切换到 RX 和包交付，使用一个移动 Client 和其余固定 Client 验证实际影响。

## ADR-033 — 八节点测试载荷和时序记录

自适应测试名单使用 16 B 上限，足以承载 8 B 示例。八个 Client 全部使用 SF9 时，
除 300 ms 帧末预留外还有 0.916064 秒余量。24 B 时仅余 0.096864 秒，64 B 时只有两个
节点可用 SF9，其余为 SF7。保留空口 64 B 上限、协议版本、NVS schema 和 PHY。
固定 SF 镜像仍公布 64 B 上限。

即使 Gateway 检测到帧时序故障，也记录交付和接收时间。只有位图在接收时间窗内发送完成，
且在下一 DATA 轮次开始前处理，才开放重传。时序异常帧仍保留在采集中，但不参与 ADR。
保留四轮累计 ACK，使 Client 能从前一轮 ACK 丢失中恢复。测量开销后再试验其他收尾规则。

## ADR-034 — 显示实际 DATA 的 SF，区分调度异常与射频丢包

走测范围维持 SF7–SF9。屏幕刷新前无线电通常已切回 SF9，因此各页显示 Client 最近一次
DATA 启动发送或 Gateway 最近一次有效 DATA 接收使用的 SF。若 Gateway 在切换提前量内
未确认接收就绪，该时隙也未收到有效包，则保留交付记录，跳过该 Client 本帧的 ADR 更新。
对照试验只更换 Gateway 镜像，将 DATA 固定在 SF7，控制交互和重传预算一致。通过同条件
测量判断 ADR 对交付率的影响。

## ADR-035 — 在预算内为 DATA 时隙分配 SF10

控制交互继续使用 SF9，DATA 可按 Client 分配 SF10。BW125 的 SF10 适用现有空口
时间公式和发送期限。Gateway 升档前仍会为完整名单及最长的重传时隙预留预算。
从 SF10 试降到 SF9 时，锁定前保留 SF10 的额度。暂定平滑 SNR 门限为 −8.5 dB。
空口版本改为 5，使新旧镜像混用时在版本校验阶段停止接入。PlatformIO 默认构建走测用
自适应镜像。

## ADR-036 — 走测断联后恢复上次确认的 SF

相隔四个帧编号后释放离线 Client 的较高 SF 空口预留，同时在 RAM 中保留其会话、上次
交付标识及恢复 SF。下一次有效 Request 可回报上次 ACK，Gateway 按当前预留重新计算所需
预算。较低 SF 试用只有成功锁定后才会降低恢复 SF。Gateway 或 Client 更换会话时清除记录。

同一 SF 最近三条有效记录中有两次首传失败时考虑升档，重传成功也计为首传失败。降档后
首传失败或六次首传均无匹配回执则恢复此前 SF。屏幕区分 Beacon 丢失、Grant 缺失和本地
发送故障。DATA 仍须先收到 SF9 Grant。

## ADR-037 — 自适应现场配置使用 32 字节合成 DATA

样本生成器发送 32 B ASCII 记录，内容包括节点 ID、样本序号和固定消息。新样本入队时
序号递增，重传沿用原载荷与包标识。自适应名单的每个位置预留 32 B，沿用 15 秒周期、
PHY、空口格式和 NVS 格式。仍广播 16 B 上限的旧版 Gateway 无法为新样本分配时隙。

按 32 B 样本计算，其余节点均为 SF7 时最多可安排五个 SF9 或两个 SF10 节点。
继续按完整名单核算预算，并在扩大名单前实测较小的时序余量。

## ADR-038 — 分别评估丢包证据和 SNR 余量

继续默认使用 Legacy，构建时可选择 EWMA 或局部线性 Kalman。两种实验规则优先使用
有效 Request 的 SNR，缺失时用已接受的 DATA SNR 换算到同一尺度。切换 SF 时保留估计，
更换会话或离线状态到期后重置。沿用现有帧校验、空口预算和回退流程。

同 SF 重传成功的权重低于全丢。连续四次全丢可不受余量限制请求升档。待现场数据
能区分突发共同干扰和多个节点同时衰落后，再评估全组过滤。门限与信道模型均待实测核对。

## ADR-039 — 核对 DATA 全丢的条件并限制试用期限

2026-11-23。替代 ADR-038 中高余量下的强制升档规则。收到有效 Request 只能确认上行控制，
无法确认 Grant 已下达或 Client 已发出 DATA。三种规则均要求 Request 余量有效且低于升档
门限，才将 DATA 全丢计入。另行记录同 SF 重传成功。默认继续使用 Legacy，升档须符合完整名单的预算。

降档试用按帧编号计时，与成功计数上限和是否有有效记录无关。最迟可在期限帧内确认回执。
试用质量下降时提前回退。离线节点继续按已有规则释放预留。

参数修订号为 2。检查分数门限是否可达、滞回是否为正、有效门限顺序以及估计器输入。
保留当前数值等待现场标定。测试策略门限的敏感性时固定独立的解码曲线，且各规则的遮挡
试验均从同一 SF 和清空的状态开始。空口 v5、PHY 和 NVS schema 保持兼容。

## ADR-040 — 在名单预算内搜索可用的 DATA SF

2026-11-24。常规升档继续使用余量规则。同一已分配 SF 连续三条有效记录全丢后，
三种规则都可试用更高 SF。已获授权的候选 SF 仍全丢时再升一级，候选值须有 ACK 回执才能保留。
预算不足、最高 SF 仍全丢或试用到期时释放额外预留，并等待六个帧编号再搜索。
试用期限沿用降档试用的六帧回执期限。

同一会话离线后，若冷却时间结束，可试用最近一次成功收到 DATA 却缺少回执的较高 SF。
新会话仍清除历史候选值。分配必须符合完整名单的预算。八节点 15 秒配置继续使用 SF9 控制，
因为 SF10 控制会耗尽安排一个 DATA SF9 节点所需的空间。策略参数版本为 3，射频门限仍待标定。

## ADR-041 — 分别记录各 Client 的首传接收情况

2026-11-24。保留帧的端到端时序状态供日志分析。如果已确认按分配 SF 开启 RX，
但首传未收到 DATA，单独记录首传丢失。首传时隙内的本地无线故障使该观测失效；
其他时隙或后续反馈的异常不影响它。部分观测可用于限时恢复搜索，不能用于常规余量
判断或稳定锁定。

恢复历史沿用现有的窗口长度和丢失门限。符合条件的交付在窗口中记零，因此间歇性丢失仍可
触发试用，无需为单个 Client 设置特殊规则。所有 Grant 仍须满足完整名单的预留，试用
仍须匹配 ACK 回执。策略参数版本为 4。

## ADR-042 — 所有 DATA 升档先使用临时预留

2026-11-24。常规升档与首传丢失窗口触发同一个限时试用流程。已授权的候选 SF
仍未收到 DATA 时逐级尝试。试用被拒、到期或最高 SF 仍未交付时，回到试用前的 SF，
释放额外空口时间。继续使用完整名单预算、帧期限和冷却期。

在验证 Request 时确认试用。回执须匹配同一 Client 会话中最近收到的 DATA 帧，
并且须在本次试用中使用候选 SF 交付。之后无关的时序故障不会撤销该确认。
策略参数版本为 5。RSSI 用于现场诊断，继续采用现有的 SNR 和交付条件，无需固定 RSSI 门限。

## ADR-043 — 按可用空口时间轮换登记节点

状态：已在可选的空口 v6 研究配置实现。

保留八位位图和八项活动组。网关沿最多 128 个确定 ID 的登记表推进游标，
按载荷上限和预留的 DATA SF 选取能容纳的最长连续分组。放不下的 ID 排在
下一组首位。尝试发送信标后，即使 TX 失败也推进游标和帧编号。射频正常、
参数固定时，每个节点每轮获得一次机会。漏收信标和 DATA 会拉长交付间隔。

网关按登记 ID 保留 ADR 状态，以各客户端自己的服务机会计时。回执仍使用
空口的网关帧编号。重试优先级随组内首个客户端的服务次数推进，避免固定的
轮换长度反复产生相同的首轮重试位图。默认对照继续使用空口 v5。

安全仍是发布条件。使用同一帧预算对比网关签名和逐客户端标签。核对凭据
生命周期、认证新鲜度与密码运算时序后，再分配安全版本的空口版本号。
空口 v6 仍为明文。参见[认证与容量分析](SCHEDULED_LINK.md#rotating-schedule)。

## ADR-044 — 为控制帧签名并在 Grant 中确认新鲜度

网关控制采用 P-256 签名，客户端独立密钥用于 Request 的 HMAC 与 DATA 的
AES-CCM。两类密钥采用不同 HKDF 标签，DATA 密钥绑定新纪元与完整挑战值。
发送 DATA 前检查已签名的 96 位挑战回显，重传复用密文。保留内层 96 B，
按 237 B 最大外层帧核算。

离线生成凭据，安全角色使用独立命名空间。重启后通过新握手恢复新鲜度。
恢复备份后重配所有活动板以撤销旧信任。硬件回退防护、时序和射频仍待验收。

v7 通过 RadioLib 准备 TX 包，再执行带超时的 SetTx，跳过单独的无界 PA 等待，
保留 SPI 调用与 Heltec 射频开关配置。

## ADR-045 — 为签名控制帧单独分配时间

网关实测签名耗时超过对称密码报文的发射窗口。签名控制帧采用 220 毫秒
发射窗口，Beacon 和 Grant 预留 240 毫秒完成延迟。从两者的实际完成时间起，
给客户端 340 毫秒处理时间。重试以 ACK 预计完成时间为基准，预留 580 毫秒
以包含延迟与处理。Request 与 DATA 仍使用 60 毫秒窗口。认证帧头的调度
修订版更新为 2，拒绝混用两套时序。两种角色同时更新，可使用原有帧布局、
射频配置与 NVS 凭据。

## ADR-046 — 通过标准串口发送一条安全测试报文

已配置的 v7 客户端可用 `probe` 进行台架测试。该命令通过正常应用缓冲区
排入一条固定 32 字节报文，遵守背压和认证流程。正常运行等待应用数据。
`status` 报告调度修订版、队列和自动样本状态，便于区分旧固件、信标搜索与空队列。

## ADR-047 — 使用射频完成时间恢复反馈处理

认证和应用交付确认分别处理。验签前按报文轮次检查窗口，随后按射频完成时间跳过
到期轮次，才能应用已认证的位图。缺少反馈时不能推断重试授权。固件版本标为
`0.2.0-alpha.2`，配置指南同时记录安全调度修订版与空口版本，便于核对镜像。

## ADR-048 — 在无线电边界检查时限并持续恢复接收

通过 `RadioTransport` 将 v7 时隙的绝对发射时限传给 SX1262 适配器。准备报文
前后核对时限，过期则跳过 SET_TX。此时驱动回到空闲，状态机可恢复监听或等待
之后的重试。保留现有 PHY、v7 调度修订版 2、帧布局和 NVS 记录。

将无线电完成时刻与主循环处理时刻分开。软件发射超时后，只有 IRQ 在当前发射窗
内捕获，且芯片报告 TX_DONE 且无超时标志，才确认发送完成。v1 在取得硬件时间戳时
使用 HELLO 与 ACK 的完成时间判断原有一秒窗口，仅有 DIO1 电平时仍用主循环时间。
任一角色遇到暂时性接收启动失败时，继续按原间隔重试，直到恢复或受控关闭。

## ADR-049 — 分开处理固件更新与首次安全配置

已配置且采用标准布局的未受保护 v7 板卡使用普通 PlatformIO 烧录更新。新板可在一次离线运行中生成
NVS 镜像。获准的手工流程仍可使用 CSV。安装工具比对板上的分区表和 app0 与安全构建，拒绝受保护的
芯片或已有数据的 NVS，写后回读成功才提示复位。写入须明确指定端口和 `--apply`。此次仅变更主机工具，
空口 v7、调度修订版 2 和配置结构 1 保持不变。LoRa 加密不保护 NVS 中的静态凭据。

## ADR-050 — 安全测试无需串口命令即可启动

标准安全固件在已配置的客户端启用现有的 32 字节样本生成逻辑。发射仍须通过已验签的 Beacon、
经过认证的时隙授权和原有的 15 秒调度。保留手工命令，应用自行提交时可选用
`ADAPTIVE_LORA_SECURE_APP_ONLY=1`。客户端屏幕分别显示信标同步和上次已验证交换的时间状态，
保留两个超帧的阈值与分组等待提示。空口协议、PHY 和凭据均保持不变。

## ADR-051 — 代理工作规则移至 docs/agents

AGENTS.md 保留为每个代理都会加载的简短契约，详细规则移至 `docs/agents/`：固件规则、验证与记录、
写作与结论、多代理协作、待办事项和集成提示词。CLAUDE.md 导入 AGENTS.md，使 Codex 与 Claude 遵循
同一契约。已归档的 M0–M2 启动提示词移至 `docs/agents/archive/`，原正文不变。协议文档以普通集成说明
介绍载荷接口，并链接到提示词。

多个代理共同完成一次迭代时，由一个主代理分配迭代、ERR 和 ADR 编号，并独自编辑共享记录。修改
AGENTS.md 或 `docs/agents/` 的 PR 保持开放，由所有者审阅。仅修改文档时，至少运行一致性检查及其测试。
一致性检查新增代理文档中的链接、构建环境名称和 CLAUDE.md 导入检查。固件、空口、PHY 和 NVS 均无变化。

## ADR-052 — 网关会话开始时静默一个超帧

新的网关会话在启动时以及帧计数器续期后，先监听 $\tau_{\mathrm{frame}}+\delta$ 再发送第一个信标。客户端会沿用
原时隙表直至其结束，并在相同时长内把新会话的信标视为过期，因此这是使重启不发生冲突、并使第一个新信标
可被接收的最短等待。等待期间可刷新显示屏。该变更随 `0.2.0-alpha.5` 发布。空口版本、PHY、凭据和 NVS
均不变，alpha.4 与 alpha.5 板卡可以互通，alpha.4 网关仍立即发送信标。算法 1、两种语言的协议文档和设置
指南均已说明该规则。

## ADR-053 — 明文角色保存在项目自己的命名空间

明文角色记录改存于 NVS 命名空间 `alora_cfg`，与安全记录 `alora_v7cfg` 和 `alora_sec` 一致。键 `device`、
配置结构 1 和 24 字节数据块保持不变。固件不再读取原命名空间，因此由 `0.2.0-alpha.6` 之前镜像配置的板卡
会进入配置模式并关闭射频，直到重新设置角色。本决策取代 ADR-011 中关于命名空间的条款。已完成的日志和
Git 历史保留原字节，因为既有记录不改写。

## ADR-054 — 可复现的固件镜像与构建期轮换检查

固件环境在构建前运行 `tools/reproducible_build.py`。若未设置 `SOURCE_DATE_EPOCH`，它将该变量设为 HEAD
提交时间，因此同一提交、同一工具链的两次干净构建得到相同镜像。没有 Git 时保留编译时间。轮换构建断言
单个客户端以最大载荷和最高 DATA SF 也能放入一帧，从而排除轮换停在某个登记位置上的情况。该断言使用
单客户端预留时间的闭式表达式，主机测试将其与 `reservationUs()` 对照。所有源码、测试和工具文件都带有
SPDX 行，一致性检查负责核对。

## ADR-055 — 与工具无关的代理手册和受检查的状态台账

每个代理在规划或编辑前都按同一阅读顺序阅读：AGENTS.md、代理指南、项目背景页、状态台账、仓库地图、
本人角色卡、任务相关页面、最新记录和源码。角色属于会话而不属于工具。Codex 或 Claude 均可单独工作、
担任主管或负责一条工作线，使用相同的角色卡、任务说明、交接、审计报告和会话移交模板，工具说明位于
`docs/agents/adapters/`。主管分配编号，在合并前审计每个工作分支，并编写共享记录。角色和代理可在迭代
之间交换，也可在迭代中途通过已推送的分支、STATE 中的“In flight”行和书面移交说明交换。

`docs/agents/STATE.md` 记录当前版本、默认构建、最后的迭代、ERR 和 ADR 编号以及下一个可用编号。一致性
检查将其与 `VERSION`、`platformio.ini` 和各记录对照；若 `docs/agents/` 中的页面未列入指南、阅读顺序的
结构改变，或当前文档中的链接锚点无法解析，检查即失败。本决策扩展 ADR-051，不涉及固件、空口、PHY 和 NVS。

## ADR-056 — 单一固件镜像：空口 v7 加编译选项

自 `0.3.0-alpha.1` 起，源码树只构建一个固件镜像 `heltec_wifi_lora_32_V3_secure`，供网关和所有客户端
使用。它运行空口 v7 与调度修订版 2，最多登记 128 个客户端，每个 15 秒帧最多服务八个。空口 v1 HELLO/ACK、
v2 单客户端 TDMA、v3 固定 SF7、v5 固定名单和 v6 明文轮换镜像，以及它们的角色状态机、测试和主机模型
已移出源码树，仍可从 Git 标签 `v0.2.0-alpha.7` 构建，其结果保留在记录中。`PROTOCOL_VERSION` 和明文命名
空间 `alora_cfg` 停用。研究仍需的变体改为同一镜像的编译期选项，每个选项都在串口状态中报告，并在编译选项
页面中说明：ADR 规则、固定 SF7 基线、仅应用载荷的客户端、主循环看门狗以及 ADR-058 的 SF 实验。RadioLib
以 `RADIOLIB_STATIC_ONLY=1` 构建。PHY、内层编码、安全封装和 NVS 模式不变。本决策停用 ADR-053 的明文角色
命名空间。

## ADR-057 — 角色与凭据使用专用 `alora_nvs` 分区

角色记录（`alora_v7cfg`）和凭据记录（`alora_sec`）从默认 `nvs` 分区移到项目 `partitions.csv` 中位于
0x670000 的 20 KiB 专用 NVS 分区 `alora_nvs`。Arduino 内核启动时只初始化并可能格式化默认分区（ERR-023），
固件打开 `alora_nvs` 时不会擦除。两个 3.2 MB 应用分区和默认 `nvs` 的偏移不变，因此普通烧录会保留凭据。
安装工具只写入 `alora_nvs`，可覆盖旧分区布局留在该处的数据，覆盖已有 NVS 数据时需要 `--replace`；使用
`--from-default-nvs` 时，在确认两个命名空间都存在后复制 `0.3.0` 之前配置的记录。运行时仍不安装、修复或
生成凭据。NVS 加密与 Secure Boot 另行决定。

## ADR-058 — SF 策略实验采用可选编译选项

默认 SF 策略仍按算法 3 执行，使用交付窗口规则。三项调整作为编译选项供同条件对照实验使用：
`ADAPTIVE_LORA_REQUEST_SF_START` 使新会话或空闲后的会话从首个 Request 余量支持的最低 DATA SF 开始；
`ADAPTIVE_LORA_EARLY_DOWNSHIFT` 在三次而非六次首传成功后试用较低 SF；`ADAPTIVE_LORA_SF10_RETRY` 在
Request 余量支持 SF10 时，使 SF10 试用可承受一次丢失。策略参数新增明确的冷却期（仍为六次机会）和最高 SF
丢失次数，`params_version` 改为 6。在 128 客户端轮换模型的八个种子上，SF10 重试使每种规则的平均最大交付间隔变长，
仅略微降低交付窗口规则的 95 百分位，因此没有选项成为默认。只有同条件现场测试支持时才改变默认。网关在
`SCHEDULE_CONFIG` 中以 `adr_options` 报告当前选项。

## ADR-059 — 每个会话从接近所需的 SF 开始

轮换时每次评估相隔 45–60 帧的一轮，因此在静止浸泡测试中，网关启动后从 SF7 爬升最长需要 336 帧（ERR-095）。现在三条规则
缩短会话起始。ADR-058 的 Request 余量起始改为默认：新会话或空闲后的会话从 Request 余量不小于零的最低 DATA SF 开始试用。
若当前组的预算限制了试用的 Grant，由于下一组按该 SF 组建，试用在期限前保持目标 SF，不回退也不进入冷却期。会话首次交付之前，
若 Request 余量低于降档余量或缺失，一次有效丢失即开始爬升；余量充足时仍需两次丢失。在静止的 128 客户端浸泡测试中，种子
41–44 的所有客户端都在 232 帧内交付。在含移动客户端和遮挡的 24 小时轮换模型中，Request 余量起始少交付 1.3–4.2%，因此
保留 `ADAPTIVE_LORA_REQUEST_SF_START=0` 供移动部署使用。算法 3 列出这三条规则。提前降档和 SF10 重试仍为可选。本决策取代
ADR-058 中的默认设置。

## ADR-060 — 不依赖未标定 SNR 偏移的会话起始

默认策略保留三条会话起始规则，并把 ADR-059 的 Request 余量起始移出默认。若当前组的预算限制了试用的 Grant，试用在期限前保持
目标 SF，不回退也不进入冷却期。会话首次交付之前，若 Request 余量低于降档余量或缺失，`freshMisses` 次（一次）有效丢失即开始爬升。
这类会话中，Request 余量未确认的 SF10 丢失会让试用保持到期限，因为更低的 SF 从未交付成功。三条规则都不使用 Request 到 DATA 的
SNR 偏移来选择 SF。Request 余量起始会使用该偏移：在 24 小时轮换模型中它少交付 2.4–3.8%，因为起始 SF 高于需要的会话要等较慢的
降档才能回落，因此它恢复为可选项，且只用于尚未交付过的会话。在静止的 128 客户端浸泡测试中，所有客户端都在 321 帧内交付，
24 小时模型的交付变化为 −0.6% 至 +0.0%。本决策取代 ADR-059。

## ADR-061 — 主循环看门狗在启动流程结束时启用

固件在启动流程结束后才把主循环任务加入任务看门狗，所有路径都如此。启动流程只包含有界步骤，但无线芯片无应答时，RadioLib 的芯片探测
时间超过 5 秒超时。若看门狗在启动流程中已经运行，这类板卡每次上电都会复位，失败的启动信息和控制台都无法看到（ERR-098）。看门狗
仍覆盖每一次主循环，包括 ERR-021 中的发射启动等待。编译选项、默认值、超时时间和 `loop_watchdog` 状态字段均不变。本决策细化了
ADR-056 中的看门狗。

## ADR-062 — 保证矩阵页面，以及主机测试中的 `Preferences` 适配器

`docs/en/ASSURANCE.md` 记录需求追溯、各领域的就绪度、定性失效模式表和技术债务登记。它把写作指南中的证据标签归并为五个证据等级：
HOST VERIFIED、SIMULATED、HARDWARE VERIFIED、FIELD VERIFIED 和 NOT VERIFIED。与工程记录一样，该页面只有英文版，一致性检查会核对其链接。
主机测试环境现在也构建 Arduino `Preferences` 适配器，使用拒绝固件构建的主机替身，因此 ERR-023 的分区标签在适配器层面得到测试，
不再只依靠设计保证。固件源码不因此改变。

## ADR-063 — 在角色记录架构 2 中配置射频、载荷与负载类型

信道频率、发射功率、载荷上限和客户端负载类型从编译期常量和编译选项移入角色记录架构 2（32 字节）。`include/board_profile.h`
保存所有板卡事实，并限定射频取值：902–928 MHz 且信道两侧各留半个带宽，发射功率 −9 至 22 dBm。调制、时隙表、加密时间预算、
帧与缓冲区大小以及 ADR 参数仍为编译期不变量，因为空口时间、内存上界和空口约定依赖这些值。固件仍按文档中的默认值读取架构 1，
启动时从不改写。保存时写入架构 2 并逐字节核对回读。更新的架构或任何超出范围的值都会使无线芯片保持关闭。网关仍在签名信标中
公布其上限，因此空口 v7 不变，且已验证 64 字节以内的每个上限都能调度全部登记位置。`ADAPTIVE_LORA_SECURE_APP_ONLY` 现在只选择
默认负载类型。配置工具根据部署配置文件写入记录，其中频率和功率没有默认值，一致性检查把工具的限值与头文件绑定。ADR-053 和
ADR-057 的 NVS 键、命名空间和分区不变。本决策细化了 ADR-056。

## ADR-064 — 由包含关系图检查的模块分层

固件模块分为 config、protocol、settings、radio、diagnostics、app 和 entry 各层。包含关系只向下指向，模块图无环，SDK 和板卡
头文件只出现在适配器和组装入口中，SF 策略只包含其参数。`tools/test_architecture.py` 在每次运行 Python 测试时检查这些规则。
载荷结果类型移至 protocol 层，`include/payload_config.h` 被删除（ERR-100）。现有接缝保持不变：`ConfigStorage`、`RadioHardware`、
`RadioTransport` 和 `PayloadPort`。

## ADR-065 — 区域射频配置文件管控每一次发射

角色记录架构 3 指定 `include/regional_profiles.h` 版本化表格中的一个区域射频配置文件及其修订号、天线增益、馈线损耗和声明的频段滤波器。
固件检查频段与板卡射频版本、固件无法履行的跳频和载波侦听义务、每项限值的证据、信道边缘和带宽、网关频段滤波器、各角色的传导功率和
EIRP（含 1.0 dB 暂定余量），以及驻留和占空比限制。没有配置文件、修订号未知或过期、或任一检查失败的记录都使射频保持关闭并报告原因。
含未核实限值的配置文件绝不允许发射。架构 1 和 2 的记录仍可供控制台读取。没有全局默认配置文件；印度尼西亚 LPWAN 规则只是促成这一
体系的例子。每项限值在 `tools/regional_profiles.py` 和射频配置文件页面中注明官方来源，一致性检查比对两张表。这些检查执行所列限值，
并不构成法规合规证明。本决策细化了 ADR-063。

## ADR-066 — SET_TX 之前统一核算空口时间，启动时整额计入，并检查可行性

`include/lora_airtime.h` 计算 SX1262 参数空间内的 LoRa 空口时间，并取代原有闭式公式而不改变任何时隙表数值。`RadioDriver::transmit`
在 SET_TX 之前询问唯一的 `AirtimeAccountant`，因此信标、请求、授权、DATA、位图、重传、恢复和控制台探测都计入；被拒绝的发射不会触及
射频。计时器使用只会多计的滑动窗口，退还过期的发射，并计入实测超时和 TX 超时。复位会丢失记录，且没有时钟能在断电后保持，因此计时器
在启动时按整窗限额计入：在 1 h 占空比下，任何复位后板卡等待 3656.25 s。网关在信标前预留整帧，客户端在请求前预留整个交换。网关启动时
拒绝帧超出配置文件规则的网络，容量模型拒绝不可行的部署。实际发射时间、预留发射时间和时隙表时间分别报告。

## ADR-067 — 交付阶段、有界应用队列与记录级幂等

固件分别报告四个交付阶段：射频接收、认证接收、应用接收和持久保存。网关的 `PayloadPort::Sink` 返回 `REFUSED`、`ACCEPTED`、
`PERSISTED` 或 `DUPLICATE`；ACK 位以及客户端的 `ACCEPTED` 表示应用已接收而非已存储，因为空口 v7 没有持久化字段。布尔型接收函数
保持原义。`PayloadQueue` 提供最新值、有序和存储转发三种策略，深度 1 至 8，明确的队列满结果和溢出计数，并提供由应用实现的
`RecordStore` 持久化接口。`RecordFilter` 在网关上按客户端数据流在 32 个序号窗口内抑制重复记录。链路仍为每个客户端保留一个样本，
且从不自行重发。应用格式以及现场总线、MQTT、HTTP 或数据库代码不进入核心。

## ADR-068 — 运行恢复：重启保护与射频监管

运行恢复与实验性 SF 策略分开。`RestartGuard` 在默认 `nvs` 分区的新命名空间 `alora_rst` 中保存两份复位记录，从不放在 `alora_nvs`：
丢失记录只会取消退避。连续第三次异常复位起，射频等待 30 s，逐次加倍至 15 min，控制台保持可用；上电复位从不保持；正常启动不写入。
`RadioSupervisor` 在 RadioLib 检测期间暂停循环看门狗（ERR-098），对故障射频进行有限次数的重启，随后报告 `RADIO_DEGRADED` 并每
300 s 探测一次。射频重启保留空口时间计时器，因此既不重新开放也不重复计入额度。`HEALTH`、`DELIVERY` 和 `QUEUE` 行报告状态。
网络只有一台网关，没有冗余或高可用。

## ADR-069 — 信标格点与信标新鲜度（调度修订版 3）

网关会话的第 N 帧对应格点 first + (N − 1) × 15 s；即使空口预算推迟该帧或没有可容纳的分组，帧号仍在
每个格点递增。网关在格点前 220 ms 签名信标，并在格点后 60 ms 内开始发送。客户端仅当本会话或已确认
会话的信标起始时间落在由该会话上次接受的信标预测的格点 ±（80 ms + 间隔的 100 ppm）之内时才接受，
并在验签之前检查，因此事后重放的漏收信标最多使其时隙表偏移该界限（ERR-103）。一小时内未接受信标时
锚点失效，超过假定 100 ppm 的时钟误差不会使客户端更长时间无法入网。对尚未被 Grant 确认的会话，
Request 按 1 至 16 个周期退避，限制较早会话的重放信标所能消耗的资源（ERR-105）。因空口预算推迟的帧
改为等待下一个格点，不再每 1 s 重试。空口 v7 字节不变；调度修订版 3 使修订版 2 的板卡无法加入网络。
漂移界限尚未实测。

## ADR-070 — 按 DATA SF 发送 Request，并为沉默位置开放 SF10 请求时隙

DATA SF 为 SF10 的客户端以 SF10 发送 Request，使 Request 具有其 DATA 的余量（ERR-102）。信标在字节上限
的第 7 位标记此类名单位置，网关在 SF10 上监听该请求时隙，所有时隙计算使用各位置的 Request 空口时间。
连续两个轮次没有有效 Request 的登记位置也获得 SF10 请求时隙，收到请求后保持八个轮次，使只能以 SF10
到达的客户端可在原有 SF 策略逐级上调期间入网。帧周期固定，这些时隙只占用选择器预留的时隙表时间；客户端
按 SF10 Request 预留空口时间，因此在 `ID_920_923` 下单个客户端在 32 B 时的服务间隔由 400 s 变为 450 s。
Beacon、Grant 和位图仍为 SF9。未采用 SF10 控制帧和把 DATA 限制在 SF9：前者使网关每帧控制空口时间增加
81 %，后者失去 SF10 的抗衰落余量。

## ADR-071 — 网关会话编号与客户端保存的会话下限

每个网关会话从 `alora_nvs` 中的 `alora_ses/gateway` 取下一个编号。网关在首个信标之前保存该编号并回读校验，
再把它作为启动 ID 发送。客户端把通过 Grant 确认过的最高网关会话号保存到 `alora_ses/floor`，并在验签之前拒收
编号更低的信标，任一方复位后依然如此（ERR-105）。保存失败、记录不可读或计数耗尽时，网关不开始会话，射频保持
静默；客户端保存失败时在 RAM 中保留下限，并记录 `floor_write_failed`。旧板卡没有 `alora_ses`，读取结果为 0，
因此无需迁移步骤。使用 `--replace` 安装会清除该命名空间，因此在现行代次下重新安装网关时，须用
`--gateway-session-floor` 指定客户端报告的最高 `session_floor`。网关每个会话写入一次，客户端每遇到更新的会话
写入一次。从未确认过会话的客户端仍会以 ADR-069 的退避方式响应任何会话的重放信标。

## ADR-072 — 凭据代次清单与安装工具的谱系检查

`secure_provision.py` 在镜像旁写出 `generation.json`：代次的公开名称（对其 16 B 值做 SHA-256 后的前 8 字节）、
序号和祖先、已撤销与有效的客户端 ID、网关会话下限以及每个镜像的 SHA-256，不含任何密钥材料。`--previous`
把新代次接在上一代次之后并沿用其撤销记录；只有 `--reinstate` 才能解除撤销。安装工具按清单核对镜像，读取板上
已有的凭据记录，拒绝并非其后代的代次以及重新登记已撤销位置的网关镜像，除非运维人员指定 `--allow-unrelated`
或 `--allow-reinstate`。`--legacy-image` 用于安装清单出现之前生成的镜像。固件在 `SECURE_PROFILE` 中以
`generation` 报告代次名称的前 4 字节。这些检查只覆盖安装工具路径；在 Secure Boot 和闪存加密关闭时，直接写闪存
仍可能恢复较早的代次。

## ADR-073 — 不启用不可逆硬件功能的安全基线

固件在为 CTR-DRBG 播种之前检查启动熵：若某字节连续重复超过八次，或某个值占据超过一半长度，射频保持关闭。
已知答案测试覆盖 RFC 6979 P-256 ECDSA、RFC 4231 HMAC-SHA-256、RFC 3610 CCM 和 RFC 5869 HKDF，带种子的模糊
测试套件 `test_fuzz` 覆盖射频、控制台和闪存输入的所有解析器。构建平台固定为已记录构建所用的 pioarduino 发布
URL（ERR-107）。Secure Boot、闪存加密、NVS 加密、防回退、禁用 JTAG 和安全下载模式保持关闭：每项都会不可逆地
烧写 eFuse，需要项目负责人决定并先在可报废板卡上试验（H12）。退役时擦除整片闪存，包括 core dump 分区
（ERR-108）。威胁模型、安全策略和安全部署检查表记录了剩余风险；本项目不声称符合 IEC 62443。

## ADR-074 — 研究阶段不启用不可逆的硬件安全功能

项目负责人于 2026-12-10 决定：研发期间本项目的任何板卡都不写入 eFuse，不启用 Secure Boot、使用 eFuse 密钥的
闪存或 NVS 加密、应用防回退、禁用 JTAG 或安全下载模式，备用板卡也不例外。每项都会不可逆地烧写 eFuse，并可能使
板卡无法再通过 USB 重新配置，代价是整块板卡。智能体不得编写、执行或提议这些步骤。在项目负责人提出现场试点之前，
H12 和 H18 保持搁置。因此，接触板卡仍可读出其密钥和 core dump（RR1、RR2、ERR-108）；无法接触 USB 的外壳以及
退役时擦除整片闪存仍是对应控制措施。ADR-073 的软件基线不变。

## ADR-075 — 分组选择规则与调度修订版 4

网关通过同一个接口 `nextGroup()` 为每帧选择分组，提供两种规则。出厂规则 `ROTATION` 按注册顺序轮换。
`ADAPTIVE_LORA_SCHEDULER=1` 选择 `FRESHNESS`：按信息年龄的期望降幅对注册位置排序，需求从哪些轮询
带来有效 Request、哪些 Request 以被接收的 DATA 结束中学习，速率反演所用的间隔不超过一个轮换周期（ERR-110），并按精确帧预留
装入分组。按各位置日历开销对指标做归一化的方案经测试后被否决：在两组相互独立的十个种子上，它在多数场景中使平均和最差客户端的年龄变大。
超过两倍轮换周期未被轮询的位置优先入组，因此每个位置都在 `2 × 轮换帧数 + N − 1` 个已发送帧内再次被轮询
（信标在空中发送完成后才计为已发送帧）。
两种规则都通过 `reservationUs()`、ADR-070 的 Request SF、载荷上限和网关的空口时间准入，均未改动。调度修订版 4
允许信标列出任意一组按 ID 递增排列的已登记客户端；客户端拒绝其他顺序或未登记的 ID。修订版 3 的客户端会拒绝
非连续分组，因此同一网络的所有板卡都需要本版本。网关为每个位置保存 32 字节历史，128 个位置共 4,096 字节，
新会话开始时清空。`LATEST_VALUE` 队列现在可以在 Request 锁定之前替换链路中的样本（ERR-109）。轮换仍是默认规则
和基线：新鲜度收益来自使用信道模型的主机结果，空口未测（NOT MEASURED）。
[新鲜度调度](../research/FRESHNESS_SCHEDULING.md)

## ADR-076 — 实验框架与评估流程

策略比较统一通过一个预先登记的框架进行（[约定](../research/experiments/CONTRACT.md)、[指南](../research/EXPERIMENTS.md)）。
每个结果只带一个证据类别：`ANALYTICAL`、`MODEL`、`HOST_SM`、`HIL`、`BENCH` 或 `FIELD`；目前只有前三类有结果。
MODEL 引擎（`tools/experiments/engine/`）调用生产代码中的 SF 规则、选择器、日历、重传掩码和空口时间核算器，
信道、数据源和故障为模型，同一种子使用相同的随机数。每个计划在运行前就写明参考策略、主要指标、指标族和停止规则，
一个输出目录只接受创建它的那份计划。种子 1–999 用于标定，1000–1999 用于评估，2000–2999 用于验证；标定结果
不进入评估表格。重复次数以十个为一批增加，直到主要指标配对差的 95% 半宽不超过参考均值的 5%，或达到 60 个种子。
比较报告 t 区间和自助法区间、d_z、Hodges–Lehmann、Wilcoxon 以及 Holm 校正后的 p 值，并列出每一个退化。
固件启动时会拒绝的网络（`scheduleFeasibility`）标为 `feasible=0`，不参与比较。基线标为 `production` 或 `adapted`；
`ALOHA` 为改编的竞争接入基线，`EDF_DEADLINE` 和 `MAX_NORM_AGE` 使用网关可以获知的预置截止时间和周期。不与任何已发表
的数值比较。`HOST_SM` 场景在 `test/test_experiments` 中运行生产状态机；台架流程在实板运行前保持未测（NOT MEASURED）。

## ADR-077 — 持续集成与发布门禁

GitHub Actions 在每个拉取请求和每次推送到 `main` 时强制执行验证（[CI](../en/CI.md)）：Python 测试套件（不允许意外跳过）、
文档与记录检查、带与不带 SF 选项的本机测试套件、在 AddressSanitizer 和 UndefinedBehaviorSanitizer 下运行的本机测试
（`ADAPTIVE_LORA_SANITIZE=1`，这是本机构建的环境开关，不是固件选项）、针对帧编解码器、角色记录和控制台的 libFuzzer 目标、
六种固件选项构建（项目源码使用 `-Wall -Wextra -Werror`，并检查 RAM、闪存和镜像预算）、cppcheck、shellcheck、actionlint、
gitleaks，以及对锁定 Python 包的 OSV 查询。每晚运行较慢的测试：带 sanitizer 的 128 客户端长时测试和长时 soak、HOST_SM
实验、长时模糊测试、一个标定计划和一次可复现重建。版本标签会以可复现方式构建，并发布一个预发布版本，包含镜像、发布清单、
CycloneDX SBOM、校验和、部署说明以及构建来源证明。每个 Action 固定到提交 SHA，每个 Python 包固定到哈希，每个下载的工具和
本机测试使用的 Mbed TLS 归档固定到 SHA-256；CI 使用 PlatformIO Core 6.2.0（ERR-114）。固件构建把 PlatformIO 核心目录和项目目录映射为固定名称，因此镜像不依赖构建它的机器（ERR-116）。失败的门禁必须修复，绝不跳过。
任何工作流都不接触硬件，因此硬件验收仍以台架记录为准。必需状态检查、分支保护和依赖关系图属于仓库设置，由所有者启用，
不由代理启用。本地验证矩阵仍是每次迭代的记录。

## ADR-078 — 仅在提升时隙中收到 Request 后的 SF10 试用

当 Request 只在网关为长期无请求位置开放的 SF10 请求时隙（ADR-070）中到达，且该客户端会话尚未交付时，SF 策略立即
开始 SF10 的 DATA 试用，而不是从 SF7 起每错过一个轮次升一级；已在进行的爬升直接升到 SF10，并重新计算期限
（`startAdrFromBoostedRequest`）。该客户端的 SF9 Request 在两个轮次内都未到达，而 DATA 比 Request 更长，因此
SF7 到 SF9 的 DATA 很可能同样失败。128 个客户端时每个位置大约每 50 帧轮到一次，原来的爬升使下限为 SF10 的客户端
超过 400 帧的首次交付界限（ERR-117）。已交付过的会话保持原有恢复规则，因此 ADR-070 所保护的中断后降档行为不变，
试用在回执确认前仍是临时的。代价是：若客户端的 SF9 Request 因其他原因丢失，在常规降档之前会占用 SF10 空口时间。
