# Adaptive-LoRa

*占空比约束下单射频 LoRa 网络的信息年龄与交付间隔*

[English](README.md)

本研究在网关占空比受限的条件下比较工业遥测中的两种 TDMA 调度策略。ROTATION 按顺序轮询客户端。FRESHNESS 估算每次传输能让网关上最新读数的信息年龄降低多少。客户端是上报应用或仪表数据的 LoRa 节点。

在[网关重启的 32 个客户端仿真中](docs/research/DUTY_LIMITED_MODE.md#iteration-076-population-and-restart-validation)，FRESHNESS 降低了平均信息年龄。各次仿真中最长交付间隔的平均值从 31,006 秒增至 32,294 秒。

**首对台架板卡** · 在 PIOArduino 中为两块板选择 `heltec_wifi_lora_32_V3_secure`。默认镜像使用空口 v7 和调度版本 4。[首次构建检查](docs/zh-CN/BENCH_RUNBOOK.md#flash-the-firmware)

## 空口时间预算

```math
\begin{aligned}
T_{\rm sym}(s)&=2^s/B,\\
T_{\rm air}(L,s)&=\left[20.25+5\max\!\left(0,\left\lceil
                 \frac{8L+44-4s}{4s}\right\rceil\right)\right]T_{\rm sym}(s),\\
T_{\rm slot}(i)&=T_{\rm air}(\lambda_i+28+4+16,s_i)+\delta,\\
T_{\rm ctrl}+T_{\rm data}+rT_{\rm retry}+T_{\rm tail}
  &\le T_{\rm frame}=15\,\mathrm{s},\\
T_{\rm air}(L,s)+T_{\rm watchdog}&\le A(t)\quad\text{before SET\_TX}.
\end{aligned}
```

参考 PHY 使用 $B=125$ kHz、$s=7$–$10$、前导码 8、编码率 4/5、显式帧头及 CRC。$L$ 为编码后的报文字节数。DATA 包含 $\lambda_i$ 字节应用载荷、28 字节帧头、4 字节会话字段和 16 字节认证标签。帧预算包含签名控制报文、保护时间和 $r$ 轮重试。$A(t)$ 表示所有有效接入规则下剩余的空口时间。

## 网关与客户端算法

下列算法展示调度流程及其安全检查。[LaTeX 源文件](docs/research/figures/adaptive-algorithm.tex)

<a name="algorithm-1-gateway-scheduling"></a>

### 算法 1（网关调度）

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="算法 1。选择分组，验证 Request 和 DATA，安排反馈及重试。" width="520">

<a name="algorithm-2-client-delivery"></a>

### 算法 2（客户端交付）

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="算法 2。验证信标，检查 Grant 与当前请求是否匹配，发送 DATA 并检查反馈。" width="520">

## 工作流程

网关使用单个半双工收发器，最多可登记 128 个客户端。每帧最多有八个位置。[各链路的扩频因子](docs/research/EXPERIMENT_RESULTS.md)会影响空口时间预算下实际可用的位置数。

客户端仅在获得与当前 Request 匹配的 Grant 后，在准入时隙发出 DATA。累积位图区分应用接收和调度重试。应用接收与持久化是不同的结果。

![网关控制和各客户端 DATA 共用一个射频](docs/research/figures/adaptive-architecture.svg)

![网关每帧选择一个符合空口预算的分组](docs/research/figures/rotation.svg)

## 存储转发（默认开启）

**客户端。** 内部闪存专用分区 `alora_fifo` 最多保存八条待发记录，重启后恢复。
每次先发最旧的记录。客户端收到队首记录的 ACK 后，才发送后面的记录。
载荷上限为 32 B 时，每条记录可用的应用载荷为 26 B。

**网关。** `RecordSink` 在运行时识别重复记录 ID。出厂网关确认诊断元数据已接收。
若要持久保存应用数据并在网关重启后去重，须挂接应用接收器，按客户端 ID、记录流和序号持久提交后再确认。

用 `status` 查看 `DELIVERY_MODE`。用 `delivery off` 切到传统单样本模式，
用 `delivery on` 启用持久 FIFO 和记录模式。切换时暂停提交新样本，排空待发队列后保存设置并重启。
先让客户端排空，再切换网关。所有板卡必须使用相同模式才能交换数据。排空期间可再次输入当前模式来取消切换。

升级两种角色时使用新构建的分区表，保留原有 NVS 和应用分区偏移，勿擦除整片闪存。
更换凭据或降级前先排空并备份待发记录。
[升级与回退](docs/zh-CN/CONFIGURATION.md#delivery-mode) · [应用集成](docs/zh-CN/SCHEDULED_LINK.md#integration)

## 测试方法

<a name="烧录与配置"></a>

运行 `pio run -e heltec_wifi_lora_32_V3_secure` 编译固件 `0.3.0-alpha.1`。按台架手册配置和验证首对板卡。`probe` 可将测试报告排入队列。核对网关 `APP_PAYLOAD` 和客户端 `result=accepted`。实板时序与覆盖范围仍为 NOT MEASURED。

[台架手册](docs/zh-CN/BENCH_RUNBOOK.md) · [协议](docs/zh-CN/SCHEDULED_LINK.md) · [编译选项](docs/zh-CN/BUILD_OPTIONS.md) · [区域配置](docs/zh-CN/RF_PROFILES.md) · [结果](docs/zh-CN/PROGRESS.md) · [集成](docs/zh-CN/SCHEDULED_LINK.md#integration)

[GPL-3.0-only](LICENSE) · [第三方条款](THIRD_PARTY.md) · [工程契约](AGENTS.md)
