# Integration prompt

Use this prompt with an AI coding agent to connect another system to the
Adaptive-LoRa payload API. Check the local code and the target system's
license first. The [integration notes](../en/SCHEDULED_LINK.md#integration)
describe the interface it refers to. A Chinese version follows the
English one.

## Prompt

> Read this repository's engineering contract, protocol and setup guide. Audit the target firmware and identify where sampled bytes originate and where received bytes are consumed. State the target's Client count, maximum payload length, report interval, acceptable delivery gap, and permitted RF profile. Check these against the active scheduler and the authentication status. Propose a versioned binary payload with explicit length, byte order, units, timestamp and stable sample identity.
>
> Keep application dependencies outside the protocol. Use `FirmwareRuntime::submitPayload` and handle `QUEUED`, `BUSY`, `TOO_LARGE`, `INVALID_BYTES` and `INACTIVE`. The single pending sample is retained between groups. Copy received bytes before the synchronous `PayloadPort::Receiver` returns and decide whether the local application accepted them. An ACK confirms that callback accepted the packet. If downstream storage needs a guarantee, define a separate idempotent acknowledgment. Account for resets, unknown delivery, queue overflow, and version mismatches. Include byte fixtures and host tests for retries and loss. Keep the factory image unchanged and add variants only as documented build options, avoid secrets and private data in logs or Git, and separate build, simulation, and physical results in the final report.

## 提示词

> 阅读本仓库的工程契约、协议和设置指南。审查目标固件，找出样本来源与接收数据的消费点。列出客户端数量、载荷上限、上报间隔、可接受交付间隔和获准使用的射频配置，对照调度与认证状态验证。提出带版本号的二进制载荷，明确长度、字节序、单位、时间戳和稳定样本标识。
>
> 应用依赖留在协议之外。用 `FirmwareRuntime::submitPayload` 提交数据并处理 `QUEUED`、`BUSY`、`TOO_LARGE`、`INVALID_BYTES` 和 `INACTIVE`。单份待发样本跨组保留。同步 `PayloadPort::Receiver` 返回前复制所需字节，并返回应用是否接收。ACK 表示回调已接收报文。下游持久化若需要保证，另行定义幂等确认。同时考虑重启、交付未知、队列溢出和版本不匹配。添加字节级样例及重试、丢失的主机测试，保持出厂镜像不变，变体只能作为有文档的编译选项加入，避免在日志或 Git 写入密钥与私有数据，分别报告编译、仿真和实测结果。
