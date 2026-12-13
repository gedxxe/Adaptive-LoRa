# Application integration handover

Use this prompt with an AI coding agent in the target repository. Pin the
Adaptive-LoRa commit and review both repositories' licenses before sharing
a combined firmware image. The protocol guide holds the interface contract.
[Application integration](../en/SCHEDULED_LINK.md#integration) · [License](../../LICENSE)

## Prompt

> 1. Inspect the target firmware, its local instructions and its build.
>    Find acquisition, the cooperative loop, the Gateway consumer and
>    durable storage. Pin the reviewed Adaptive-LoRa commit. Record board,
>    dependencies, binary payload ceiling, expected Client count and SF
>    mix, report intervals and maximum tolerable delivery gap. Use the
>    capacity model for planning. Confirm site authorization before RF.
> 2. Keep acquisition and decoding outside the LoRa protocol. Define a
>    versioned byte layout with units, endianness, sample time and a stable
>    application measurement ID. Provision the Client workload as
>    `application`. Keep the stock flash layout and mode on supported
>    boards. With delivery ON, allow 6 B for record framing within the
>    provisioned ceiling. Match both roles' firmware settings.
> 3. Hand bytes from acquisition to the cooperative loop and use
>    `submitPayload` there. Handle every `SubmitResult`. Keep samples on
>    backpressure or document the application's loss policy. Verify that
>    the eight-record Client FIFO fits expected outages. Record mode and
>    slot timing govern when flash writes can proceed.
> 4. Attach a Gateway `RecordSink` before setup. For archival delivery,
>    return `PERSISTED` only on a confirmed commit, `DUPLICATE` only for
>    a previously committed measurement, and `REFUSED` otherwise. Use
>    the application ID for durable deduplication. The 16-bit transport
>    sequence wraps, and diagnostic ACKs or `ALORA1` enqueue do not
>    confirm durable storage. Measure or bound callback time.
> 5. Supply byte fixtures and host tests for full-queue backpressure, lost
>    ACK after commit, unavailable storage and reboot of each role and
>    both together. Verify original IDs and FIFO order, and test wrap
>    plus resubmission after reset. Hand over the checked commands,
>    exact commit and build flags, protocol and payload versions, chosen
>    delivery mode, resources, compatibility and remaining physical
>    checks. Keep fixture evidence separate from board or field evidence.

## 提示词

> 1. 审查目标固件、仓库规则和构建。定位采集、协作循环、网关消费端与
>    持久存储。固定已审查的 Adaptive-LoRa 提交。记录板卡、依赖、二进制
>    载荷上限、客户端数、SF 分布、上报周期和可接受的最长交付间隔。
>    用容量模型做规划，射频测试前确认场地授权。
> 2. 采集和解码留在应用。用带版本的字节格式明确单位、字节序、采样时间
>    和稳定的应用测量标识。客户端负载设为 `application`。受支持板卡
>    保留出厂分区布局和交付模式。记录模式的 6 B 头计入载荷上限。
>    两端固件设置必须匹配。
> 3. 将采样数据交接给协作循环，再调用 `submitPayload`。处理全部
>    `SubmitResult`。遇到背压时保留样本，或明确应用丢弃策略。
>    验证八条记录的客户端 FIFO 能否覆盖预期停机时间。交付模式和时隙
>    状态决定何时允许写闪存。
> 4. 在网关启动前挂接 `RecordSink`。需要持久交付时，仅在确认提交后
>    返回 `PERSISTED`，仅对已提交的同一测量返回 `DUPLICATE`，
>    其他情况返回 `REFUSED`。持久去重使用应用标识。16 位传输序号会
>    回绕，诊断 ACK 或 `ALORA1` 入队不能确认持久保存。测量或约束回调耗时。
> 5. 提供载荷字节样例。主机测试覆盖队列满、持久提交后 ACK 丢失、
>    存储不可用及两端分别和共同重启。核查标识和 FIFO 顺序，并测试回绕
>    与重启后的重新提交。交接记录包括已执行命令、准确提交、构建选项、
>    协议与载荷版本、交付模式、资源、兼容性和待做的物理检查。
>    分开报告替身测试、板卡测试和现场结果。
