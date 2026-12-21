<div align="center">
  <img src="docs/assets/icon.svg" width="108" alt="OpenSoundCtl 图标"/>
</div>

# OpenSoundCtl（开声）

<p align="center">
  <img src="docs/assets/badges/license-gpl3.svg" alt="license: GPL-3.0-or-later"/>
  <img src="docs/assets/badges/language-cpp20.svg" alt="language: C++20"/>
  <img src="docs/assets/badges/platform-android-linux.svg" alt="platform: Android · Linux CLI"/>
  <img src="docs/assets/badges/api-26plus.svg" alt="Android API: 26+"/>
  <img src="docs/assets/badges/status-v1.1.svg" alt="status: v1.1"/>
</p>

OpenSoundCtl 是一个开源、跨平台（核心为 C++20，零平台 API 依赖）的蓝牙音频外设设置与控制项目。
首个目标设备是 2014 年某国产电视配套回音壁（见 [docs/compatibility.md](docs/compatibility.md)），基于社区公开资料对该设备协议的中性实现。
项目定位为 right-to-repair 社区项目，**不是收入项目**；不使用任何硬件厂商商标做宣传。

- 许可证：GPL-3.0-or-later（见 [LICENSE](LICENSE)）
- 目标：把设备能力抽象成 Profile 数据 + 通用 GAIA 帧/会话核心，UI 与 CLI 共用同一套逻辑
- 当前状态：核心/CLI/测试/静态审查已自动化；真机协议校准尚未进行（见 [兼容性矩阵](docs/compatibility.md)）
- 仓库：<https://github.com/wwek/opensoundctl>（Issue / PR / 分支均在主仓进行）

```sh
git clone https://github.com/wwek/opensoundctl.git
```

## 语言 / Languages

| 语言 | 范围 | 入口 |
| --- | --- | --- |
| 🇨🇳 简体中文 | 主文档（本页）+ 深入说明 | [README.md](README.md) · [README.zh-CN.md](README.zh-CN.md) |
| 🇬🇧 English | 快速摘要（英文版主文档为后续项） | [English summary](#english-summary) |

Android UI 与 CLI 当前语言及规划：

| 旗标 | 语言 | 范围 | 状态 |
| --- | --- | --- | --- |
| 🇨🇳 | 简体中文 | Android UI 文案 | 当前语言 |
| 🇬🇧 | English | `osctl` CLI 输出 | 当前语言 |
| 🇬🇧 | English | Android UI 文案 | 规划中（待 i18n 资源抽取） |
| 🇯🇵 🇰🇷 🇩🇪 🇫🇷 🇪🇸 | 日 / 韩 / 德 / 法 / 西 | Android UI 文案 | 规划中 |

## 架构

```mermaid
flowchart LR
    UI["Android Compose UI"] --> Session
    CLI["osctl 命令行"] --> Session
    Session["Session（状态机 + 能力门面）"] --> Client["GaiaClient（同步请求/响应、超时/重试、事件）"]
    Session --> Caps["Volume / EQ / UserEQ / Bass / 3D / Source / Subwoofer / Safety / Diagnostics"]
    Client --> Frame["gaia_frame（编解码、校验、分段）"]
    Client --> Transport["ITransport 抽象"]
    Frame --> Commands["gaia_commands（标准命令表）"]
    Transport --> AndroidSPP["Android BluetoothSocket SPP"]
    Transport --> LinuxSPP["Linux/macOS RFCOMM"]
    Transport --> Mock["MockTransport（单测注入）"]
    Registry["ProfileRegistry + JSON Profile"] --> Session
```

目录说明：

| 路径 | 内容 |
| --- | --- |
| `core/` | C++20 纯 std 核心：帧、客户端、能力、Profile、Session、注册表 |
| `profiles/` | 设备数据文件（匹配规则、能力集、命令覆写表），代码不硬编码设备名 |
| `platform/android/` | Kotlin + Compose UI、SPP 实现、JNI 桥接核心 Session |
| `platform/cli/` | `osctl` 命令行，Linux/macOS 可编译 |
| `platform/ios/` | iOS 路线说明（占位，本期不实现） |
| `tests/` | 轻量断言单测 + golden 帧回放，无外部依赖 |
| `scripts/` | `ci.sh` 全量自验收、`audit.sh` 仓库审计 |
| `docs/` | 协议笔记、兼容性矩阵、自验收/审查报告、图标与徽章、模拟器实跑记录 |

## 快速开始

```sh
# 1. Linux 构建与测试（CMake >= 3.20，C++20）
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure

# 2. CLI 冒烟（无蓝牙环境应输出明确提示并以 2 退出）
./build/osctl list; echo "exit=$?"

# 3. Android（需要 ANDROID_HOME 或 platform/android/local.properties）
cd platform/android
./gradlew assembleDebug

# 4. 全量自验收与审计
cd ../../scripts
./ci.sh
./audit.sh
```

## osctl CLI 速查表

以 `platform/cli/main.cpp` 实现为准。所有连接类子命令共用同一条路径：加载 Profile → RFCOMM/SPP 连接 → 执行 → 关闭。

| 子命令 | 参数 | 作用 | 成功输出 | 失败语义 |
| --- | --- | --- | --- | --- |
| `osctl list` | 无 | 列出本机蓝牙适配器与 BlueZ 缓存中的已配对设备 | 适配器与设备清单，退出码 0 | 适配器查询失败（无蓝牙/BlueZ 不可用）退出码 **2**；多余参数退出码 1 |
| `osctl connect <mac>` | 设备 MAC（如 `AA:BB:CC:DD:EE:FF`） | 连接设备，保存为“上次设备”，并读取一次状态 | `connected to profile <id>` + 状态字段，退出码 0 | MAC 格式非法退出码 1；连接失败（未配对/关机/不在范围）或 Profile 不匹配退出码 **2** |
| `osctl status` | 无（自动使用上次设备） | 重连上次设备并读取状态 | 音量/音源/低音炮/安全模式等字段，退出码 0 | 无保存设备退出码 **2**；读取失败退出码 1；部分字段不可读时 stderr 提示但退出码 0 |
| `osctl volume get` | 无 | 读取当前音量 | 一个整数（Profile 范围内），退出码 0 | 无保存设备退出码 **2**；设备拒绝/超时退出码 1 |
| `osctl volume set <值>` | 整数，须在 Profile `volume.min/max`（默认 1–31）内 | 设置音量 | `volume set to <值>`，退出码 0 | 越界或非整数退出码 1；无保存设备退出码 **2**；设备拒绝退出码 1 |
| `osctl eq get` | 无 | 读取当前 EQ 风格 | `flat`/`pop`/`rock`/`jazz`/`classical`/`bass`/`custom` 之一，退出码 0 | 同 `volume get` |
| `osctl eq set <风格>` | 上述 7 个风格名之一 | 设置 EQ | `eq set to <风格>`，退出码 0 | 未知风格/设备拒绝退出码 1；无保存设备退出码 **2** |
| `osctl info` | 无 | 读取诊断信息 | `api_version`/`module_id`/`application_version`/`rssi`/`battery` 中可得的字段，退出码 0 | 同 `status`；部分字段不可读时 stderr 提示但退出码 0 |
| `osctl`（无参数）或未知子命令 | — | 打印用法到 stderr | — | 退出码 1 |

退出码语义汇总：

- `0`：成功。
- `1`：用法/参数错误、未知命令、设备拒绝命令、音量越界等**命令级失败**。
- `2`：**环境级失败**——无蓝牙适配器、Profile 加载/匹配失败、无保存设备、连接失败。CI 在无蓝牙机器上断言 `osctl list` 返回 2。

环境变量：

| 变量 | 作用 | 默认 |
| --- | --- | --- |
| `OPENSOUNDCTL_DEVICE_NAME` | Profile 匹配用的设备名线索 | `SoundBar` |
| `XDG_STATE_HOME` | “上次设备”状态文件目录 | `~/.local/state` |
| `OPENSOUNDCTL_PROFILE_DIR` | Profile 目录（构建期由 CMake 注入，默认指向源码树 `profiles/`） | 源码树 `profiles/` |

## Android App

- Kotlin + Jetpack Compose，minSdk 26（Android 8.0），经 JNI 调用与 CLI 完全相同的 C++20 核心。
- 权限：`BLUETOOTH_CONNECT`（运行时申请）、`BLUETOOTH_SCAN`（`neverForLocation`）；API ≤ 30 兼容 `BLUETOOTH`/`ACCESS_FINE_LOCATION`。
- **未声明 `INTERNET` 权限**：App 不联网、不上传任何数据。
- 在模拟器上完整实跑的记录（KVM 加速、冷启动耗时、截图、崩溃检查）见 [docs/emulator-run.md](docs/emulator-run.md)。

## 最佳实践（使用与安全）

1. **先配对，再控制**。`osctl` 不做配对流程：先在系统蓝牙设置里完成配对，再用 `osctl connect <mac>`。Android 端首次使用时按提示授予 `BLUETOOTH_CONNECT` 运行时权限，拒绝则 App 停在明确报错而不是重试轰炸。
2. **一次只连一台**。CLI 状态机只保存一个“上次设备”，Session 同一时刻只持有一个 RFCOMM 连接；不要并发运行多个 `osctl` 进程操作同一设备，也不要在 App 与 CLI 之间交替写配置。
3. **音量保护**。`volume set` 会按 Profile 的 `min/max`（默认 1–31）拒绝越界值；即便如此也建议小步调整，避免连接瞬间把音量直接拉满，尤其不要在有耳机接入的链路上使用未经校准的设备。
4. **不碰固件升级**。本项目不含 DFU，也不打算加：不要尝试向设备发送任何升级/引导类私有命令帧，不要用本项目的传输层去探测固件接口。
5. **只读优先**。对新设备先用 `get` 类命令（`status`/`volume get`/`eq get`/`info`）确认链路与编码，再使用 `set` 类命令；能力层对未知命令返回 `Unsupported`，不会猜测载荷。
6. **隐私零联网**。App 无 `INTERNET` 权限，CLI 只走本地蓝牙；不要把采集到的设备数据上传到任何第三方。
7. **校准前不当“已验证”**。Profile 中的命令覆写值在真机设备实测校准前一律视为社区线索，不要在对外材料中把它们描述为官方行为。

## 贡献指南

### 贡献新设备 Profile

1. 复制 `profiles/` 中任一 JSON，改为新的 `id`、`display_name`。
2. 在 `match.name_prefixes`、`service_uuids`、`vendor_id` 中填写可验证的广播特征；匹配要求 SPP UUID 加至少一个名称/厂商线索。
3. 在 `capabilities` 中只声明确实支持的命令族，并填写 `commands` 覆写表（键名见 `core/include/opensoundctl/capabilities.hpp`）。
4. 在 `tests/test_profile.cpp` 增加加载/匹配断言；若有私有载荷格式，补一个 golden 帧测试。
5. 运行 `scripts/ci.sh` 与 `scripts/audit.sh`；在 `docs/compatibility.md` 更新状态，未真机验证的设备标为“待验证”。

Profile JSON schema 示例（占位值，仅示意结构）：

```json
{
  "id": "example_speaker_2015_spp",
  "display_name": "Example speaker (community-maintained SPP profile)",
  "notes": "Command values are community clues; calibrate on real hardware before claiming verified.",
  "match": {
    "name_prefixes": ["ExampleBar"],
    "service_uuids": ["00001101-0000-1000-8000-00805F9B34FB"],
    "vendor_id": null
  },
  "capabilities": {
    "volume": true,
    "eq": true
  },
  "volume": { "min": 1, "max": 31, "step": 1 },
  "commands": {
    "volume_get": 33281,
    "volume_set": 33282,
    "eq_get": 18,
    "eq_set": 17
  },
  "eq_styles": { "flat": 0, "pop": 1 },
  "sources": { "bluetooth": 0 }
}
```

### Issue 规范

- 提交前先检索重复；新设备适配请求请在 `docs/compatibility.md` 对应行补充线索（UUID、名称前缀、能力表现）。
- Bug 报告请附：复现步骤、`osctl` 完整输出（隐去 MAC 末段）、Android 端附 `adb logcat` 相关片段、预期与实际行为。

### PR / 分支 / 提交规范

- 一个 PR 一个主题；合入前本地 `./scripts/ci.sh` 必须全绿（含 `audit.sh`）。
- 新增源文件必须带 `SPDX-License-Identifier: GPL-3.0-or-later` 头，仓库内不得残留任务标记。
- 分支命名：`feat/<主题>`、`fix/<主题>`、`docs/<主题>`；`main` 为稳定线。
- 提交信息用约定式前缀：`feat:` / `fix:` / `docs:` / `chore:`，一行主题加正文说明动机。
- 文档类改动（README、docs/、profiles/）与代码改动分开提交，方便审查。

### 版本与许可

- 版本：语义化版本；当前 v1.1。
- 许可证：GPL-3.0-or-later；所有贡献默认按此许可授权。

## 已知限制

- iOS 原生 Classic SPP 不可用；`platform/ios/README.md` 描述后续 BLE 验证或外部桥接路线，本期不实现。
- 不做 DFU/固件升级，不做云/联网功能，不适配非音频设备。
- GAIA 帧按公开常量与公开语义实现；Profile 中的命令覆写值来自社区线索，需在设备上实测校准后才能声明“已验证”。
- 所有高层命令均为同步请求/响应；固件主动事件通过 `GaiaClient` 事件回调分发，Android UI 当前只展示轮询状态。

## 免责声明

- 本项目为**非官方**社区项目，与任何硬件厂商无关；文档与代码中不使用、也不获得任何商标授权。
- 实现基于公开协议常量名/语义与社区整理的事实性资料，不复制任何闭源代码。
- Profile 匹配字符串仅用于识别设备广播，不构成任何厂商背书；兼容设备清单见 [docs/compatibility.md](docs/compatibility.md)。

## Supported devices / 支持的设备

OpenSoundCtl 以「设备 Profile」方式扩展支持范围。当前内置：

| 设备 | 传输 | 状态 |
|---|---|---|
| 2014 年电视配套回音壁（社区资料） | 蓝牙经典 SPP | 待设备实测校准 |

新增设备 = 在 `profiles/` 添加一个 JSON（匹配规则 + 命令覆写），并在 `docs/compatibility.md` 登记；无需改动核心代码。欢迎提交 Issue/PR 扩充设备支持。

- 蓝牙音频外设属于第三方硬件：使用本项目造成的音量突变、设备状态异常等风险由使用者自担；请勿在影响他人的场合测试。

## English summary

OpenSoundCtl is a GPL-3.0-or-later control utility for a 2014 television soundbar,
maintained by the community. The C++20 core is platform-independent; Android
(minSdk 26) uses Classic Bluetooth SPP via JNI, and `osctl` runs on Linux/macOS. Profiles are
JSON data, not hardcoded device names. No firmware upgrade, cloud service, or iOS SPP
implementation is included. The app declares no INTERNET permission. Hardware calibration is
still pending; see `docs/compatibility.md`.
