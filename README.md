# OpenSoundCtl（开声）

OpenSoundCtl 是一个开源、跨平台（核心为 C++20，零平台 API 依赖）的蓝牙音频外设设置与控制项目。
首个目标设备是 2014 年电视配套回音壁，依据社区公开的协议适配资料做 clean-room 实现。
项目定位为 right-to-repair 社区项目，**不是收入项目**；不使用任何硬件厂商商标做宣传。

- 许可证：GPL-3.0-or-later（见 [LICENSE](LICENSE)）
- 目标：把设备能力抽象成 Profile 数据 + 通用 GAIA 帧/会话核心，UI 与 CLI 共用同一套逻辑
- 当前状态：核心/CLI/测试/静态审查已自动化；真机协议校准尚未进行（见 [兼容性矩阵](docs/compatibility.md)）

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

CLI 用法：

```sh
osctl list                 # 列出本机蓝牙适配器与已配对设备
osctl connect AA:BB:CC:DD:EE:FF
osctl status               # 使用上次连接的地址重连并读取状态
osctl volume get
osctl volume set 18
osctl eq get
osctl eq set pop
osctl info
```

无设备、无权限或未连接时，`osctl` 会打印明确错误：无蓝牙适配器/无保存设备返回码 2，参数或命令失败返回码 1。

## 已知限制

- iOS 原生 Classic SPP 不可用；`platform/ios/README.md` 描述后续 BLE 验证或外部桥接路线，本期不实现。
- 不做 DFU/固件升级，不做云/联网功能，不适配非音频设备。
- GAIA 帧按公开常量与公开语义 clean-room 实现；Profile 中的命令覆写值来自社区线索，需在真机上设备实测校准后才能声明“已验证”。
- 所有高层命令均为同步请求/响应；固件主动事件通过 `GaiaClient` 事件回调分发，Android UI 当前只展示轮询状态。

## 为新设备贡献 Profile

1. 复制 `profiles/` 中任一 JSON，改为新的 `id`、`display_name`。
2. 在 `match.name_prefixes`、`service_uuids`、`vendor_id` 中填写可验证的广播特征；匹配要求 SPP UUID 加至少一个名称/厂商线索。
3. 在 `capabilities` 中只声明确实支持的命令族，并填写 `commands` 覆写表（键名见 `core/include/opensoundctl/capabilities.hpp`）。
4. 在 `tests/test_profile.cpp` 增加加载/匹配断言；若有私有载荷格式，补一个 golden 帧测试。
5. 运行 `scripts/ci.sh` 与 `scripts/audit.sh`；在 `docs/compatibility.md` 更新状态，未真机验证的设备标为“待验证”。

## English summary

OpenSoundCtl is a GPL-3.0-or-later, clean-room control utility for a 2014 television soundbar
supported by community protocol adaptation. The C++20 core is platform-independent; Android
uses Classic Bluetooth SPP via JNI, and `osctl` runs on Linux/macOS. Profiles are JSON data, not
hardcoded device names. No firmware upgrade, cloud service, or iOS SPP implementation is included.
Hardware calibration is still pending; see `docs/compatibility.md`.
