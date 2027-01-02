# 安装与现场测试

[首页](../../README.zh-CN.md) · [协议](SCHEDULED_LINK.md) · [配置](CONFIGURATION.md) · [区域射频配置](RF_PROFILES.md) · [运行](OPERATIONS.md) · [English](../en/BENCH_RUNBOOK.md)

按下表配置网关和客户端，确认样本交付，再采集现场数据并评分。准备两块 Heltec WiFi LoRa 32 V3.4
（902–928 MHz 型号）、配套天线、两根 USB-C 数据线，以及一台 Mac、Linux 或 Windows 电脑。
有额外设备要求的步骤标有“需要……”。英文页为准。一台网关和一台客户端在近距离使用自适应模式和 `ID_920_923`，通过了已测的验收检查。
检查涵盖稳定交付、网关复位、客户端复位和两者同时复位。通信距离、多客户端运行和射频仪器检查均为 NOT MEASURED。
[板卡测试记录](../en/BUILD_MEMORY.md#iteration-104-board-runs)

首次运行以应用接收和客户端确认的样本为目标。使用 `ID_920_923` 时，复位后空口时间账户先累积报文的发射时间和看门狗预留，之后才可发送。[原因](#what-a-duty-cycle-limited-test-looks-like)

<a name="the-first-tests-in-order"></a>

## 首批测试的顺序

两块新板和一台电脑即可按下表依次测试，使用 `ID_920_923`，限制为 1 %。先准备电脑，此时无需接板或取得现场许可。
把[测试记录](../../logs/test/RUN_RECORD_TEMPLATE.md)复制到私有目录，边做边填。测试编号对应 [STATE](../agents/STATE.md#on-boards)。
表中的时间用于安排测试，复位后的时间来自完整固件的主机运行（`HOST_SM`）。

| 测试 | 操作 | 合格 | 停止 | 保存 | 时间 |
|---|---|---|---|---|---|
| 电脑，无需板卡 | [准备电脑](#prepare-the-computer)，直到最后一步 | 构建以 `SUCCESS` 结束，检查输出 `PASS` 和 `OK` | 工具检查失败 | 提交号 | 1 至 2 h，大部分是下载和首次构建 |
| B7 板卡 | 阅读标签，贴上网关和客户端标签。如有 USB 电表，读取电压，并在 B1 期间读取静止和发射时的电流。 | V3.4，902–928 MHz，天线扣紧 | 其他型号、天线松动、低于 4.75 V | 测试记录 | 10 min |
| B8 地点，在安装凭据之前 | [确认现场](#confirm-the-site) | 负责人已确认该地点的发射许可和带通滤波器要求，并与区域配置、功率、天线增益一起写下 | 其中一项未确认。此时不要安装凭据：没有凭据的板卡不发射。 | 测试记录 | 10 min |
| B9 固件和角色 | 新板的[上电前](#before-powering-a-board)、[查找端口](#find-the-ports)和[烧录固件](#flash-the-firmware)可在 B8 之前完成。B8 之后：[配置新网络](#provision-a-new-network)、[检查两块板](#check-both-boards)。仅旧板：[迁移](#migrate-a-board-provisioned-before-030)并添加区域配置 | 每块板输出 `Installed into alora_nvs and read back`，随后出现该节表中的各行 | 安装工具拒绝、`radio=fault`、设置完成的板卡仍为 `tx_allowed=0`、`generation` 不同 | 提交号、镜像哈希、目录 `gen1`（新网络）或两份备份 `old-nvs-…`（迁移） | 30 min |
| B1 首次交付 | [确认交付](#confirm-delivery) | 网关 RESET 后约 290 s 出现首条 `result=sent` 的 `V11_BEACON_TX`，约 75 s 后出现首条 `V11_DATA_RX`，再过 75 s 出现首条 `result=accepted` 的 `V11_ACK` | 网关 RESET 10 min 后仍无 Beacon，或采集结束时仍无 `V11_ACK`：[检查](#if-the-pair-does-not-deliver) | 目录 `run1` | 25 min |
| B4 室外 | 以 32 B 进行[现场测试](#run-the-field-test)。测试 64 B 时，按[更改功率](#change-the-power)的方法修改 `payload_bytes`，再走同一路线。 | 每个位置有 DATA 和无 DATA 的表内时隙数、RSSI、SNR 和 SF | 出现[停止条件](#stop-conditions) | 目录 `distance1`，每个位置一行 | 每个位置 15 至 30 min，每次更改功率或载荷 30 min |
| B2 和 B3 时序 | 运行[硬件验收评分](#score-a-hardware-acceptance-run)中的 `steady`，然后[阅读时序行](#read-the-timing-lines) | `serial_schedule` 和 `application_delivery` 为 PASS，各值低于限值 | `late_tx` 大于 0、`not_heard` 多于一次、出现 BOOT 行 | 目录 `run2` | 采集 2 h 30 min，无需人员 |
| 重启 | 同一节的三次 `reset` 运行。`reset-gateway` 也是 B1 所需的重启。 | 同上为 PASS，且满足复位运行的列表 | 直到结束仍有板卡未恢复交付 | 每次运行一个目录 | 每次采集 2 h 47 min |
| B14 调度 | [两板一致性测试（英文）](../en/EXPERIMENT_PROCEDURES.md#two-board-conformance-test) | `capture_join.py --slots 2` 输出结果。回放可以之后进行，差异必须为 0 | 一次运行两次无效 | 每次运行一个目录 | 八次运行，每次 5 h |
| B13 数据年龄 | [P1：一个网关和八个客户端（英文）](../en/EXPERIMENT_PROCEDURES.md#age-of-the-data-with-eight-clients)。自适应、轮转和静态 TDMA 模式使用相同布置和定时负载，各区组采用不同运行顺序。 | 核对静态 TDMA 的计划哈希和 DATA 时隙，按运行前记录的限值报告配对年龄比、样本交付比例和发射空中时间。 | 六个有效区组、一个区组两次无效，或触发现场停止条件 | 预试记录、冻结的计划、每次采集的九份日志和一份应用台账，以及配对结果 | 所有模式的预热和观测时长相同，运行前定好 |

B2 和 B3 无需改动板卡，也可在 B4 前一晚运行。没有仪器时，报文的开始、结束和收发转换时间以及电流和功率保持 NOT MEASURED。

<a name="prepare-the-computer"></a>

## 准备电脑

准备工具时无需连接板卡，也无需等待负责人确认现场许可。有互联网即可完成本节。已有克隆时，从
[在另一台电脑上继续（英文）](../agents/README.md#continue-on-another-computer)开始。
Windows 命令适用于系统自带的 Windows PowerShell 5.1 和 PowerShell 7。
[Windows CI](../../.github/workflows/windows.yml) 无需连接板卡即可检查串口操作前的准备工作。

1. **Windows：先选定短路径目录。** 本页把源码放在 `C:\Adaptive-LoRa`，把工具链放在 `C:\pio`。检查能否写入 `C:\`：

   ```powershell
   mkdir C:\pio
   ```

   它会显示新目录。提示目录已存在也可以。显示 `Access to the path` … `is denied`（中文系统显示对路径的访问被拒绝）时，在允许写入的位置建一个路径短、不含空格且不在 OneDrive 中的目录，
   例如 `D:\lora`，并在本页所有代码块中用 `D:\lora\` 代替 `C:\`。

2. 安装 Git 和 64 位 Python 3.11。固定版本的软件包需要 3.11，仅用标准库的工具从 3.10 起可用（[说明（英文）](../en/CI.md#set-up-the-tools)）。本页不需要 C++ 编译器。

   Windows PowerShell。已安装的程序可跳过。对 `winget` 首次显示的条款回答 `Y`：

   ```powershell
   winget install --id Git.Git -e
   winget install --id Python.Python.3.11 -e
   ```

   没有 `winget` 或它报错时，用浏览器下载两个安装程序并保留默认选项：[Git for Windows](https://git-scm.com/downloads/win) 的 x64 Setup，
   以及 [Python 3.11.9](https://www.python.org/downloads/release/python-3119/) 的 “Windows installer (64-bit)”，这是最后一个带安装程序的 3.11 版本。
   Python 安装时保留 “py launcher”。没有管理员权限时，取消 “Use admin privileges when installing py.exe”。

   关闭并重新打开 PowerShell，使它找到这两个程序。然后检查：

   ```powershell
   git --version
   py -3.11 -c "import sys; print(sys.version)"
   ```

   第一行以 `git version 2.` 开头，第二行以 `3.11.` 开头并含有 `64 bit`。否则不要继续：找不到 `git` 或 `py` 时，重新打开 PowerShell，再不行就重新安装。
   在 macOS 和 Linux 中用 `git --version` 和 `python3.11 --version` 检查。

3. 获取源码。克隆约下载 130 MB，占用 175 MB 磁盘空间。

   macOS 和 Linux：

   ```sh
   git clone https://github.com/gedxxe/Adaptive-LoRa.git
   cd Adaptive-LoRa
   ```

   Windows PowerShell：

   ```powershell
   cd C:\
   git clone https://github.com/gedxxe/Adaptive-LoRa.git
   ```

4. <a name="create-the-environment"></a>为工具创建环境。每次更新克隆后重复此步，因为版本可能已改变。

   macOS 和 Linux：

   ```sh
   python3.11 -m venv .pio/host-venv && . .pio/host-venv/bin/activate
   python -m pip install -r tools/ci/platformio.in -r tools/ci/requirements.in
   ```

   如果 Linux 没有 `python3.11` 软件包（例如 Ubuntu 24.04），安装
   [uv](https://docs.astral.sh/uv/getting-started/installation/)，并把第一行换成
   `uv venv --seed --python 3.11 .pio/host-venv && . .pio/host-venv/bin/activate`。

   Windows PowerShell：

   ```powershell
   cd C:\Adaptive-LoRa
   py -3.11 -m venv .pio/host-venv
   .pio/host-venv/Scripts/python.exe -m pip install -r tools/ci/platformio.in -r tools/ci/requirements.in
   ```

   <a name="a-new-window"></a>**在 Windows 中，现在以及每次打开新窗口时粘贴此代码块。** 此后 `python`、`pio` 和 `esppython` 就是项目工具：

   ```powershell
   cd C:\Adaptive-LoRa
   $env:PLATFORMIO_CORE_DIR = 'C:\pio'
   $env:Path = (Resolve-Path .pio/host-venv/Scripts).Path + ';' + $env:Path
   function esppython { & "$env:PLATFORMIO_CORE_DIR/penv/Scripts/python.exe" @args }
   ```

   `C:\pio` 是存放工具链的短目录，由首次构建填充。使用默认目录时，安装会以 `WindowsLongPathError` 停止，因为 Windows 的路径最多 260 个字符。

   以后的命令都在克隆目录中运行。在 macOS 和 Linux 的新终端中重复 `activate` 部分，首次构建后还要重复 [`esppython`](#first-build) 那一行。

5. 在仓库外建一个私有目录，存放密钥和采集数据，不得提交到 Git。命令中使用 `$HOME/alora-private`，两种 shell 都适用。

   ```sh
   mkdir "$HOME/alora-private"
   ```

   在 Windows 中即 `C:\Users\NAME\alora-private`。不要放在 OneDrive 中。

6. <a name="first-build"></a>不加选项构建一次。首次构建会下载工具链，需要 6 GB 磁盘空间，在 CI 的 Windows 电脑上用时 9 min。网络或电脑较慢时用时更久。

   ```sh
   pio run -e heltec_wifi_lora_32_V3_secure
   ```

   等待 `SUCCESS`。构建失败时，先按报错处理。首次构建完成后，此克隆可离线构建。新的克隆仍需下载 RadioLib。

   构建会为访问闪存的工具安装另一个 Python，短名称为 `esppython`。在 Windows 中，[新窗口的代码块](#a-new-window)已定义它。
   在 macOS 和 Linux 中，在此处和每个新终端中定义：

   ```sh
   esppython() { "${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/penv/bin/python" "$@"; }
   ```

   检查它。它会输出版本号，此工具链为 5.3.0。

   ```sh
   esppython -m esptool version
   ```

   文件不存在时，用 `pio system info` 查看 PlatformIO Core Directory，并填入 `PLATFORMIO_CORE_DIR`。

7. 检查环境和测试工具。

   ```sh
   python tools/check_consistency.py
   python -m unittest discover -s tools -p "test_capture*.py"
   python -m unittest discover -s tools -p "test_bench_acceptance.py"
   python -m unittest discover -s tools -p "test_secure_provision.py"
   ```

   第一条命令应输出 `PASS`，其余三条以 `OK` 结束。有检查失败时，先查看输出，暂缓连接板卡。

   在 Windows 上运行完整工具测试套件时，使用同一 Python 环境。
   编译器测试接受 `CXX`，其值为支持 GCC 风格选项、本机 C++17 编译器或包装程序的路径或可执行文件名。
   PATH 中的 `g++` 版本过旧时，在当前 PowerShell 会话中设置该变量。

   ```sh
   python -m unittest discover -s tools -v
   ```

   计划 8 的 POSIX shell 和进程组测试预计跳过 3 项。缺少 RadioLib 7.8.1 源码时也会跳过交叉检查。
   缺少 C++17 编译器或 Windows 编译运行探测失败时，需要该工具链的测试可能跳过。
   完整测试套件使用模拟端口。

   至此电脑准备完毕。接下来需要板卡和天线。

<a name="before-powering-a-board"></a>

## 上电前

1. 每次都先接天线或 50 Ω 负载再上电，只用一块板时也一样。已配置的板卡可能在启动时发射，接口开路时发射可能损坏功放。
   通电时不要拆下。
2. 核对标签为 902–928 MHz 型号，并确认天线在 U.FL 接头上扣紧。配套偶极天线的标称增益约 3 dBi，未经测量。
3. 已有凭据的板卡一上电就可能发射。给这样的板卡上电之前，先[确认现场](#confirm-the-site)。
   没有核对过新板的出厂镜像是否发射。先给新板烧录本固件：没有凭据时，它保持射频关闭。
4. 两块板至少相距 2 m，从最低功率 −9 dBm 开始。不要用电缆直接连接两块板的天线口。
5. 每块板由一个 USB 口或 USB 电源供电，5 V 下至少 500 mA。不要接电池或第二个电源。

<a name="find-the-ports"></a>

## 查找端口

先完成[上电前](#before-powering-a-board)。在 Windows 的新窗口中先粘贴[新窗口的代码块](#a-new-window)。

1. 接上一块板，运行 `pio device list`。拔下后再运行一次，消失的端口就是这块板的端口。给两块板贴上网关和客户端标签，
   并记下端口。命令中的 `COMx` 换成所指板卡的端口，例如网关为 `COM5`，客户端为 `COM6`。
   Windows 为同一块板保留编号，但换用其他 USB 插口后编号可能改变。

   | 系统 | 端口 | 没有端口时 |
   |---|---|---|
   | Windows | `COM5` 等。`pio device list` 显示 `VID:PID=10C4:EA60`，即板上的 CP2102。 | 查看设备管理器。“CP2102 USB to UART Bridge Controller” 带黄色标记：下载 [CP210x 驱动](https://www.silabs.com/software-and-tools/usb-to-uart-bridge-vcp-drivers)中的 “CP210x Universal Windows Driver”，右键单击 `silabser.inf`，选择安装。没有列出：换一根线，许多线只供电。 |
   | macOS | `/dev/cu.usbserial-…` | 换一根线：许多线只供电 |
   | Linux | `/dev/ttyUSB0` 等 | 将用户加入端口所属的组，通常是 `dialout` |

   每块板的条目形式如下，编号因电脑而异：

   ```text
   COM5
   ----
   Hardware ID: USB VID:PID=10C4:EA60 …
   Description: … (COM5)
   ```

   两块板都接上时，列表中必须有两个 `VID:PID=10C4:EA60` 条目，端口不同。只有这样才继续。

2. <a name="if-a-port-is-busy"></a>**端口被占用时。** 一个端口只能由一个程序使用。此时 Windows 显示
   `could not open port 'COM5': PermissionError(13, 'Access is denied.')`，macOS 和 Linux 显示 `Resource busy` 或
   `Could not exclusively lock port`。关闭监视器、采集工具，以及编辑器或 Arduino IDE 的串口监视器。都未打开时，拔下板卡再插上。
   消息中的 `FileNotFoundError` 表示没有板卡使用该端口：运行 `pio device list`。

<a name="flash-the-firmware"></a>

## 烧录固件

网关和客户端使用同一镜像，由凭据决定角色。使用空口 v10 或更早镜像的板卡与本镜像不能互通，因此两块板都要烧录。
这样的板卡若在 1 % 限制下发射过，先断电 1 h，然后立即上传。[原因](OPERATIONS.md#migrate-or-roll-back-firmware)

先[准备电脑](#prepare-the-computer)，包括[首次构建](#first-build)，并[查找端口](#find-the-ports)。

1. 关闭所有串口监视器，因为这些工具需要端口。只连接要烧录的板卡，并检查它。

   ```sh
   esppython -m esptool --port COMx flash-id
   esppython -m esptool --port COMx get-security-info
   ```

   只有两条命令都成功，并显示 ESP32-S3、8 MB 闪存、`Secure Boot: Disabled` 和 `Flash Encryption: Disabled` 时才继续。
   安全下载模式（secure download mode）也必须关闭：`Flags` 的第 2 位（`0x4`）为 0。
   三项中任一项开启时，凭据安装工具会拒绝该板。不要向其他项目正在使用的板卡上传。
   `0.3.0` 之前的板卡先要[备份旧数据](#migrate-a-board-provisioned-before-030)。

   运行过其他固件的板卡，在 `alora_nvs` 和 `alora_fifo` 将占用的位置可能留有旧数据，安装工具或首次启动会因此拒绝该板。
   板上没有任何人需要的内容时，擦除整个闪存一次。此操作不可撤销。不要对已有 Adaptive-LoRa 凭据的板卡执行。

   ```sh
   pio run -e heltec_wifi_lora_32_V3_secure -t erase --upload-port COMx
   ```

2. 上传。对另一块板重复第 1 和第 2 步。

   ```sh
   pio run -e heltec_wifi_lora_32_V3_secure -t upload --upload-port COMx
   ```

上传写入引导程序、分区表和应用程序。使用此分区表时会保留 `alora_nvs`，其中以明文存放角色和凭据。
新板报告 `CONFIG_INVALID`（`result=nvs_missing_or_unreadable`）和 `PROVISIONING`（`result=radio_disabled`）。这属于正常，射频保持关闭。

运行过本项目旧固件的板卡，其旧的核心转储中可能含有密钥。上传后[清除一次](OPERATIONS.md#migrate-or-roll-back-firmware)。新板无需此步。

记录提交号和镜像的 SHA-256。Linux 用 `sha256sum` 代替 `shasum -a 256`。PowerShell：

```powershell
git rev-parse HEAD
Get-FileHash .pio/build/heltec_wifi_lora_32_V3_secure/firmware.bin | Format-List
```

macOS：

```sh
git rev-parse HEAD
shasum -a 256 .pio/build/heltec_wifi_lora_32_V3_secure/firmware.bin
```

<a name="confirm-the-site"></a>

## 确认现场

1. 由负责人确认现场允许的频率、EIRP 和空口时间，包括天线和带通滤波器要求。
2. 把确认的区域配置、频率、功率、天线增益、馈线损耗和滤波器写入测试记录。安装凭据时使用这些值。
3. 有任何一项未确认（B8）就停下，暂不安装凭据，也不给已有凭据的板卡上电。

第一对板卡的设置为 `"band_filter": false`，需与印度尼西亚技术标准对 920–923 MHz 网关的带通滤波器要求核对。
工具只记录该字段，即使 `--check` 输出 `PASS`，仍需负责人确认现场许可。[规则原文](RF_PROFILES.md#profiles)。

<a name="provision-a-new-network"></a>

## 配置新网络

1. 把第一对板卡的设置复制到私有目录。

   ```sh
   cp tools/profiles/first-pair.json "$HOME/alora-private/pair.json"
   ```

   此文件是示例。把每个值与负责人[确认](#confirm-the-site)的值比较，不同时修改副本，包括 `band_filter`。它描述一个网关（ID 1）和一个客户端（ID 2），使用最低功率。在 Windows 中用 `notepad "$HOME\alora-private\pair.json"` 修改副本。
   在 PowerShell 5.1 中不要用 `>` 写入：这会生成 UTF-16 文件，工具会拒绝它。

   ```json
   {
     "profile_version": 2,
     "network": 1,
     "gateway": 1,
     "clients": 1,
     "frequency_khz": 921500,
     "tx_power_dbm": -9,
     "rf_profile": "ID_920_923",
     "antenna_gain_dbi": 3.0,
     "feeder_loss_db": 0.0,
     "band_filter": false,
     "payload_bytes": 32,
     "workload": "synthetic",
     "interval_ms": 10000
   }
   ```

   在 1 % 限制下测试时，`interval_ms` 保持 10,000。较短的采样间隔有助于在两个 Beacon 之间保持队列有数据。请在 `QUEUE` 中核对实际队列深度和拒收次数。

   只有网关装有滤波器时才把 `band_filter` 设为 `true`。增益 3.0 dBi、无馈线损耗时，工具最多接受 16 dBm：
   16 dBm 加 1.0 dB 余量再加 3 dBi，等于客户端的 EIRP 上限 20 dBm。天线增益未经测量，应使用更低的功率。
   [全部字段](CONFIGURATION.md#deployment-profiles) · [空白模板](../../tools/profiles/site-template.json.example)

2. 检查文件，再生成镜像。目录 `gen1` 必须尚不存在。

   ```sh
   python tools/secure_provision.py --check --profile "$HOME/alora-private/pair.json"
   python tools/secure_provision.py --bin --out "$HOME/alora-private/gen1" --profile "$HOME/alora-private/pair.json"
   ```

   检查应输出 `PASS`。如果工具拒绝该配置，先根据原因处理，例如 `rf_eirp_exceeds_limit`，再安装凭据。

3. 只连接网关板。第一条命令检查芯片、分区表和已烧录的固件，不写入。

   ```sh
   esppython tools/install_secure_nvs.py --port COMx --image "$HOME/alora-private/gen1/gateway-1.bin"
   ```

   只有它输出 `Checks passed` 时才安装：

   ```sh
   esppython tools/install_secure_nvs.py --port COMx --image "$HOME/alora-private/gen1/gateway-1.bin" --apply
   ```

4. 只连接客户端板，做同样操作。

   ```sh
   esppython tools/install_secure_nvs.py --port COMx --image "$HOME/alora-private/gen1/client-2.bin"
   ```

   只有它输出 `Checks passed` 时才安装：

   ```sh
   esppython tools/install_secure_nvs.py --port COMx --image "$HOME/alora-private/gen1/client-2.bin" --apply
   ```

   每次安装应输出 `Installed into alora_nvs and read back`。命令会停止正在运行的固件，之后按 RESET，再[检查两块板](#check-both-boards)。

新网络有更多客户端时，在第 1 步设置 `clients`，工具还会生成 `client-3.bin` 等镜像。对每块板用其自己的镜像重复第 4 步，
先用一个客户端测试网关。

安装工具只写 `alora_nvs` 并回读比对。已有凭据的板卡按
[更换或撤销凭据](OPERATIONS.md#replace-or-revoke-credentials)操作。安装中断后工具拒绝该板时，见[安装工具报告数据无法确定时](OPERATIONS.md#if-the-installer-reports-ambiguous-data)。
其他情况下停止并保持板卡原样。
只有从未存放过 Adaptive-LoRa 凭据的板卡，才可按[烧录固件](#flash-the-firmware)第 1 步擦除后重新设置。
镜像含有密钥。

**每块板只能取得自己的镜像。** 两块板使用同一客户端镜像时，会在同一时隙发送。网关只接受其中一块的数据，另一块却可能收到它的 ACK，
删除自己的样本并显示 `delivered`。安装工具把每个镜像对应的芯片地址保存在镜像旁的 `installed-boards.json` 中，并拒绝第二块板。
请将此文件与镜像一起保密存放：只复制镜像而不复制此文件时没有这项保护。更换板卡时使用 `--allow-second-board`，且仅限第一块板已擦除或停用之后。

<a name="migrate-a-board-provisioned-before-030"></a>

## 迁移 0.3.0 之前配置的板卡

新板可跳过。这些板卡已有凭据：先[确认现场](#confirm-the-site)。旧固件把角色和凭据存放在默认 `nvs` 分区，Arduino 内核可能格式化该分区（ERR-023）。
上传新固件前，先为每块板各保存一份私有备份。只连接网关：

```sh
esppython -m esptool --chip esp32s3 --port COMx read-flash 0x9000 0x5000 "$HOME/alora-private/old-nvs-gateway.bin"
```

再只连接客户端：

```sh
esppython -m esptool --chip esp32s3 --port COMx read-flash 0x9000 0x5000 "$HOME/alora-private/old-nvs-client.bin"
```

然后上传当前固件并复制旧分区。此命令只检查：

```sh
esppython tools/install_secure_nvs.py --port COMx --from-default-nvs
```

只有它输出 `Checks passed` 时才复制：

```sh
esppython tools/install_secure_nvs.py --port COMx --from-default-nvs --apply
```

仅在 `alora_nvs` 未使用时可行。复制的记录还需要区域射频配置。在此之前，`rf_profile_missing` 和 `tx_allowed=0` 是迁移后板卡的正常状态：
先[添加配置](OPERATIONS.md#add-a-regional-rf-profile-to-an-older-record)，再检查该板。

工具找不到可迁移的数据时，把该板的备份写回（客户端使用 `old-nvs-client.bin`），再重复这两条命令。仍找不到时，旧记录不是空口 v7 格式。
此时，或备份已丢失时，重新配置整个网络。

```sh
esppython -m esptool --chip esp32s3 --port COMx --after no-reset write-flash 0x9000 "$HOME/alora-private/old-nvs-gateway.bin"
```

<a name="check-both-boards"></a>

## 检查两块板

对一块板打开串口监视器，按 RESET，输入 `status` 并回车。监视器不显示输入的内容。其他工具使用端口前，用 Ctrl+C 退出。
对另一块板重复。

```sh
pio device monitor --port COMx --baud 115200
```

要同时查看两块板，打开第二个终端，先粘贴[新窗口的代码块](#a-new-window)，再用另一个端口运行此命令。端口被拒绝时，见[端口被占用时](#if-a-port-is-busy)。

| 串口行 | 两块板的预期 |
|---|---|
| `STATUS` | `fw=0.4.0-alpha.1`、`protocol=11`、`profile=secure`、`radio=ready`、`loop_watchdog=1` |
| `SECURE_PROFILE,schedule_version=8` | 两块板的 `generation` 相同，`profile_binding=bound`，客户端 `auto_sample=1` |
| `CONFIG` | `role` 和 `node_id` 正确，`stored_schema=3`，频率、功率和 `payload_ceiling_bytes=32` 相同 |
| `RF_PROFILE` | `profile=ID_920_923`、`tx_allowed=1`。`eirp_limit_ddbm` 不同：网关为 260，客户端为 200。 |
| `AIRTIME` | `airtime_wait` 和 `available_us`。复位后 `available_us` 为 0，每秒约增加 9.1 ms。 |
| `SCHEDULE_CONFIG`，仅网关 | `period_us=7500000`、`registered_count=1`、`max_group=64`、`sf_policy=DATA_SNR`、`scheduler=adaptive` |
| `DELIVERY_MODE` | 两块板均为 `on`。[交付模式](CONFIGURATION.md#delivery-mode) |

<a name="confirm-delivery"></a>

## 确认交付

采集前先让[电脑保持唤醒](#keep-the-computer-awake)。RESET 后要等到[空口时间足够](#what-a-duty-cycle-limited-test-looks-like)才能发射。

1. 两块板相距 2–5 m，中间无遮挡，都连接到电脑。把各次运行的描述文件复制到私有目录。`steady.json` 的内容为：

   ```json
   {"evidence": "PHYSICAL", "case": "steady", "client_ids": [2], "scheduler": "adaptive", "rf_profile": "ID_920_923"}
   ```

   ```sh
   cp tools/profiles/runs/*.json "$HOME/alora-private"
   ```

2. 关闭所有监视器，启动 20 min 的采集。在第一分钟内先对客户端、再对网关按 RESET。替换两个端口名。

   ```sh
   python tools/capture_bench.py --gateway GATEWAY_PORT --client CLIENT_PORT --seconds 1200 --metadata "$HOME/alora-private/steady.json" --out "$HOME/alora-private/run1"
   python tools/capture_join.py "$HOME/alora-private/run1" --out "$HOME/alora-private/run1/frames.csv"
   ```

   若 `GATEWAY_PORT` 为 `COM5`、`CLIENT_PORT` 为 `COM6`，首条命令以
   `python tools/capture_bench.py --gateway COM5 --client COM6` 开头。
   正常采集在结束前不输出任何内容，看到 `Capture COMPLETE` 后再运行合并命令。
   如果出现 `Capture ERROR`，请先查看原因。即使端口未打开，工具也会创建目录，重试时在两条命令中使用新目录名。

   采集期间要查看 Beacon 和 DATA，打开第二个窗口。Ctrl+C 只结束此查看。Windows PowerShell：

   ```powershell
   Get-Content "$HOME/alora-private/run1/gateway.log" -Wait | Select-String 'V11_BEACON_TX|V11_DATA_RX'
   ```

   macOS 和 Linux：

   ```sh
   tail -f "$HOME/alora-private/run1/gateway.log" | grep --line-buffered -E 'V11_BEACON_TX|V11_DATA_RX'
   ```

3. 客户端收到首条确认后，屏幕显示 `ACKED DATA` 和该 DATA 的 SF。
4. 阅读两份日志。`gateway.log` 中连续三行 `V11_DATA_RX` 的 `session` 相同，`source_id=2`，`result=accepted`，
   且 `client.log` 对其中每一行都有一行 `V11_ACK`，`result=accepted`，`frame_id` 相同，`sequence` 等于时隙号时，这对板卡工作正常。网关行的 `client_boot` 等于 `V11_ACK` 行的 `boot_id`。
   `frame_id` 计数 7.5 s 格点，而不是已发送的 Beacon。没有这样的行时，见[不能交付时](#if-the-pair-does-not-deliver)。
5. 对照 `gateway.log` 中最后一条 `event=DELIVERY`。采集工具在结束时请求这条日志。
   `app_accepted` 必须等于它之前该 `session` 中 `fresh=1` 的 `V11_DATA_RX` 行数。

   计数不符时，保留两份日志，查明是否有日志缺失或会话变化，再判定是否通过。
6. 保留首次交付采集 `run1`。可用两块板的 `.chunks.jsonl` 文件计算从 BOOT 到首条 `STATUS` 的时间。
   此次采集包含启动复位。另行采集，按[硬件验收评分](#score-a-hardware-acceptance-run)操作。

`probe` 在客户端上额外排入一个测试样本，返回 `SECURE_PROBE`（`result=queued`）。`busy` 表示射频或模式切换阻止了闪存写入，
`store_failed` 表示闪存未能存入该样本，请重试。使用测试样本的客户端通常返回 `queue_full`，链路正常时也是如此：它每 10 s 产生一个样本，发出的时隙可能少于产生的样本。由应用提供样本的客户端使用 `"workload": "application"`，
显示 `auto_sample=0`。

<a name="read-the-display"></a>

### 读取屏幕

128 像素宽的屏幕每行可显示 21 个字符。第一行显示页码和最近一次
DATA 的 SF。网关上的 `RX` 对应最近一次通过验证的 DATA 接收。
客户端上的 `TX` 对应最近一次射频驱动成功启动的 DATA 发射。
`--` 表示本机启动以来尚无对应事件。`CR4/5` 是配置的编码率。

第二行显示 `GW` 或 `CL`、本机节点 ID 和页名或状态；显示最近一次调度问题时，第一行仍保留页码。

| 客户端状态 | 含义 |
|---|---|
| `NO TX` | 未能在时隙内开始发送 DATA |
| `SESS HOLD` | 启动尚未获确认，等待下次尝试 |
| `GROUP WAIT` | 空口 v11 不产生此状态 |
| `AIR WAIT` | 本机空口时间不足，发射被推迟，可持续到下次尝试。若同时显示 `BCN SYNC`，仍在接收 Beacon。[1 % 限制下 32 B 的启动等待](#what-a-duty-cycle-limited-test-looks-like) |
| `SEARCH` | 无上述问题时，搜索 Beacon |

| 页面和字段 | 网关 | 客户端 |
|---|---|---|
| LINK · 接收 | 首个通过验证的 DATA 到达前显示 `WAIT FOR DATA`，之后 `LAST DATA P` 显示最近一次的发送方节点 ID。客户端队列为空、等待空口时间或 DATA 丢失都可能使网关长时间收不到 DATA。网关可观测这段间隔和本机的空口时间检查。 | 首个通过验证的 Beacon 到达前显示 `BCN WAIT`，跟随 Beacon 时显示 `BCN SYNC`。丢失锚点或等待超过两个预期 Beacon 间隔与末次接收余量之和时，显示 `BCN SEARCH`。预期间隔由当前跨度和观察到的间隔或初始间隔决定。 |
| LINK · `RSSI`、`SNR`、`AGE` | 最近一次通过验证的 DATA 的测量值和接收后经过的秒数。 | 最近一次通过验证的 Beacon 的测量值和接收后经过的秒数。新会话的 Beacon 通过验证后重新计时。 |
| LINK · `FRAME`、`FRAME MS` | 已知时显示本机链路帧号，以及 7,500 ms 的帧网格周期。两个 Beacon 之间可间隔多帧。 | 已知时显示当前链路帧号，帧网格周期相同。 |
| DATA · `DATA RX` / `DATA TX`、`AUTH DROP` | 通过验证的 DATA 接收次数、验证处理拒绝的 DATA 数。 | 射频驱动成功启动的 DATA 发射次数、验证处理拒绝的 Beacon 数。 |
| DATA · `APP OK`、`REFUSED`、`EXTRA DATA` | 应用接收的记录数、可重试的应用拒收数，以及时隙已有应答或该客户端在本帧已发来 DATA 时的额外 DATA 数。 | 客户端没有网关的接收应用计数。 |
| DATA · `DATA ACK`、发送结果、`ACKED DATA SF` | 网关为整个网络发送反馈，见 ACK 页。 | 本机启动以来获确认的 DATA 尝试次数、当前会话最近一次的结果和最近一次获确认的 DATA SF。`ACK CONFIRMED` 表示匹配到肯定确认，网关可对已接收、重复或永久丢弃的记录确认。`ACK MISSING` 表示表内时隙确认位未置位。`ACK UNKNOWN` 表示尝试结果无从确定。`APP NOT ADMITTED` 表示样本超过允许的长度。 |
| DATA · `RADIO ERR` | 链路的射频错误数。 | 链路的射频错误数。 |
| ACK · `ACK FRAME`、`TABLE SLOTS`、`TABLE ACKS`、`ECHOES` | 当前会话最近发出的反馈附带被确认跨度的首帧号、表内时隙数、肯定确认的表内时隙数和标签回显数。 | 当前会话最近收到且通过验证的 Beacon 反馈摘要。表内计数涵盖整个网络。 |
| ACK · `RADIO`、`LOG DROP` | 本机射频驱动的就绪状态、工作状态和丢弃的日志行数。 | 同样显示本机诊断值。 |

`N/A` 表示该字段暂无可用值，即使有 `AGE` 也可能没有接收测量值。
`AGE` 使用本机接收时间，在 32 位微秒计时边界处继续计时。
对端复位时，运行中的板卡保留自己的计数。网关进入新会话时清除
ACK 摘要，直至新反馈出现。

配置无效时，固定的 `PROVISIONING` 屏幕显示错误类别、射频状态、
串口 `status` 提示和丢弃的日志行数。`RADIO FAULT` 或
`RESTART HOLD` 屏幕显示本机角色、ID 和同一串口提示。
正常运行从 LINK 开始，依序切换到 DATA 和 ACK。每页绘制完成后
至少保留 5 s，1 s 后可刷新。射频活动繁忙时，刷新和换页会推迟，
直至有时间执行下一步绘制。

<a name="if-the-pair-does-not-deliver"></a>

### 不能交付时

| 现象 | 检查 |
|---|---|
| `CREDENTIAL MISSING`、`CREDENTIAL INVALID`、`PROFILE MISMATCH` | 该板的角色和 `generation`。空板安装它自己的镜像。若它[替换另一块客户端板卡](OPERATIONS.md#replace-a-defective-client-board)，随后在网关上按 RESET。安装工具拒绝时，为两块板[更换凭据](OPERATIONS.md#replace-or-revoke-credentials)。 |
| `RF PROFILE REFUSED`、`RF PROFILE MISSING` | `CONFIG_INVALID` 中的原因。[检查项](RF_PROFILES.md#checks-before-the-radio-starts) |
| `CONFIG INVALID` | `CONFIG_INVALID` 中的原因。`delivery_store_unavailable` 见[样本存储无法打开时](OPERATIONS.md#if-the-sample-store-does-not-open)。其他原因见[启动错误表](CONFIGURATION.md#start-errors)。 |
| `RADIO FAULT`、`RADIO_INIT` 的 `result=failed` | USB 供电、板卡型号。保留 `code` 值。 |
| 网关记录 `V11_BEACON_TX` 的 `result=sent`，客户端却一直显示 `SEARCH` | 频率和 `generation` 是否相同、天线、距离 |
| `ACK MISSING`、`ACK UNKNOWN` 或 `SESS HOLD` | 按网关会话、`frame_id` 和时隙比较两份日志。`V11_SLOT` 的 `result=unanswered` 表示网关在表内时隙中没有收到有效 DATA。查客户端日志确认它是否发送。有 `V11_DATA_RX` 行时，网关已验证 DATA。比较该行的 `result` 和客户端的 `V11_ACK`。 |
| `security_launch_late` / `radio_launch_late` | 错过了发送时隙：DATA 加密耗时过长 / 射频未就绪。不是无线丢失。保留日志，反复出现时停止。 |

<a name="run-the-field-test"></a>

## 现场测试

近距离运行通过后再做。网关与电脑固定在一处。客户端用 USB 移动电源供电并随身携带，读取其屏幕。
有些移动电源在低负载时会关断，使板卡复位。把客户端从电脑换到移动电源也会使其复位：
先接好移动电源，启动网关的[距离测试记录](#save-the-results)，再复位网关，约 5 min 后出现第一个 Beacon。

1. 选择功率，例如 14 dBm。改变功率需要为两块板更换凭据。
   按[更改功率](#change-the-power)操作，再开始测试。同一组距离测试中，功率、天线及其朝向保持不变。
2. 每个位置停留约 15 min，即约十个 Beacon，途中不要关闭客户端。单个客户端在这段时间内，SF7 下约有 40 个时隙，
   SF10 下只有九个（`HOST_SM`），因此在屏幕显示 `TX SF10` 的位置停留 30 min 或更久。从近处开始，之后例如每次距离加倍。
   在第一个位置，网关复位后先等待十个 Beacon，再开始计数。

   **客户端的空口时间。** 网关按每个客户端的每小时限额安排时隙。在 SF10 下 9000 s 的主机测试中，没有时隙因缺少空口时间而空出。
   网关看不到客户端的复位。客户端显示 `AIR WAIT` 或记录
   `V11_DATA_TX`、`result=airtime_wait` 时，该位置的数据不计入距离测试，稍后重测。
   网关日志只显示 `unanswered`，与丢包时相同，无法单独判断。每 5 min 看一次客户端屏幕，或用第二台电脑采集客户端日志。
3. 每个位置记录开始和结束时间、距离、天线高度和朝向、障碍物、`RSSI`、`SNR`、`TX SF` 和 `ACKED DATA SF`。
   最近六个 Beacon 内 DATA SF 有变化时，停留更久。
4. 交付停止时，回到上一个正常位置，确认链路恢复。`SEARCH` 表示未收到预期的 Beacon。出现 `ACK MISSING` 时，在网关日志中查找 DATA 接收记录及其结果。
   Beacon 始终使用 SF9，因此它可能先于 SF10 的 DATA 失效。
5. 比较两种设置前，在另一天或以相反方向重复。比较模式、SF 规则或功率时，路线、固件提交和客户端设置保持相同。

<a name="change-the-power"></a>

### 更改功率

此步骤会删除客户端上等待发送的样本，擦除不可撤销。只用于没有人需要的测试样本（`auto_sample=1`）。
真实样本应使用[清空队列的步骤](OPERATIONS.md#replace-or-revoke-credentials)。
一次只连接一块板，每次都用 `pio device list` 重新确认端口。某一步失败时，不要继续下一步。
使用轮换模式镜像时，每条安装命令都加 `--build-dir .pio/build/heltec_rotation`。
命令以首次更改为例，即从 `gen1` 到 `gen2`。以后再更改时，`--previous` 后写最新已安装的目录，并用新目录名代替 `gen2`。

1. 向两块板发送 `status`。取网关 `session` 和客户端 `session_floor` 中较大的值再加 10，因为网关每次复位使它加一。
   结果作为 `SESSION_FLOOR`。然后关闭所有监视器，断开两块板的电源。
2. 把 `pair.json` 复制为 `pair-14dbm.json`，修改 `tx_power_dbm`，然后生成镜像。目录 `gen2` 必须尚不存在。

   ```sh
   python tools/secure_provision.py --bin --out "$HOME/alora-private/gen2" --profile "$HOME/alora-private/pair-14dbm.json" --previous "$HOME/alora-private/gen1" --gateway-session-floor SESSION_FLOOR
   ```

3. 只连接网关，检查其镜像。此命令不写入。

   ```sh
   esppython tools/install_secure_nvs.py --port COMx --image "$HOME/alora-private/gen2/gateway-1.bin" --replace
   ```

   必须输出 `Checks passed`。如果提示镜像会降低会话顺序，把尚无板卡使用的目录改名，再用更大的数值重复第 2 步：
   `mv "$HOME/alora-private/gen2" "$HOME/alora-private/gen2-unused"`。
   然后断开网关。第 5 步之前网关保持关闭。
4. 只连接客户端，把其端口填入适合所用系统的命令块中的 `COMx`。该命令块检查板卡，安装镜像，擦除等待中的样本，
   再回读已擦除的区域，遇到第一个失败即停止。需要擦除，是因为旧凭据的样本会使启动停止并显示 `delivery_store_unavailable`。

   macOS 和 Linux：

   ```sh
   CLIENT_PORT=COMx &&
   esppython tools/install_secure_nvs.py --port "$CLIENT_PORT" --image "$HOME/alora-private/gen2/client-2.bin" --replace &&
   esppython tools/install_secure_nvs.py --port "$CLIENT_PORT" --image "$HOME/alora-private/gen2/client-2.bin" --replace --apply &&
   esppython -m esptool --chip esp32s3 --port "$CLIENT_PORT" --after no-reset erase-region 0x680000 0x40000 &&
   esppython -m esptool --chip esp32s3 --port "$CLIENT_PORT" --after no-reset read-flash 0x680000 0x40000 "$HOME/alora-private/gen2/erased.bin" &&
   python -c "from pathlib import Path; import sys; print('Region is empty') if Path(sys.argv[1]).read_bytes() == bytes([255]) * 0x40000 else sys.exit('STOP: region is not empty')" "$HOME/alora-private/gen2/erased.bin" &&
   echo "Client ready"
   ```

   Windows PowerShell：

   ```powershell
   & {
     $ErrorActionPreference = 'Stop'
     $CLIENT_PORT = 'COMx'
     esppython tools/install_secure_nvs.py --port $CLIENT_PORT --image "$HOME/alora-private/gen2/client-2.bin" --replace
     if ($LASTEXITCODE -ne 0) { throw 'Check failed. Nothing was written.' }
     esppython tools/install_secure_nvs.py --port $CLIENT_PORT --image "$HOME/alora-private/gen2/client-2.bin" --replace --apply
     if ($LASTEXITCODE -ne 0) { throw 'Installation failed. Nothing was erased.' }
     esppython -m esptool --chip esp32s3 --port $CLIENT_PORT --after no-reset erase-region 0x680000 0x40000
     if ($LASTEXITCODE -ne 0) { throw 'Erase failed.' }
     esppython -m esptool --chip esp32s3 --port $CLIENT_PORT --after no-reset read-flash 0x680000 0x40000 "$HOME/alora-private/gen2/erased.bin"
     if ($LASTEXITCODE -ne 0) { throw 'Readback failed.' }
     python -c "from pathlib import Path; import sys; print('Region is empty') if Path(sys.argv[1]).read_bytes() == bytes([255]) * 0x40000 else sys.exit('STOP: region is not empty')" "$HOME/alora-private/gen2/erased.bin"
     if ($LASTEXITCODE -ne 0) { throw 'The region is not empty.' }
     echo "Client ready"
   }
   ```

   只有出现 `Client ready` 才继续。没有出现时，保持网关关闭，阅读最后一条信息并排除原因，然后用同一个 `gen2`
   再次运行同一命令块。安装曾被中断，且安装工具在此处或第 5 步拒绝该板时，按[安装工具报告数据无法确定时](OPERATIONS.md#if-the-installer-reports-ambiguous-data)处理，
   再运行该命令块。回读两次不一致时，更换该板。
   出现 `Client ready` 后断开客户端。
5. 只连接网关，把其端口填入 `COMx`。

   macOS 和 Linux：

   ```sh
   GATEWAY_PORT=COMx &&
   esppython tools/install_secure_nvs.py --port "$GATEWAY_PORT" --image "$HOME/alora-private/gen2/gateway-1.bin" --replace &&
   esppython tools/install_secure_nvs.py --port "$GATEWAY_PORT" --image "$HOME/alora-private/gen2/gateway-1.bin" --replace --apply &&
   echo "Gateway ready"
   ```

   Windows PowerShell：

   ```powershell
   & {
     $ErrorActionPreference = 'Stop'
     $GATEWAY_PORT = 'COMx'
     esppython tools/install_secure_nvs.py --port $GATEWAY_PORT --image "$HOME/alora-private/gen2/gateway-1.bin" --replace
     if ($LASTEXITCODE -ne 0) { throw 'Check failed. Nothing was written.' }
     esppython tools/install_secure_nvs.py --port $GATEWAY_PORT --image "$HOME/alora-private/gen2/gateway-1.bin" --replace --apply
     if ($LASTEXITCODE -ne 0) { throw 'Installation failed.' }
     echo "Gateway ready"
   }
   ```

   出现 `Gateway ready` 后断开网关。如果安装工具此时拒绝会话顺序，客户端已是 `gen2`，新镜像必须是它的后代：
   `--previous` 指向 `gen2`，使用新目录 `gen3` 和更大的 `SESSION_FLOOR` 生成镜像。然后用 `gen3` 代替 `gen2`，
   重复第 3 至第 5 步，第 4 步的擦除也要重做：客户端只要通电就会存入新的测试样本。
   遇到其他失败时，保持网关关闭，排除报告的原因后再次运行同一命令块。
6. 两块板都接好天线，先给客户端上电，再给网关上电。重复[检查两块板](#check-both-boards)：两块板显示新功率和相同的新 `generation`。
7. 在近距离重复[确认交付](#confirm-delivery)。两条命令中的 `run1` 都改为 `run-gen2`，因为 `run1` 已存在。

<a name="stop-conditions"></a>

### 停止条件

出现以下任一情况时停止，先保存日志再做任何更改：

- 发射被拒绝，或 `AIRTIME` 不能解释等待；
- 板卡发热、无命令复位或天线脱落；
- 两块板的网络、频率、功率、载荷上限或代次不同；
- 同一网关会话内，同一样本两次到达应用；
- 串口日志有缺失，或 `log_dropped` 不为 0；
- `V11_SLOT` 的 `result=not_heard`，或 `security_launch_late`、`radio_launch_late` 出现不止一次；
- 场地或频段的负责人要求停止。

<a name="more-clients"></a>

### 更多客户端

需要更多板卡。一对板卡通过后，依次使用四个和八个客户端。`clients` 原来较小时，修改它并为每块板[更换凭据](OPERATIONS.md#replace-or-revoke-credentials)。
重复近距离检查。八个客户端时，即使在 SF10，每个 Beacon 之后也能给每个客户端一个时隙。
有客户端始终不能交付时停止。只登记实际存在的客户端：缺席的客户端仍偶尔占用一个时隙。
[容量](SCHEDULED_LINK.md#frame-capacity)

<a name="save-the-results"></a>

## 保存结果

每次运行使用新目录。有多个客户端时，按 ID 顺序重复 `--client`。

```sh
python tools/capture_bench.py --gateway GATEWAY_PORT --client CLIENT_PORT --seconds 9000 --metadata "$HOME/alora-private/steady.json" --out "$HOME/alora-private/run2"
python tools/capture_join.py "$HOME/alora-private/run2" --out "$HOME/alora-private/run2/frames.csv"
python tools/bench_acceptance.py "$HOME/alora-private/run2" "$HOME/alora-private/run2/frames.csv"
```

看到 `Capture COMPLETE` 后再合并。保留原始文件和文件名，附上填写好的
[测试记录](../../logs/test/RUN_RECORD_TEMPLATE.md)和镜像哈希。
采集提前结束时，可[对保留的前缀评分](#score-an-incomplete-capture)。
采集完成但有端口缺口时，保留该次数据供诊断，并重新采集用于验收。

### 采集文件与中断

| 采集事件 | 应看到什么 |
|---|---|
| 正常采集 | 每块板的串口原始字节和接收时间。开头发 `status`，结束时发 `health` 和 `status`。每 60 s 原子更新 `capture.json` 中的流计数和复位脉冲。 |
| Ctrl+C、POSIX SIGTERM、Windows Ctrl+Break 或关闭控制台 | 正常结束时关闭端口，写入 `INTERRUPTED`、最终计数和校验和，退出码为 130。强制终止会留下最后一次 `RUNNING` 检查点。 |
| USB 断电 | 其他流继续采集。插回原 USB 插口并核对端口名。`gaps` 记录缺口，`,capture=cut` 标记截断的行。这类采集仍可合并。 |

合并器为每次客户端 `V11_DATA_TX` 开始发送生成一行，按会话、帧、时隙、客户端和启动号匹配网关记录。
开放区汇总完整但没有对应接收时标为 `lost_open`，证据不完整时为 `unknown`。
评分器读取原始日志和 CSV，回放工具用网关日志核对自适应模式的时隙表。

| 行 | 板卡 | 含义 |
|---|---|---|
| `V11_SESSION`，`result=old_grid` | 网关 | 自适应网关在首个 Beacon 之前或其跨度内找到旧救援网格。`session` 为新会话，`old_session` 为旧会话，损坏的报文为 0，`shift_ms` 为向下取整至整数毫秒的额外延时。 |
| `V11_BEACON_TX`，`result=sent` | 网关 | 每个 Beacon 一行：跨度的第一帧（`frame_id`）、表项数（`entries`）、包含重复项的表内时隙数（`slots`）、跨度帧数（`frames`）、救援间隔（`rescue_every`）和发送概率的倒数（`rescue_choices`）。轮换模式记录两个字段的默认值，且没有救援时隙。 |
| `V11_DATA_RX` | 网关 | 每个已认证的 DATA 一行：`beacon_frame`、`frame_id`、`slot`、`source_id`、`sf`、`rssi_dbm`、`snr_db`。时隙 0 至 215 为表内时隙，216 至 245 为开放时隙，246 和 247 为预留时隙，SF10 的 246 为救援时隙。`result` 是应用的回答，`fresh` 为 1 表示对网关是新记录。 |
| `V11_SLOT` | 网关 | 每个没有有效 DATA 的表内时隙一行：`result=unanswered`；网关未及时监听时为 `not_heard` |
| `V11_OPEN` | 网关 | 跨度内每帧一行。字段为 `slots`、`authenticated`、`accepted` 和 `acknowledgeable`。救援帧的 `slots` 将 SF10 时隙计为一个。跨度间停顿的救援时隙无 `V11_OPEN` 行。 |
| `V11_DATA_TX`，`result=started` | 客户端 | 每次成功开始发送 DATA 时一行，`sequence` 为时隙号 |
| `V11_ACK` | 客户端 | 客户端处理连续 Beacon 的反馈时，每次待确认的尝试一行。`accepted` 表示有匹配的确认。`missing` 表示匹配的表内确认位为 0。其他情况为 `unknown`，包括缺少开放时隙反馈或所需回显。丢失时间基准时，尝试可能结束而无此日志。 |

客户端的表内时隙数等于其时隙号小于 216 的 `V11_DATA_RX` 行数加其 `V11_SLOT` 行数。
开放时隙中丢失的 DATA 在网关上没有对应的接收行。检查客户端的发送行和网关的开放区汇总。

以下为自适应模式下两帧、一个表项、无确认的格式示例（空口时间为分析值）：

```text
event=V11_BEACON_TX,result=sent,session=1,frame_id=1,entries=1,slots=1,frames=2,ceiling=32,ack_back=0,ack_slots=0,open_acks=0,echoes=0,rescue_every=3,rescue_choices=2,airtime_us=615424
```

距离测试时记录网关，条件允许时也记录客户端。将日志复制到合并目录。逐行运行。采集时长为 8 h，用 Ctrl+C 可提前结束并保留数据。

```sh
python tools/capture_bench.py --board COMx --seconds 28800 --out "$HOME/alora-private/distance1"
mkdir "$HOME/alora-private/distance1-join"
cp "$HOME/alora-private/distance1/board.log" "$HOME/alora-private/distance1-join/gateway.log"
python tools/capture_join.py "$HOME/alora-private/distance1-join" --out "$HOME/alora-private/distance1-join/frames.csv"
```

合并前把客户端日志以 `client.log` 为名放入目录。只有网关日志时，可以读取时隙表和收到的 DATA，但合并结果没有逐次发送的数据行。评分工具需要一次未经修改、覆盖全部板卡的采集。
按位置报告有 `V11_DATA_RX` 行的表内时隙所占比例，并给出时隙数、RSSI、SNR 和 DATA SF。

阅读各行时注意：

- `not_heard` 是网关上的调度故障，不是无线丢失。
- `unanswered` 只有在客户端已发送时才是 DATA 丢失。没有收到 Beacon 的客户端不知道自己的时隙，没有样本或没有空口时间的客户端不发送。
  比较 `V11_DATA_TX`。
- 启动后的最初几个时隙可能无应答，因为客户端从第一个 Beacon 只取得时间，且可能仍在等待空口时间。计算比例时不计前十个 Beacon。
- `result=application_refused` 表示网关应用未取走样本。默认固件中原因是日志队列已满。
  统计丢失前先查 `log_dropped`。
- `frame_id` 在每个网关会话中重新开始。按 `session`、`frame_id`、时隙、客户端 ID 和客户端启动号匹配各行。客户端的 `V11_ACK` 没有 `session`，`V11_DATA_TX` 只在 `result=airtime_wait` 时带有它。其他行的会话号是最近一条 `V11_BEACON_RX` 的 `boot_id`。
- 仅凭缺少一行不能判断原因。排除采集首尾不完整的跨度。

<a name="score-a-hardware-acceptance-run"></a>

## 将复位测试加入队列

由所有者确认板卡、端口、烧录和射频设置后再启动队列。关闭串口监视器，复制[示例计划](../../tools/plans/reset-runs.example.json)
到私有测试目录的 `reset-runs.json`。在副本中替换所有 `PORT_GATEWAY` 和 `PORT_CLIENT`，核对烧录环境。
按下节的字段准备计划中指定的三个元数据文件。各文件的 `case` 应对应测试场景。相对元数据路径以计划文件所在的目录为基准。

示例先烧录两块板，采集 120 s 的启动日志，再等待 480 s。随后采集三次，每次 3600 s，分别在第 600 s 复位网关、客户端和两块板。
每次复位采集完成后，先合并和评分，再开始下一次采集。

```sh
python tools/bench_queue.py "$HOME/alora-private/reset-runs.json" --out "$HOME/alora-private/reset-queue" --detach
```

使用测试用的 Python 环境。如果 `PIO` 和 `PATH` 中的 `pio` 都未指向所需的 PlatformIO，使用 `--pio` 指定可执行文件。
启动程序会打印 PID。Windows 拒绝脱离作业对象时，启动程序会提示父作业仍可能终止队列。改用该作业外部的终端启动。

- `queue.log` 记录每步的输出和退出码。`queue-heartbeat.json` 每 30 s 写入队列 PID 和 UTC 时间。`queue-state.json` 记录每次尝试。
  计划结束后写入 `queue-done.json`。设置 `"on_failure": "stop"` 时，第一步失败就写入 `queue-failed.json`。
- 在 `reset-queue` 中创建 `STOP` 文件可暂停队列。当前步骤结束后队列才停止。准备继续时删除该文件。
- 暂停或进程丢失后，使用同一个计划文件和输出目录重新运行原命令。保留计划内容。队列会跳过已完成的步骤，并等待仍在运行的步骤。
  需要重新采集时，队列使用带 `-retry1`、`-retry2` 等后缀的新目录。旧目录会保留，后续步骤使用已完成的采集。

<a name="score-an-incomplete-capture"></a>

### 对不完整采集评分

采集进程停止后，合并并评分同一段可恢复的日志。如果已生成过合并结果，使用新的 CSV 文件名。

```sh
python tools/capture_join.py "$HOME/alora-private/reset-queue/reset-client" --allow-incomplete --out "$HOME/alora-private/reset-queue/reset-client/frames-incomplete.csv"
python tools/bench_acceptance.py "$HOME/alora-private/reset-queue/reset-client" "$HOME/alora-private/reset-queue/reset-client/frames-incomplete.csv" --allow-incomplete
```

`INTERRUPTED` 采集使用最终记录。被强制终止的 `RUNNING` 采集使用最后一个检查点；如果没有检查点，就使用磁盘上完整的日志行。
此时，持续时间取自最后一条有接收时间记录的完整行。没有这种时间记录时显示 0 s。评分器输出各项检查和
`INCOMPLETE capture: scored <seconds> s of <requested> s`。即使已评分的项目全部通过，部分评分也以代码 1 退出。
默认验收要求采集状态为 `COMPLETE`。

## 硬件验收评分

`bench_acceptance.py` 读取覆盖全部板卡的采集和合并 CSV，检查跨度时序、交付、空口时间和计划复位后的恢复。按下表手工核对登记表顺序和时隙间隔。一次运行只用一个镜像和一个凭据代次。
两块板都已运行后再启动采集，使首次 BOOT 不在其中。四次运行共 39,000 s（10 h 50 min），不含准备时间。

| 运行 | 操作 | `case` | `ID_920_923` 的 `--seconds` |
|---|---|---|---|
| 近距离 | 无 | `steady` | 9000 |
| 网关重启 | 确认两个样本后按 RESET（客户端屏幕上的 `DATA ACK` 增加了二），或在采集命令中加入 `--reset gateway@600` | `reset-gateway` | 10000 |
| 客户端重启 | 对客户端做同样操作，或加入 `--reset client@600` | `reset-client` | 10000 |
| 同时重启 | 对两块板同时操作，或加入 `--reset gateway@600 --reset client@600` | `reset-both` | 10000 |

只有两块板在采集前都已完成交付，等待 600 s 才能得到至少两个已确认的样本，操作员仍须检查复位运行的列表。

命令与[保存结果](#save-the-results)相同，使用新目录、表中的时长，并在 `--metadata` 后写该场景的文件：`steady.json`、`reset-gateway.json`、
`reset-client.json` 或 `reset-both.json`，这些文件已在[确认交付](#confirm-delivery)中复制。`reset_client_id` 为要复位的客户端。
使用轮换模式镜像时，在副本中写 `"scheduler": "rotation"`。10,000 s 是计划值。结束时仍未恢复交付的，报告为未完成。四个或八个客户端时，延长采集，
直到等待结束后每个客户端在同一网关会话内都有两个时隙。没有占空比限制时可先采集 120 s，缺少所需交付或复位证据时延长。

| 检查 | 通过条件 |
|---|---|
| 设置 | 网络、频率、功率、载荷上限和代次相同，schema 3，`log_dropped=0` |
| 交付 | 收到的每个 DATA 都被应用接收，并向客户端确认。启动后的第一个可能需要第二次尝试。客户端没有收到带 ACK 的 Beacon，或在此之前被复位时，会再次发送该记录。重发必须得到确认，且不得再次交给应用。有 DATA 的时隙比例只报告，不评判。 |
| 重复 | 同一会话、帧、客户端和客户端启动内，重复的 `APP_PAYLOAD` 为 0 |
| 时隙间隔 | 自适应模式，载荷上限为 32 B 且可搜索完整跨度范围：客户端在 1 % 限制下最多经过 67 个已发 Beacon 就得到时隙，或被网关在任一时隙中收到通过认证的 DATA。无限制时上界为 73 个。没有时隙被撤销时分别为 33 和 35 个。在 1 % 限制下且没有救援 DATA 时为 31 个，没有时隙被撤销时为 21 个。轮换模式中顺序与登记表一致。[界限](SCHEDULED_LINK.md#frame-capacity) |
| 串口时序和探针 | 无报告的时序故障，跨度的时隙安排和 Beacon 间隔有效。使用共同时钟的探针时，Beacon 启动时间差小于 60 ms |
| 空口时间 | `ID_920_923` 下任意 3600 s 内计算值不超过 36.000 s。日志中出现 BOOT 后，首个报文须等待其空口时间加 2 s 积累完成：只有一个时隙的 Beacon 为 287 s，SF7 的 32 B DATA 为 233 s（ANALYTICAL）。 |
| 复位 | 满足下方列表的全部各点 |
| 日志保密 | 日志中没有载荷或密钥字段 |

“已确认的样本”指被应用接收并得到 ACK 的样本。记录此前已被应用接收时，收到 ACK 的重发也计入。对于记录了 `--reset` 脉冲的 wire v11 采集，评分器检查以下各点：

- 每块被复位的板恰好一条 BOOT，其他板没有；
- 每个受影响的客户端在脉冲开始前有一个已确认的样本，并在第八个符合条件的表内时隙结束前确认另一个。第八个表内时隙结束前，在开放时隙发送并确认的 DATA 也可满足要求。网关复位影响所有客户端，
  客户端复位只影响该客户端；
- 网关复位后，后一个样本属于新的网关会话；客户端复位后，它属于新的客户端启动；
- `reset-gateway` 和 `reset-both` 的采集中有两个网关会话，`reset-client` 中有一个。

评分器按主机收到各时隙对应的网关 Beacon 日志行的时刻计数。对于 `reset-client`，从客户端 BOOT 日志的接收时刻加上启动空口时间等待上限起算。该上限取决于射频配置和 DATA 载荷上限，`ID_920_923` 下 32 B 向上取整为 311 s，无空口时间限制时为零。计数开始前公布的时隙也可用于发送 DATA，收到匹配的 ACK 即可通过。其他复位场景从对应的 BOOT 日志接收时刻起算。

恢复项目报告从各自脉冲结束到以下日志到达主机的秒数：BOOT、网关复位后首次发出的 Beacon、客户端首次接收的匹配 Beacon、客户端复位后首次开始发送的 DATA、首次确认的 DATA 接收及其匹配 ACK。客户端项目还报告配置规定的等待上限，以及首次开始发送 DATA 之前记录的最后一次空口时间等待。通过条件采用八个符合条件的时隙。各个耗时没有单独的通过门槛。

脉冲和所有串口数据块使用同一采集主机的单调时钟。每行采用包含其最后一个字节的数据块的时间戳。评分器用每块板每次启动内的「主机接收时间减固件运行时间」的变化范围估计已观测的时间波动。固件日志队列和 USB 的绝对延迟未知。手动按键复位或缺少数据块日志时，用共同时钟观测复位和 Beacon，再手工检查上方列表。

工具对每项输出 PASS、FAIL、BLOCKED 或 NOT MEASURED。退出码 0 表示没有失败项，1 表示有 FAIL 或 BLOCKED，
2 表示无法读取文件。没有仪器文件时，
`tx_slots`、`span_launch_windows`、`measured_airtime`、功率、供电和故障测试保持 NOT MEASURED。采集证据不足时，恢复项目也报告 NOT MEASURED。采集开头出现 BOOT 行，表示打开串口使板卡复位，
复位检查随之失败：换用不会使板卡复位的连接重测，或报告失败及其原因。
[仪器文件（英文）](../en/EXPERIMENT_PROCEDURES.md#files-for-the-scorer)

完整固件在电脑上以模拟信道生成了四种场景的虚拟采集，评分工具均返回 0（`HOST_SM`）。复位后网关的第一个跨度没有时隙行，因为网关在监听旧的帧网格。

<a name="read-the-timing-lines"></a>

### 阅读时序行

B2 和 B3 中无需仪器的部分读取采集所请求的两次状态。macOS 和 Linux：

```sh
grep -E 'SECURITY_TIMING|SECURITY_MEMORY' "$HOME/alora-private/run2/gateway.log" "$HOME/alora-private/run2/client.log"
```

Windows PowerShell：

```powershell
Select-String -Pattern 'SECURITY_TIMING|SECURITY_MEMORY' -Path "$HOME/alora-private/run2/gateway.log", "$HOME/alora-private/run2/client.log" | ForEach-Object { $_.Filename + ' ' + $_.Line }
```

取每份日志中最后一条 `SECURITY_TIMING` 和最后一条 `SECURITY_MEMORY`。缺少时，结果为 NOT MEASURED。

| 字段 | 网关 | 客户端 |
|---|---|---|
| `tx_us_max` | 对 Beacon 签名，低于 200000 | 加密 DATA，低于 40000 |
| `rx_us_max` | 解密 DATA，低于 40000 | 校验 Beacon，低于 300000 |
| `selection_us_max` | 选择时隙，低于 400000 | 0 |
| `late_tx` | 0 | 0 |
| `worst_phy_ready_us` | 不可用：它包含等待 Beacon 的时间 | 切换 SF，低于 20000。仅供参考，该限值本身需要[仪器（英文）](../en/EXPERIMENT_PROCEDURES.md#p3-check-slot-timing)。 |
| `heap_min_bytes`、`loop_stack_min_free_bytes` | 记录 | 记录 |

[全部限值（英文）](../en/EXPERIMENT_PROCEDURES.md#p3-check-slot-timing)

<a name="what-a-duty-cycle-limited-test-looks-like"></a>

## 占空比限制下的测试过程

复位后空口时间账户从空开始。在 1 % 限制下，237 B 的 Beacon 加上 2 s 看门狗预留约需累积 347 s。首个 Beacon 可以更短。
例如，具有 64 个表项、64 个 ACK 位、无开放确认及回显的 Beacon 需要 112.5 s 间隔。
32 个重复表项可在同一间隔内分配 128 个时隙。满长 Beacon 的间隔为 135 s。
轮换模式的跨度最多 16 帧，节拍间隔可以长于跨度。[分析预算](RF_PROFILES.md#beacon-pacing)

- 首个验证通过的 Beacon 可以为客户端建立时间基准，记录 `V11_BEACON_RX`，`result=anchor_only`。后续验证通过的 Beacon 可以确认 DATA。
- 客户端错过三个预期 Beacon 且至少 60 s 未收到时报告 `LINK_LOST`。在 1 % 限制下，客户端把观察到的间隔限制为最多 135 s，再与最近声明的跨度时长取较大值作为节拍。[故障状态](OPERATIONS.md#failure-states)
- 发出的 Beacon 记录 `V11_BEACON_TX`，含 `result=sent`、`entries`、`slots` 和 `frames`。节拍间隔可长于 `frames` 指定的跨度。空口时间账户刚开始等待时记录一次 `result=airtime_wait`。

- 任一板复位后，该板重新开始等待。打开串口可能使板卡复位。
- 两块板在一分钟内先后复位。客户端有自己的每小时限额，它自己的等待时间（SF7 为 233 s，SF10 为 311 s，32 B，ANALYTICAL）
  过去之前不能发送 DATA。在此之前，它对自己的时隙记录 `V11_DATA_TX`，`result=airtime_wait`。
<a name="keep-the-computer-awake"></a>

### 让电脑保持唤醒

- 防止电脑休眠，接通电源并保持打开：macOS 用 `caffeinate -i COMMAND`，Linux 用 `systemd-inhibit COMMAND`。Windows 中在运行前关闭睡眠。
  数字为分钟，0 表示从不。之后写回原值，例如 30。整夜运行时，还要在设置中暂停 Windows 更新。

  ```powershell
  powercfg /change standby-timeout-ac 0
  ```

<a name="validate-the-radio-on-the-bench"></a>

## 用仪器验证射频

需要频谱仪、衰减器、逻辑分析仪和功率检波器。首次测试不需要。此流程通过前，传导功率、EIRP、带宽、频率误差、
空口时间、占空比和射频保护时间均为 NOT MEASURED。占空比使用公共时钟上检波射频信号的边沿，不使用数字信号的边沿。
[射频验证（英文）](../en/EXPERIMENT_PROCEDURES.md#rf-validation)
