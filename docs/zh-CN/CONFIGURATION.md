# 配置

[首页](../../README.zh-CN.md) · [现场测试](BENCH_RUNBOOK.md) · [协议](SCHEDULED_LINK.md) · [编译选项](BUILD_OPTIONS.md) · [测试结果](PROGRESS.md) · [English](../en/CONFIGURATION.md)

每项设置只有一个来源和一种生命周期。固件在启动时、无线芯片启动之前校验已配置的设置。任何值超出范围、记录损坏或架构版本
更新时，无线芯片保持关闭，板卡停留在配置模式。本页的设置不改变空口 v7。

## 生命周期

| 生命周期 | 何时改变 | 来源 | 设置 | 原因 |
|---|---|---|---|---|
| 编译期不变量 | 随固件版本 | `include/radio_config.h`、`include/project_config.h`、`src/common/protocol/`、`src/app/adr_policy.h` | 调制、SF、超帧、保护时间、加密时间预算、帧和缓冲区大小、登记上限、ADR 参数 | 空口时间、时隙表、内存上界和空口约定都依赖这些值，所有节点必须一致。由 `static_assert` 和[一致性检查](../../tools/check_consistency.py)保证。 |
| 板卡配置 | 随构建环境 | `include/board_profile.h` | SX1262 引脚、SPI 时钟、TCXO、稳压方式、PA 过流限制、射频频段、发射功率范围 | 某一板卡及其射频版本的硬件事实 |
| 编译选项 | 随选项构建 | [编译选项](BUILD_OPTIONS.md) | ADR 规则、固定 SF 基线、SF 实验、默认负载、主循环看门狗 | 研究对比，`status` 报告每一项 |
| 配置期设置 | 离线写入后重启 | `alora_nvs` 中的角色记录 `alora_v7cfg/device` 和凭据记录 `alora_sec/v7` | 角色、ID、频率、发射功率、载荷上限、负载类型、上报间隔、登记数量、密钥 | 站点和网络设置 |
| 协商 | 每帧，在签名的空口 v7 报文中 | 信标和 Grant | 超帧周期、每个登记位置的预算、DATA SF | 网关决定，客户端校验 |
| 运行期 | 运行中 | 串口控制台 | `status`、`probe`、`reboot`、暂存的修改 | 无线芯片运行时任何设置都不改变 |

## 配置期设置

角色记录包含以下字段。控制台键在配置模式下可用，两种修改途径见[修改设置](#changing-a-setting)。

| 字段 | 控制台键 | 单位 | 范围 | 默认值 | 说明 |
|---|---|---|---|---|---|
| 角色 | `role` | — | `gateway`、`client` | 未设置 | 必须设置 |
| 网络 ID | `network-id` | — | 1–65535 | 1 | |
| 节点 ID | `node-id` | — | 1–65534 | 2 | 网关的节点 ID 等于网关 ID |
| 网关 ID | `gateway-id` | — | 1–65534 | 1 | |
| 上报间隔 | `hello-interval-ms` | 毫秒 | 1000–3,600,000 | 3000 | 仅用于合成负载 |
| 信道频率 | `frequency-khz` | kHz | 902,063–927,937 | 915,000，暂定 | 125 kHz 信道完整位于板卡的 902–928 MHz 频段内。同一网络的所有板卡使用同一值。 |
| 发射功率 | `tx-power-dbm` | dBm | −9 至 22 | 22 | SX1262 请求输出功率。请确认现场允许的 EIRP。 |
| 载荷上限 | `payload-bytes` | 字节 | 1–64 | 32 | 网关：为每个登记位置预留并在信标中公布的 DATA 字节数。客户端：最大样本，以及可接受的最大预算。同一网络的所有板卡使用同一值。 |
| 负载类型 | `workload` | — | `application`、`synthetic` | `synthetic`；使用 `ADAPTIVE_LORA_SECURE_APP_ONLY` 时为 `application` | 仅客户端。`synthetic` 在每个上报间隔排入一个 32 字节测试样本；`application` 只发送应用提交的数据。 |

凭据记录包含登记数量（1–128）、凭据代次和密钥，只由 `tools/secure_provision.py` 生成。

跨字段规则：

- 网关的节点 ID 等于网关 ID。客户端的节点 ID 与网关 ID 不同，并且位于其凭据记录的登记范围内。
- 合成负载的客户端需要至少 32 字节的载荷上限。
- 角色记录中的角色和 ID 必须与凭据记录一致，否则板卡以 `security_invalid_record` 停留在配置模式。
- 客户端丢弃公布的预算高于自身上限的信标，并记录 `V3_DROP` 和 `invalid_group`。超过公布预算的样本以 `NOT_ADMITTED` 结束。

| 错误 | 含义 |
|---|---|
| `config_length` | 记录既不是 24 字节（架构 1）也不是 32 字节（架构 2） |
| `config_corrupt` | 魔数、校验和或保留字节错误 |
| `unsupported_schema` | 架构与记录长度不符，或高于 2 |
| `invalid_role`、`invalid_network_id`、`invalid_node_id`、`invalid_gateway_id` | 字段超出范围 |
| `gateway_id_mismatch`、`client_id_conflict` | 角色与 ID 不一致 |
| `invalid_hello_interval`、`invalid_frequency`、`invalid_tx_power`、`invalid_payload_ceiling`、`invalid_workload` | 字段超出范围 |
| `synthetic_sample_exceeds_ceiling` | 合成负载客户端的上限低于 32 字节 |

## 角色记录格式

架构 2 为 32 字节，小端序：

| 偏移 | 长度 | 字段 |
|---:|---:|---|
| 0 | 4 | 魔数 `0x4344464D` |
| 4 | 2 | 架构，2 |
| 6 | 1 | 角色：1 网关，2 客户端 |
| 7 | 1 | 负载类型：0 应用，1 合成 |
| 8 | 2 | 网络 ID |
| 10 | 2 | 节点 ID |
| 12 | 2 | 网关 ID |
| 14 | 1 | 载荷上限，字节 |
| 15 | 1 | 保留，0 |
| 16 | 4 | 上报间隔，毫秒 |
| 20 | 4 | 信道频率，kHz |
| 24 | 1 | 发射功率，dBm，二进制补码 |
| 25 | 3 | 保留，0 |
| 28 | 4 | 第 0–27 字节的 FNV-1a 校验和 |

本次修改之前写入的架构 1 为 24 字节：偏移 19 之前的字段相同，偏移 7 有一个保留字节，偏移 14 有两个，校验和位于偏移 20。
固件仍可读取架构 1，并对新增字段使用上表的默认值。启动时从不改写该记录。`config save` 和配置工具写入架构 2。早于本次修改
的镜像只能读取架构 1，因此架构 2 的板卡在旧镜像上停留在配置模式。

校验和只能发现意外损坏，不能防篡改。每次保存都会回读记录并逐字节比较。闪存加密和回滚保护需要单独的板卡验收步骤
（[F12](../en/ASSURANCE.md#failure-modes)）。

## 可调度性与内存

所有缓冲区都能容纳 64 字节的 DATA 上限，因此载荷上限不改变任何内存上界。构建期断言检查一个客户端以 64 字节和 SF10 能放入
15 秒的帧。主机测试对 1 到 64 字节的每个上限和每个 DATA SF 运行全部 128 个登记位置，每轮各服务一次，且每组都放得进帧。
上限越大，每帧的客户端越少，一轮所需时间越长。[容量表](SCHEDULED_LINK.md#frame-capacity)按 32 字节计算。

<a name="effective-configuration"></a>

## 实际生效的配置

启动时和执行 `status` 时，固件报告正在使用的值：

```text
event=CONFIG,scope=loaded,role=CLIENT,network_id=1,node_id=2,gateway_id=1,schema=2,validity=valid,hello_interval_ms=3000,frequency_khz=915000,tx_power_dbm=22,payload_ceiling_bytes=32,workload=synthetic,stored_schema=2
event=RF_CONFIG,board=heltec_wifi_lora_32_v3,frequency_khz=915000,tx_power_dbm=22,bandwidth_khz=125,coding_rate=4/5,preamble_symbols=8,sync_word=0x12,control_sf=9,data_sf=7-10,ocp_ma=140,band_khz=902000-928000
```

`stored_schema=1` 表示板卡仍保存着架构 1 的记录。网关的 `SCHEDULE_CONFIG` 行同时给出载荷上限、超帧、登记数量、ADR 规则和
SF 选项。`STATUS` 报告版本、空口版本和主循环看门狗。处于配置模式的板卡报告 `scope=inactive_defaults`，原因见 `validity`。

<a name="changing-a-setting"></a>

## 修改设置

配置在离线状态下进行，重启后生效。

1. 对整个网络，用 `tools/secure_provision.py` 根据[部署配置文件](#deployment-profiles)或其参数生成新记录，再用
   `tools/install_secure_nvs.py` 安装，步骤见[现场测试指南](BENCH_RUNBOOK.md#provision-a-new-network)。修改频率、
   发射功率或载荷上限时，网络中的每块板卡都需要新记录。
2. 在处于配置模式的板卡上，控制台用 `config set <键> <值>` 暂存修改，用 `config show` 查看，用 `config save` 写入。
   保存时校验整条记录，写入架构 2，回读并比较，然后要求重启。运行中的板卡以 `secure_config_install_offline` 拒绝
   `config save`。

<a name="deployment-profiles"></a>

## 部署配置文件

部署配置文件是描述一个网络的 JSON 文件，供 `tools/secure_provision.py` 使用，其中不含密钥。工具按固件的规则校验该文件，
把同一频率、发射功率和载荷上限写入网络中的每条记录，并把负载类型写入每个客户端的记录。网关记录的负载类型为 application。

```json
{
  "profile_version": 1,
  "network": 7,
  "gateway": 1,
  "clients": 8,
  "revoke": [],
  "frequency_khz": 915000,
  "tx_power_dbm": 14,
  "payload_bytes": 48,
  "workload": "application"
}
```

| 字段 | 必填 | 含义 |
|---|---|---|
| `profile_version` | 是 | 文件格式，1 |
| `network`、`gateway` | 是 | 网络 ID 和网关 ID |
| `clients` | 是 | 登记数量，1–128 |
| `frequency_khz`、`tx_power_dbm` | 是 | 站点的射频设置。此处没有默认值，因此站点不会沿用暂定的测试频率。 |
| `revoke` | 否 | 本代次排除的客户端 ID，默认无 |
| `payload_bytes` | 否 | 载荷上限，默认 32 |
| `workload` | 否 | 客户端负载类型，默认 `synthetic` |
| `interval_ms` | 否 | 上报间隔，默认 3000 |

出现未知字段或缺少字段、值超出范围，或与 `--profile` 同时给出网络参数时，工具在创建输出目录之前停止。
[`tools/profiles/`](../../tools/profiles/) 提供两个模板：测试板对和八个应用客户端。在站点使用前请确认允许的频率和 EIRP。

```sh
python tools/secure_provision.py --bin --out PRIVATE_NEW_DIRECTORY --profile tools/profiles/bench-pair.json
```

不使用配置文件时，`--frequency-khz`、`--tx-power-dbm`、`--payload-bytes` 和 `--workload` 设置相同的字段，默认值同上。

## 模块边界

```mermaid
flowchart TD
    entry["entry：src/main.cpp"] --> app["app：运行时、链路、SF 策略、安全、存储适配器"]
    app --> diagnostics["diagnostics：串口日志、OLED"]
    app --> radio["radio：驱动、SX1262 适配器"]
    app --> settings["settings：角色记录编解码与校验"]
    diagnostics --> radio
    diagnostics --> settings
    settings --> protocol["protocol：编解码、时隙表、轮换、空口 v7、载荷类型"]
    diagnostics --> protocol
    app --> protocol
    protocol --> config["config：调制、板卡配置、资源上限"]
    radio --> config
    settings --> config
```

依赖只向下指向。SDK 和板卡头文件只出现在适配器和组装入口中，SF 策略只包含其参数。
[`tools/test_architecture.py`](../../tools/test_architecture.py) 在每次运行 Python 测试时检查这些规则。

## 编译期参数

| 参数 | 值 | 来源 |
|---|---|---|
| 调制 | BW125、CR4/5、前导码 8、显式包头、CRC、同步字 0x12 | `include/radio_config.h` |
| 扩频因子 | 控制 SF9，DATA SF7–SF10 | `include/radio_config.h` |
| 超帧 | 15 秒，尾部 300 毫秒 | `multiclient_protocol.h` |
| 无线保护与重调提前量 | 80 毫秒和 20 毫秒 | `multiclient_protocol.h` |
| 加密时间预算 | 对称 40 毫秒，签名 200 毫秒，验签 300 毫秒 | `secure_wire.h` |
| 帧 | 包头 28 字节，内层帧 96 字节，封装 237 字节，DATA 64 字节 | `project_config.h`、`secure_wire.h` |
| 分组与重传 | 每帧 8 个客户端，4 次尝试，4 个重传时隙 | `multiclient_protocol.h` |
| 登记 | 最多 128 个客户端 | `multiclient_protocol.h` |
| SF 策略 | `kAdrParams`，`params_version` 6 | `src/app/adr_policy.h` |

[协议参考](SCHEDULED_LINK.md) · [编译选项](BUILD_OPTIONS.md) · [保证矩阵（英文）](../en/ASSURANCE.md)
