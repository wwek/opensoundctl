# iOS 路由桥接方案（TCP ↔ SPP + core 复用）

## 背景与硬约束

- iOS 公共 API 不提供经典蓝牙 SPP/RFCOMM 通道；External Accessory 仅适用于 MFi 认证配件，本项目目标设备不属于该类别。
- 本项目**不实现** iOS 原生 SPP，也**不走**私有 API、越狱或企业证书分发。
- 采用 [ios/README.md](../ios/README.md) 既定路线 2（外部桥接）：音响侧仍是经典蓝牙 SPP，
  iOS App 通过局域网 TCP 连接桥，桥把字节流透传给 SPP。

```text
iPhone (SwiftUI)
  └─ BridgeTcpTransport (Network.framework NWConnection, 局域网 TCP)
       │ 帧: [u32 len][payload]  (len=0 为心跳)
       ▼
  桥: bridge/spp_tcp_bridge.py（Python 参考实现，运行在树莓派/Linux/Android Termux 等有 SPP 的主机）
       │  经典蓝牙 SPP / RFCOMM
       ▼
  音响（GAIA 帧）
```

## 桥协议

完整参数、用法与测试见 [bridge/README.md](../bridge/README.md)。要点：

| 项 | 约定 |
| --- | --- |
| 帧格式 | 双向 `[u32 大端 length][payload]`，payload 为不透明字节流 |
| 心跳 | `length = 0` 空帧，默认空闲 10 秒发送，接收方静默丢弃 |
| 最大 payload | 4096 字节；超限断开当前 TCP 连接 |
| 并发 | 同一时间一个 TCP 客户端；客户端到 SPP 的命令按帧顺序串行写入 |
| 端口 | 默认 `0.0.0.0:8765`（桥监听）/ `8765`（iOS 默认输入） |
| SPP 侧 | `--spp-address`（AF_BLUETOOTH RFCOMM）或 `--spp-device`（如 `/dev/rfcomm0`）；`--spp-echo` 仅用于冒烟 |
| 错误处理 | TCP/SPP 中断后桥记录原因；SPP 异常时桥以非 0 退出 |

桥不同步解析 GAIA；一次 TCP 帧可携带粘连的多条 GAIA 帧，也可以只是半帧。拼帧、校验和重同步全部由 `core/` 完成。

## core 复用方式

iOS target 直接编译仓库中的 C++20 核心源码（不经 CMake，源码相对路径加入 Xcode target）：

- `core/src/gaia_frame.cpp`、`gaia_client.cpp`、`json.cpp`、`registry.cpp`、`session.cpp`
- 头文件搜索路径：`core/include` 与 `core/src`（自写 JSON 解析器私有的 `json.hpp`）
- Profile 资源：`profiles/` 以蓝色文件夹引用整体拷入 App bundle，运行时从 `profiles/*.json` 加载，
  不复制、不改写 Profile 数据，也不在 iOS 代码里硬编码设备名或命令值。

分层保持不变：

```text
SwiftUI Views
  └─ AppModel (ObservableObject, 主线程状态)
       └─ CoreService (串行后台队列)
            └─ CoreBridge (Objective-C++ 门面, CoreBridge.mm)
                 ├─ opensoundctl::Session / Capability 语义层（core/）
                 └─ BridgeTransport (ITransport 适配器)
                      └─ OSCTransport 协议 → BridgeTcpTransport.swift (NWConnection)
```

- `GaiaClient` 仍通过 `ITransport::read/write` 拉取字节；`BridgeTransport::read` 阻塞等待
  `BridgeTcpTransport` 的 `NSCondition` 缓冲区，超时返回 `Timeout`，对端关闭返回 `Closed`。
- 能力调用全部走 `Session::volume()/eq()/safety_mode()/subwoofer()/status()/info()`，
  不绕过 Capability 语义层发裸命令帧。
- `profiles/xiaomi_soundbar_2014.json` 保持“待真机验证”状态；iOS 端只展示设备返回的字段。

## iOS 工程与 UI

目录：`ios/OpenSoundCtl/`

- `OpenSoundCtl.xcodeproj/`：已提交的手写工程（objectVersion 56，Xcode 14+）与共享 scheme；
  `project.yml` 为等价的 XcodeGen 描述，装好 XcodeGen 时可用 `xcodegen generate` 重建。
- `OpenSoundCtl/`：
  - `OpenSoundCtlApp.swift`、`ContentView.swift`：SwiftUI 入口与页面（连接页 / 仪表盘 / 详情）。
  - `AppTheme.swift`、`Components.swift`：设计 DNA v2 组件（深色 + 能量橙 `#FF7A1A`、270° 音量环、
    14pt 粗滑轨、EQ 七选一 pill、五段响应预览、低音炮只读开关、安全模式开关、Snackbar）；
    颜色通过 `UIColor` 动态 provider 适配浅/深色外观，默认深色为主视觉。
  - `AppModel.swift`、`CoreService.swift`：状态与串行核心调用。
  - `BridgeTcpTransport.swift`：Network.framework TCP 客户端、帧编解码、心跳、错误分类。
  - `CoreBridge.h/.mm`、`OpenSoundCtl-Bridging-Header.h`：Objective-C++ 核心桥。
  - `en.lproj/` 与 `zh-Hans.lproj/`：`Localizable.strings`、`InfoPlist.strings`（英文默认 + 简体中文）。
  - `Info.plist`：仅 `NSLocalNetworkUsageDescription`（说明桥在同一局域网），无其他特殊权限；
    Bundle ID `com.iamle.opensoundctl`，部署目标 iOS 16.0，自动签名。
  - `Assets.xcassets/AppIcon.appiconset`：1024×1024 App 图标。
- Debug 构建独有：连接页“Preview connected UI (debug)”入口以及 `-OSCHost/-OSCPort/--demo/
  --demo-eq-bass/--screen-detail/--auto-connect` 启动参数，用于无真实桥时的模拟器截图与错误路径自动化；
  Release 构建通过 `#if DEBUG` 完全移除。

未实现 DFU；不暗示官方支持；连接页底部与 README 保留非官方社区免责声明。

## 构建与真机验证（需 macOS + Xcode）

工程设置自动签名；若命令行未自动选队，脚本会从钥匙串里的 Apple Development 证书解析 Team ID：
`scripts/ios-device-build.sh`（默认设备 UDID `00008140-00015DA6026B001C`，可用 `OSC_DEVICE_ID` /
`OSC_DEVELOPMENT_TEAM` 覆盖）。

手动等价命令：

```sh
xcodebuild \
  -project ios/OpenSoundCtl/OpenSoundCtl.xcodeproj \
  -scheme OpenSoundCtl \
  -configuration Debug \
  -destination 'platform=iOS,id=00008140-00015DA6026B001C' \
  -allowProvisioningUpdates \
  build

xcrun devicectl device install app --device 00008140-00015DA6026B001C \
  build/ios-device/Build/Products/Debug-iphoneos/OpenSoundCtl.app
xcrun devicectl device process launch --device 00008140-00015DA6026B001C com.iamle.opensoundctl
```

`scripts/ios-device-build.sh` 会在装机前后对比 `systemCrashLogs` 域的 `.ips` 数量，新增即失败。
真机无桥时在连接页输入不可达地址（例如 `192.0.2.1:8765`）或错误端口（例如 `127.0.0.1:1`），
预期不崩溃并在底部显示 Snackbar 友好错误（超时/无法到达），同时停止 Connecting 状态。

模拟器截图（iPhone 17，深色外观）：

```sh
scripts/ios-simulator-screenshots.sh
```

输出到 `docs/screenshots/ios/`：

| 文件 | 内容 |
| --- | --- |
| `connect.png` | 连接页：桥 IP/端口输入、连接按钮、未连接状态、局域网提示 |
| `dashboard.png` | 已连接仪表盘：音量环 + 滑杆 + EQ pills + 响应预览 + 增强开关 |
| `eq-bass.png` | EQ 选择 Bass 后的选中态与五段响应变化 |
| `detail.png` | 详情页：连接方式、Profile、输入源、诊断字段、断开按钮 |
| `connect-error.png` | 连接不可达地址的错误 Snackbar（错误路径） |

## 当前验证状态

- 本仓库当前工作节点为 Linux 主机，无 `xcodebuild` / `xcrun` / `devicectl` / iOS 模拟器，
  因此真机编译、装机、截图与 `systemCrashLogs` 对比**尚未在该主机执行**；
  需在 macOS 上用上述命令/脚本完成并补录结果。
- 已在 Linux 上验证：`bridge/test_bridge.py` 全部通过（帧编解码、分片/粘连、心跳、串行转发、超长帧拒绝）；
  `core/` 既有 C++20 测试不受影响；工程文件、plist、scheme XML 已做结构与引用完整性检查。

## 已知限制

- 桥主机必须与 iPhone 在同一局域网；iOS 首次连接会弹出本地网络权限说明。
- 参考桥单客户端；需要多客户端或自动重连时可在桥侧扩展，协议不变。
- 参考实现不内嵌 BLE；若未来走 BLE 路线，可新增 `ITransport` 实现复用同一 core。
- 协议数值与 Profile 命令覆写仍是“待真机验证”，详见 [compatibility.md](compatibility.md)。

## 验证状态（2026-12-21，macOS Xcode 27.2）

- 真机构建：`xcodebuild` iPhone-1 (00008140-00015DA6026B001C, iPhone 16) Debug 构建成功（ASC API key 自动签名，Team 34FRL39XPF，Bundle `com.iamle.opensoundctl`）。
- 真机安装与启动：`devicectl device install app` 安装成功，`devicectl device process launch` 启动成功，进程 8 秒后仍存活（无启动崩溃）。
- 崩溃检查：本地 CrashReporter 目录当日无新增 `.ips`。
- 真机截图：连接页已截取（1179x2556），界面元素齐全（桥 IP/端口输入、连接按钮、状态行、局域网说明卡、调试预览入口、免责声明）。
- 模拟器截图：iPhone 17 模拟器产出 connect / dashboard / eq-bass / detail / connect-error 共 5 张，见 `docs/screenshots/ios/`。
- 构建期修复两处编译错误（Linux worker 未能预编译 iOS 目标）：`AppModel.swift` 的 `Int.clamped` 扩展内 `min/max` 被实例方法遮蔽 → 改 `Swift.min/Swift.max`；`CoreService.swift` 的 `onDisconnect` 回调签名 `(Int)` 与 `BridgeTcpTransport` 的 `(Int, String)` 不一致 → 对齐为双参。
- 未验证项：真实桥 + 真实音响端到端连通（需要硬件现场），真机假 IP 错误路径人工点击确认（模拟器已覆盖 connect-error 场景）。
