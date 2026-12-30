# 威胁模型

[首页](../../README.zh-CN.md) · [安全政策（英文）](../../SECURITY.md) · [操作](OPERATIONS.md) · [协议](SCHEDULED_LINK.md) · [保障（英文）](../en/ASSURANCE.md) · [English](../en/THREAT_MODEL.md)

本文列出固件 `0.4.0-alpha.1`、空口 v11（`schedule_version=8`）的威胁、防护和剩余风险。
IEC 62443-4-2、IEC 62443-3-3 和 ETSI EN 303 645 仅用作议题清单。项目未声明符合这些标准，也未经独立评估。

<a name="system-and-trust-boundaries"></a>

## 系统与信任边界

一个网关与最多 128 个登记客户端共用一个 LoRa 信道。操作员在离线计算机上生成凭据，再通过 USB 安装。

| 边界 | 通过它的信息 | 信任对象 |
|---|---|---|
| B1 射频信道 | 所有报文 | 无。覆盖范围内可以监听、发送、重放、延迟和干扰。 |
| B2 USB | 控制台、固件上传、闪存访问 | 持有板卡的人 |
| B3 闪存 | 明文角色、密钥、会话号和样本 | 板卡 |
| B4 配置计算机 | 密钥、镜像和 `generation.json` | 操作员 |
| B5 网关应用回调 | 已接收样本和记录标识 | 应用 |
| B6 构建和依赖 | 工具链、ESP-IDF、Mbed TLS 和 RadioLib | 固定版本。[清单](../../SECURITY.md#dependency-security-inventory) |

<a name="attackers"></a>

## 攻击者

| 攻击者 | 能力 | 在假设下的限制 |
|---|---|---|
| T1 监听者 | 记录报文、标识、长度和时间 | 无法读取样本或获取密钥 |
| T2 主动无线攻击者 | 发送、重放、延迟和干扰 | 无法伪造 Beacon 或 DATA |
| T3 持有一个客户端密钥的人 | 以该客户端身份发送或干扰，读取此前在同一凭据代次下录制的该客户端 DATA（无前向保密） | 无法签署 Beacon、冒充其他客户端或读取其 DATA |
| T4 能接触板卡的人 | 读写闪存、读控制台、安装固件 | 闪存加密和 Secure Boot 均关闭 |
| T5 操作失误 | 尝试旧代次或已吊销客户端 | 需显式选择才可绕过安装检查 |

网关、配置计算机或依赖已受控，电源及电磁侧信道，以及阻止干扰，均不在此模型范围内。

<a name="assumptions"></a>

## 假设

- S1 配置计算机离线且可信。
- S2 ESP32-S3 每次启动可提供一次随机种子所需的熵。固件仅检测卡住或偏置。
- S3 Mbed TLS 3.6.6 正确实现密码学原语。
- S4 两块板卡的相对时钟差小于 100 ppm。未测量（NOT MEASURED）。
- S5 网关未受控。
- S6 攻击者无法物理接触部署的板卡。

<a name="cryptographic-design"></a>

## 密码学设计

| 消息 | 防护 | 隔离与新鲜度 |
|---|---|---|
| Beacon | ECDSA P-256、SHA-256，按 RFC 6979 生成确定性签名随机数 | 签名覆盖凭据代次、含会话和帧号的报头、正文和 16 B 随机会话纪元。 |
| Beacon 中的确认 | 同一签名 | 确认包含跨度、表内时隙和开放接收所在帧。客户端用最近一次收到 Beacon 之后的 DATA 尝试核对纪元、会话、帧、时隙数、自身时隙、启动号和记录。 |
| DATA | AES-128-CCM，128 位标签；用 HKDF（RFC 5869）和标签 `Adaptive-LoRa/v11/data` 派生密钥 | 密钥取决于客户端密钥、代次、纪元和启动号。Nonce 为启动号和 DATA 所在帧的帧号。报头、时隙、SF、长度、标志、启动号和采样提示均经认证。 |

- **启动号。** 共 32 位。每次复位后首次 DATA 前，闪存中的高 20 位计数加一。每次时间基准丢失，RAM 中的低 12 位加一。低位用尽时高位加一。未初始化的计数从下半范围内的随机值开始。写入或读回校验失败时客户端不发送。
- **Nonce。** 每个客户端在同一帧只加密一次 DATA，尝试失败也消耗该帧号，表内和开放时隙均如此。后续帧的重发用新帧号重新加密。纪元改变会换密钥，也会提高启动号。在假设 S2 下，即使网关的 `alora_nvs` 被替换且会话号重复，也会生成新随机纪元。若客户端的 `alora_nvs` 被擦除，启动计数器从随机值开始，与某个旧值相同的概率为 1/524,287。要重复同一 nonce，还须网关纪元和帧号相同。
- **首个 DATA。** 客户端发送前没有在线网关的证明（ADR-111）。网关回显标签前 8 B 才能确认启动号。确认前，单独的 ACK 位不会移除记录。尝试间隔逐次加倍，最多 16 帧。
- **较低启动号。** 在同一会话内，网关拒绝同一客户端使用低于其上次值的启动号。若报文认证有效，网关将其计数并记录为可能存在使用同一镜像的第二块板。客户端无法发现这种情况（ERR-256）。
- **计数器。** 帧号达到 `UINT32_MAX` 后开启新会话。会话号达到此值后须更换凭据才可启动。客户端闪存计数器从首次启动起至少允许 524,000 次复位（ERR-171）。
- **故障。** 角色、凭据、RF 配置、网关会话号或熵检查失败时板卡不发送。客户端读不到 `session_floor` 或 `alora_nvs` 已被清除时，以 0 启动。确认会话前暂失去 TH3 的保护。
- **开销。** Beacon 增加 80 B，DATA 增加 20 B，即标签和启动号。
- **时间。** 每次签名预留 200 ms，验签 300 ms，对称运算 40 ms。早期镜像在一台网关上测得签名用时 121.595 ms（ERR-075）。客户端验签时间未测量（NOT MEASURED）。`SECURITY_TIMING` 记录最长用时。

名单、216 个时隙、救援时隙及其规则位于签名正文内或由其推出，不增加密钥或报文类型。

[空口格式](SCHEDULED_LINK.md#secure-wire-v9)

<a name="threats-and-controls"></a>

## 威胁与防护

| 编号 | 威胁 | 防护与状态 |
|---|---|---|
| TH1 | 伪造调度或确认 | 签名覆盖代次、会话、报头和正文。 |
| TH2 | 重放同一会话的 Beacon | 按 7.5 s 网格检查。连续会话的迟到容差为 80 ms 加上自上次 Beacon 以来的 100 ppm。使用测得时钟 4 h 后，容差为 1.52 s。没有时间基准的客户端接受第一个 Beacon 的任何延迟。迟到的 Beacon 也可能进入时钟测量。之后的 Beacon 与测得时钟的偏差超过 80 ms、按基线折算的 60 ms 与 7 ppm 之和时，测量作废（[协议](SCHEDULED_LINK.md#measured-clock)，ERR-274）。见 RR7。 |
| TH3 | 重放旧会话的 Beacon | 拒绝低于已存下限或 RAM 中最近会话号的报文（ADR-071）。复位后仍可从下限所指会话取得未确认的时间基准，之后可由验证通过的更新会话替换。见 RR4。 |
| TH4 | 重放 DATA 或引用其他 DATA 的确认 | 核对 DATA 的会话、帧、时隙和启动号。每时隙最多一个 DATA，每个客户端每帧最多一个。确认按上次 Beacon 后的尝试核对，新启动另须校验标签回显。 |
| TH5 | 已登记客户端冒充其他客户端 | 每个客户端持有独立密钥。 |
| TH6 | 客户端占用额外时隙或声明虚假采样时间 | 每时隙最多一个 DATA，表内仍按[等待上界](../research/README.md#bound-on-the-wait)分配。虚假声明可占用上界之外的表内时隙。登记客户端可能在开放时隙造成冲突，也可占住每帧唯一的救援时隙。故意静默的登记客户端可改变该时隙的规则，最多变为每帧一个。可吊销凭据。 |
| TH7 | 用报文洪泛消耗客户端处理时间 | 验签前先检查报头、会话和适用的时序。能通过这些检查的报文仍可能占用验签时间。 |
| TH8 | 重放消耗客户端空口时间或使射频重启时丢失会话 | 检查同 TH2、TH3。未确认时退避最长 16 帧。两次接受 Beacon 之间每条记录最多尝试一次（未决尝试不超过 64 次时）。客户端已接受过的 Beacon 或签名无效的 Beacon 不会导致射频重启时丢失会话。客户端错过、之后迟到重放的有效 Beacon 仍会导致，因为它看起来像时间基准有误。主机测试中 40 个重放 Beacon 对应最多 6 个 DATA。救援时隙只需一个签名有效的 Beacon 即可以 SF10 发送，不需要第二个或回显。这一点已接受：能录制一个 Beacon 的人也能录制两个。网关关闭、每 20 s 一条新的 32 B 记录且无发射时间限额时，一个重放 Beacon 引出的 SF10 报文在每第 3 帧有救援时隙时为 15 个，每帧都有时为 19 个，均在 2,400 s 内。重放跨度 6,480 s 的 28 个 Beacon 还会使客户端取得时钟测量，此后 4 h 内发送 91 个和 115 个报文，最忙一小时空口时间为 21.6 s 和 25.0 s（`HOST_SM`）。64 B 按计算为 32.1 s，低于 1 % 限额的 36 s。0.5 % 限额（18 s）须由空口时间账户限制（NOT TESTED）。不符合测得时钟的迟到重放会使正常客户端的测量作废。救援时隙随即在 2,400 s 而不是 4 h 后结束，直到 900 s 的 Beacon 给出新的测量。攻击者可重复这样做，但只会使客户端发送更少。空口 v10 的 10 次重放运行和 12 次随机运行中没有 nonce 重复；网关恢复后，重放运行中客户端均在 31 s 后送出首个 DATA，随机运行中最多 213 s。基准已确认的客户端仍拒绝重放（ERR-103）。 |
| TH9 | 畸形报文、记录或控制台输入 | 固定缓冲区、长度校验和 CI 的 ASan、UBSan 模糊测试。证据限于测试输入。 |
| TH10 | 启动时熵不足 | 使用前检查，并采用确定性签名。取决于 S2。 |
| TH11 | 读取闪存或旧转储中的密钥 | 新固件抑制转储。风险仍在，见 RR1、RR2。 |
| TH12 | 安装修改过的固件 | 风险仍在，见 RR1。 |
| TH13 | 恢复旧代次或已吊销客户端 | 安装器检查沿革和吊销记录。直接写闪存仍有风险，见 RR6。 |
| TH14 | 日志含密钥或样本 | 日志字段固定，并用已知密钥和样本测试。 |
| TH15 | 无线干扰，包括仅干扰开放时隙或救援时隙 | 无防护，健康日志显示丢失。风险仍在。若一个跨度内无人应答，其丢失不会提高 SF，最多连续两个跨度。 |
| TH16 | 无密钥者在开放时隙发送 | 无有效标签时不接收，也不占 31 个开放确认之一。仍可能冲突，且合理的报头可能触发标签校验。 |

<a name="security-requirements-traceability"></a>

## 安全需求追踪

证据来自模块测试或 `HOST_SM`，适用于测试用例和上述假设。完整实现和用例见[英文追踪表](../en/THREAT_MODEL.md#security-requirements-traceability)。

| 编号 | 要求 | 实现与检查 |
|---|---|---|
| SR1 | 客户端只接受本代次网关签名且时隙安排有效的 Beacon | `inspectSpan`、`validCalendar`。见 `test_beacon_frame_v9` 和 `v10_span_envelope_and_open_data_authenticate`。 |
| SR2 | 网关只接受发件客户端密钥下加密且经认证的 DATA | `inspectSpanData`、`openSpanData`。见 `test_wire_v9_security` 及 CCM、HKDF 已知答案测试。 |
| SR3 | 确认只作用于客户端自上次 Beacon 后的对应发送 | `SpanAttempt::acknowledged`、`ack_binds_span_count_slot_session_and_confirmation_at_tx`。 |
| SR4 | 同一 CCM 密钥和 nonce 对只覆盖一个明文，首次使用前保存启动号 | `allocateClientBoot`、`newBoot`、`sealSpanData`。测试计数器写入后断电及启动号耗尽。 |
| SR5 | 会话内重放被拒绝，或时隙偏差受 TH2 限制 | `receiveBeacon`、`receiveData`。见 `test_wire_v9_pair` 和 `test_delivery`。 |
| SR6 | 客户端保存确认下限后，复位也会拒绝更早的网关会话 | `confirmSession`、`inspectSpan`。见 `client_session_floor_survives_a_reset`。 |
| SR7 | 计数器不因回绕而复用 | 帧号用尽后启动新会话，会话号用尽后拒绝启动。见 `gateway_renews_epoch_before_frame_wrap`。 |
| SR8 | 熵源卡住或有偏置时射频保持关闭 | 启动熵检查。见 `stuck_or_biased_entropy_keeps_the_radio_off`。 |
| SR9 | 凭据或 RF 配置缺失、损坏时射频关闭。网关会话号不可读或用尽时网关不发送 | `SecureLink::load`、`validateConfig`、`newBoot` 和失败关闭测试。若 NVS 在读取前已丢弃整个条目，则无法识别（ERR-254） |
| SR10 | 解析器拒绝畸形输入，或无损解码 | `test_fuzz`、`test_beacon_frame_v9`、`fuzz_span_beacon`、`fuzz_span_data`，以及角色记录、凭据和控制台的模糊测试。 |
| SR11 | 诊断日志不含密钥或载荷，样本走独立的应用输出 | `SerialLogger`、`secure_logs_carry_no_payload_or_credential_bytes`。 |
| SR12 | 无显式选项时，安装器拒绝旧代次或已吊销的客户端。镜像必须与清单相符 | `secure_provision.py`、`install_secure_nvs.py` 的沿革和清单检查及其测试。 |
| SR13 | 队列、空口时间和验签前检查受所述限制 | 固定容量、空口时间账户、头部检查和会话退避。见 `test_delivery` 和 `test_fault_injection`。 |
| SR14 | 每个客户端密钥独立生成，并绑定其角色及 ID | `test_matching_credentials_bound_to_role_and_revocation`。 |
| SR15 | 控制台不能写凭据，输入行不得超过上限 | `ProvisioningConsole`、`FirmwareRuntime` 和主机控制台测试。 |

<a name="esp32-s3-platform-security"></a>

## ESP32-S3 平台安全

研究镜像关闭 Secure Boot、闪存和 NVS 加密、回滚保护以及 JTAG 和下载模式的永久禁用功能（ADR-074）。
这些功能需要 eFuse 或安全启动支持。本项目不写 eFuse。检测到 Secure Boot、安全下载或闪存加密时，安装器停止。

| 芯片功能 | 对应机制 |
|---|---|
| Secure Boot v2 | RSA-3072，三个密钥摘要 |
| 闪存加密 | XTS-AES-128 或 256 |
| NVS 加密 | eFuse HMAC 密钥或闪存加密 |
| 回滚防护 | eFuse 中的 `secure_version` |
| 禁用 JTAG 和下载模式 | eFuse 位 |

Mbed TLS 使用 AES、SHA 和大数硬件。固件替换预编译 SDK 的闪存转储函数，若 SDK 的原始写入函数仍参与链接，构建失败。

<a name="residual-risks"></a>

## 剩余风险

| 编号 | 风险与处理 |
|---|---|
| RR1 | 闪存是明文，物理接触会暴露密钥，使此前在同一代次下录制的流量可被解密，且板卡可载入其他固件。限制 USB 接触并吊销丢失板卡。 |
| RR2 | 旧转储可能含密钥。更新不擦除旧转储，回滚后旧镜像可能再次写入。[清理步骤](OPERATIONS.md#migrate-or-roll-back-firmware) |
| RR3 | 尚未确认任何会话的客户端可在退避限制内响应重放 Beacon。应在第一个网关会话前安装客户端。 |
| RR4 | 客户端复位会清除 RAM 中的帧号上限。已存会话下限所指会话的 Beacon 仍可设置临时时间基准，在救援时隙中仅此一个 Beacon 就可引出 DATA。确认仍须匹配自身标签回显。 |
| RR5 | Beacon 时序校验按 100 ppm 漂移设计。未测量（NOT MEASURED）。[P4](../en/EXPERIMENT_PROCEDURES.md#p4-measure-relative-clock-drift) |
| RR6 | 硬件无回滚保护，直接写闪存可恢复旧凭据。处理同 RR1。 |
| RR7 | 单向 Beacon 不能证明传输延迟。中继隐藏原 Beacon 并逐个多延迟一点，可使客户端的时间基准每个 7.5 s 的帧移动 0.75 ms 而不被拒绝。主机测试中，连续转发的 120 个 Beacon 的最后一个迟到 256 ms，使客户端错过时隙。转发停止后，客户端拒绝真实的 Beacon，直到射频在缺失三个预期 Beacon 且至少 60 s 后重启。该测试使用 120 s，Beacon 每 15 s 一次，失联持续 135 s。延迟的 Beacon 跨度达到 900 s 时，时钟测量也会出错。转发停止后，客户端接受的第一个真实 Beacon 会使该测量作废（ERR-274），主机运行中此后的救援报文全部在时隙内。仍有三种情况未解决。其后没有真实 Beacon 时，错误时钟最长持续 4 h：一个 Beacon 迟到 414 ms 后，135 个救援报文全部在时隙外，最多偏离 1.6 s；31 个延迟 Beacon 后最多偏离 2.3 s。空口 v10 中为 2,400 s 和 0.8 s。中继把延迟逐步减到零时，真实 Beacon 与错误时钟相符（运行中为 38 ppm），85 个报文中有 35 个提前，最多 545 ms。客户端没有测量或基线较短，且在一个迟到 Beacon 之后 900 s 至 1 h 才收到下一个时，该迟到 Beacon 也可能成为测量的起点。 |
| RR8 | 调度所需的 ID、长度、时间、SF 和采样提示在空口可见。 |
| RR9 | 原型没有签名固件，也没有空口更新固件或凭据。 |
| RR10 | 控制台无密码。物理访问也可读取闪存，处理同 RR1。 |

尚未在板卡上运行安全检查。[步骤](OPERATIONS.md#security-checks)
