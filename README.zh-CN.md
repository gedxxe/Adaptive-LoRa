# Adaptive-LoRa

[English](README.md)

**研究题目**：面向单射频 LoRa 工业能源监测网络、考虑可靠性的 TDMA 调度与链路自适应。研究单台半双工网关服务更多链路条件各异的客户端时，交付间隔和空口占用如何变化。

<img width="570" src="docs/research/figures/project-profile.svg" alt="Heltec V3.4、SX1262、C++17、Python 和 RadioLib 7.8.1">

<a name="烧录与配置"></a>

[烧录与配置](docs/zh-CN/BENCH_RUNBOOK.md) · [协议和公式](docs/zh-CN/SCHEDULED_LINK.md) · [配置](docs/zh-CN/CONFIGURATION.md) · [射频配置文件](docs/zh-CN/RF_PROFILES.md) · [运行](docs/zh-CN/OPERATIONS.md) · [安全策略（英文）](SECURITY.md) · [威胁模型（英文）](docs/en/THREAT_MODEL.md) · [安全部署](docs/zh-CN/SECURE_DEPLOYMENT.md) · [编译选项](docs/zh-CN/BUILD_OPTIONS.md) · [结果与研究计划](docs/zh-CN/PROGRESS.md)

![网关和客户端共用固定控制参数，DATA 的扩频因子按客户端分配](docs/research/figures/adaptive-architecture.svg)

## 工作流程

网关在 SF9 广播信标。客户端申请有效载荷所需的时隙，收到匹配的授权后才发送。网关为每个客户端分配 DATA SF7–SF10，预留重试时隙，并通过 ACK 位图反馈已接收的报文。同一射频在控制阶段和 DATA 阶段之间切换。带宽、编码率和请求发射功率固定。网关复位后先静默一个超帧，客户端可先完成原时隙表。

![一台网关按空口预算轮换分组，每帧服务一组](docs/research/figures/rotation.svg)

固件只有一种配置，即空口 v7。一台网关最多登记 128 个客户端，每个 15 秒帧选择一组最多八个、符合空口预算的客户端。网关对控制报文签名，验证每个 Request，并接收用各客户端凭据派生密钥加密的 DATA。登记数量决定多少客户端轮流发送，实际交付间隔取决于一轮轮换的长度和各客户端完成报文交换的频率。主机浸泡测试让全部 128 个登记位置经过实际状态机。[空口 v7 与容量](docs/zh-CN/SCHEDULED_LINK.md#secure-wire-v7) · [交付间隔模型](docs/zh-CN/PROGRESS.md#secure-rotation-experiment) · [128 客户端浸泡测试](docs/zh-CN/PROGRESS.md#randomized-multi-client-verification)

## 测试方法

从干净检出的仓库开始。接板前，先配置项目 Python 和 PlatformIO，编译默认镜像并运行主机检查。
[工具链与验证（英文）](docs/agents/VERIFY.md#prerequisites) · [CI 门禁（英文）](docs/en/CI.md)

用 `pio run -e heltec_wifi_lora_32_V3_secure -t upload` 为网关和所有客户端烧录 `0.3.0-alpha.1` 版本。为整个网络生成同一代凭据，并把每块板卡自己的镜像写入其 `alora_nvs` 分区。只上传固件且分区布局相同时，凭据得以保留。使用 `synthetic` 负载的客户端自动排入 32 字节测试样本。对照网关的 `APP_PAYLOAD` 和客户端的 `result=accepted`。载荷上限允许 32 B 时，`probe` 命令可手工排入一份测试报告。[烧录、配置和测试](docs/zh-CN/BENCH_RUNBOOK.md)

无线电准备好报文后会再次检查发射时限。若错过时隙，日志记录 `radio_launch_late`，便于与未收到 Grant 或 ACK 的情况区分。主循环停止 5 秒时，任务看门狗会复位板卡。[时序与恢复](docs/zh-CN/SCHEDULED_LINK.md#schedule-timing)

## 空口时间预算

```math
\begin{aligned}
\eta &= \eta_{\mathrm{header}} + \eta_{\mathrm{session}} + \eta_{\mathrm{tag}},\\
\tau_{\mathrm{slot},\iota}
  &= \tau_{\mathrm{air}}(\lambda_\iota+\eta,\sigma_\iota)+\delta,\\
\tau_{\mathrm{used}}
  &= \tau_{\mathrm{ctrl}}+\tau_{\mathrm{data}}
   +\varrho\,\tau_{\mathrm{retry}}+\tau_{\mathrm{tail}},\\
\tau_{\mathrm{used}} &\leq \tau_{\mathrm{frame}}.
\end{aligned}
```

其中 $\lambda_\iota$ 为应用载荷大小，$\sigma_\iota$ 为 DATA SF，$\delta$ 为时隙保护时间。DATA 开销 $\eta$ 包括帧头、会话字段和认证标签。$\tau_{\mathrm{ctrl}}$ 包含所有反馈窗口，并按编码后、含签名的控制帧长度计算。重试池为最长的可用时隙预留时间。[空口时间推导](docs/zh-CN/SCHEDULED_LINK.md#airtime-and-slot-budget) · [卡尔曼估计器](docs/zh-CN/SCHEDULED_LINK.md#loss-cause-aware-adr)

## 网关与客户端算法

下列算法展示调度流程及其安全检查。[LaTeX 源文件](docs/research/figures/adaptive-algorithm.tex)

<a name="algorithm-1-gateway-scheduling"></a>

### 算法 1（网关调度）

<img src="docs/research/figures/adaptive-algorithm-gateway.png" alt="算法 1。选择分组，验证 Request 和 DATA，安排反馈及重试。" width="520">

<a name="algorithm-2-client-delivery"></a>

### 算法 2（客户端交付）

<img src="docs/research/figures/adaptive-algorithm-client.png" alt="算法 2。验证信标，检查 Grant 与当前请求是否匹配，发送 DATA 并检查反馈。" width="520">

## 编译选项

出厂镜像无需任何选项。编译期选项可选择网关调度器、ADR 规则（交付窗口、EWMA 或卡尔曼）、固定 SF7 基线、三项实验性 SF 策略调整、默认客户端负载和主循环看门狗。已配置的客户端按角色记录选择负载。[编译选项与状态](docs/zh-CN/BUILD_OPTIONS.md)

站点设置不编译进固件。信道频率、发射功率、载荷上限和客户端负载类型保存在每块板卡的角色记录中，由部署配置文件离线写入，并在无线芯片启动前按板卡配置校验。记录还指定区域射频配置、天线增益和馈线损耗：没有有效的区域配置时射频保持关闭，每次发射都计入该配置的占空比。[配置](docs/zh-CN/CONFIGURATION.md) · [区域射频配置](docs/zh-CN/RF_PROFILES.md)

## 常见问题

**这个项目用来做什么？** 在单个 LoRa 射频上为低速遥测安排传输时隙。研究面向能源监测，协议承载通用字节数据。

**怎样接入其他系统？** [集成说明](docs/zh-CN/SCHEDULED_LINK.md#integration)介绍载荷接口、交付结果和样本持久化。编写适配层之前，先明确载荷、确认语义、时序和测试。

**早期的对照配置在哪里？** 空口 v1、v2、v3、v5 和 v6 的构建保留在 Git 标签 `v0.2.0-alpha.7` 中。[ADR-056](docs/zh-CN/DECISIONS.md)

项目原创代码采用 [GPL-3.0-only](LICENSE)。参见[第三方条款和发布义务](THIRD_PARTY.md)。修改须遵循英文[工程契约](AGENTS.md)。
