# 安全部署

[首页](../../README.zh-CN.md) · [威胁模型（英文）](../en/THREAT_MODEL.md) · [安全策略（英文）](../../SECURITY.md) · [现场测试](BENCH_RUNBOOK.md) · [English](../en/SECURE_DEPLOYMENT.md)

供运维人员部署 `0.3.0-alpha.1`、调度修订版 4 网络时使用的检查表。每一步都写明需要记录的内容。
[威胁模型](../en/THREAT_MODEL.md)说明每一步的原因以及仍未受保护的部分。本项目不声称符合 IEC 62443
或任何其他标准。

## 配置之前

1. 用同一提交为所有板卡构建固件：`pio run -e heltec_wifi_lora_32_V3_secure`。记录提交、`PLATFORM:`
   行（`Espressif 32 (55.3.311)`）以及 `firmware.bin` 的 SHA-256。同一提交在此工具链下的构建结果相同
   （ADR-054）。
2. 按[依赖清单](../../SECURITY.md#dependency-security-inventory)逐项核对各依赖的安全公告。
3. 准备一台离线主机生成凭据。输出目录放在仓库之外的加密存储上，仅运维人员可读。

## 生成凭据代次

1. 首个网络：`python tools/secure_provision.py --bin --out NEW_DIR --profile PROFILE.json`。每次运行都创建
   新目录和新代次，已存在的目录会被拒绝。
2. 轮换或撤销：加上 `--previous OLD_DIR`。新的 `generation.json` 把旧代次记为祖先，并沿用其撤销记录。
   用 `--revoke ID` 撤销客户端；只有确有需要时才用 `--reinstate ID` 解除撤销。
3. 记录 `generation.json` 中的 `generation` 值，其前八位十六进制数字即各板卡报告的代次标签。
4. 切勿把密钥材料、镜像或清单复制到仓库、工单或聊天中。

## 安装

1. 先向板卡上传固件。
2. `python tools/install_secure_nvs.py --port COMx --image NEW_DIR/client-N.bin` 会检查芯片、分区表、
   `app0`、芯片保护状态、`generation.json` 中的镜像摘要、板上的代次以及网关的撤销记录。检查通过后加
   `--apply`；板卡已有 NVS 数据时再加 `--replace`。
3. 没有书面理由时，不要使用 `--allow-unrelated`、`--allow-reinstate` 或 `--legacy-image`，理由须写入运行记录。
4. 尽量在网关首个会话之前安装所有客户端：从未确认过会话的客户端会以退避方式响应任何会话的重放信标（RR3）。

## 逐板检查

运行 `status` 并保存输出。

| 字段 | 期望值 |
|---|---|
| `SECURE_PROFILE` 的 `schedule_version` | 所有板卡均为 `3` |
| `SECURE_PROFILE` 的 `generation` | 清单中 `generation` 的前八位十六进制数字 |
| `SECURE_PROFILE` 的 `session` | 网关：每次复位加一 |
| `SECURE_PROFILE` 的 `session_floor` | 客户端：首次交换后等于网关会话号；客户端复位后保持不变 |
| `RF_PROFILE` | `tx_allowed=1`，且为现场所用配置 |
| 日志 | 不含密钥或载荷字节，只有 `V3_DROP` 原因 |

## 运行

- 把板卡放在无法接触 USB 口的外壳中。闪存加密关闭时，能接触该端口的人可以读出全部密钥（RR1）。
- 关注 `V3_DROP` 中的 `stale_beacon` 或 `beacon_off_lattice`、客户端显示的 `SESS HOLD`，以及 `DELIVERY`
  和 `SECURITY_TIMING` 行中的 `auth_drops`。数值上升表示存在重放或板卡配置错误。
- 丢失或被盗的板卡视为已被攻破：生成撤销该板卡的新代次，并安装到其余所有板卡。

## 在现行代次下重新安装网关

网关若丢失 `alora_ses`（例如使用 `--replace` 之后），会从 1 重新编号会话，低于客户端的会话下限，所有客户端都会
拒收（ADR-071）。

1. 读取每个客户端的 `session_floor`，取最大值 N。
2. 用 `--gateway-session-floor N` 生成网关镜像，或为整个网络生成新代次。
3. 安装后检查网关报告的 `session` 大于 N。

## 退役板卡

1. 除非整个网络停用，先生成撤销该客户端 ID 的新代次（见上文）。
2. 擦除整片闪存：`pio run -e heltec_wifi_lora_32_V3_secure -t erase --upload-port COMx`。这会清除固件、
   `alora_nvs`、默认 `nvs` 以及可能含有栈内容的 `coredump` 分区（RR2）。
3. 回读三个数据分区并确认每个字节均为 `0xFF`：
   `python -m esptool --chip esp32s3 --port COMx read-flash 0x670000 0x5000 alora_nvs.bin`，再回读
   `0x9000 0x5000` 和 `0x7F0000 0x10000`。检查完成后删除回读文件。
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
