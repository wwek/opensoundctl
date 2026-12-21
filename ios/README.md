# iOS App（路线 2：局域网 TCP ↔ SPP 桥）

Apple 的 iOS 公开 API 不提供 Classic Bluetooth SPP/RFCOMM 通道；External Accessory 框架要求 MFi 认证配件，
本文目标设备不属于该类别。因此本仓库**不实现 iOS 原生 SPP 客户端**，也**不走**私有 API、越狱、企业证书分发。

本期实现 [路线 2 外部桥接](https://github.com/wwek/opensoundctl) 的完整 iOS 端：

```text
iPhone（SwiftUI App） ──局域网 TCP 帧──▶ 桥（bridge/spp_tcp_bridge.py）──经典蓝牙 SPP──▶ 音响
```

- iOS Transport：`Network.framework` `NWConnection`，帧格式 `[u32 len][bytes]`，`len=0` 为心跳。
- 协议与 core 复用细节：[docs/ios-bridge.md](../docs/ios-bridge.md)
- 参考桥与参数说明：[bridge/README.md](../bridge/README.md)
- 其他路线（BLE 直连、私有 API 等）均不在本期范围。

## 目录

```text
ios/OpenSoundCtl/
  project.yml                         # 等价 XcodeGen 描述（可选）
  OpenSoundCtl.xcodeproj/             # 已提交工程 + 共享 scheme（Xcode 14+）
  OpenSoundCtl/
    OpenSoundCtlApp.swift
    ContentView.swift                 # 连接页 / 仪表盘 / 详情页
    AppModel.swift                    # 状态与命令
    CoreService.swift                 # 串行后台核心调用
    BridgeTcpTransport.swift          # NWConnection + 帧编解码 + 心跳
    CoreBridge.h / CoreBridge.mm      # Objective-C++ 门面 → core/
    OpenSoundCtl-Bridging-Header.h
    AppTheme.swift / Components.swift # 设计 DNA v2 组件
    Info.plist
    Assets.xcassets/
    en.lproj/ zh-Hans.lproj/          # 英文默认 + 简体中文
```

core 的 `core/src/*.cpp` 与 `core/include` 经相对路径直接加入 Xcode target（不使用 CMake）；
`profiles/` 以文件夹引用整体拷入 bundle，运行时加载，不改写 Profile。

## 构建

要求：macOS + Xcode（iOS 16.0+ SDK），真机自动签名，Bundle ID `com.iamle.opensoundctl`，
部署目标 iOS 16.0。没有 XcodeGen 也能直接构建（已提交 `.xcodeproj`）。

```sh
# 真机编译 + 安装 + 启动 + 崩溃日志对比（默认 iPhone-1 UDID）
scripts/ios-device-build.sh

# 或手动：
xcodebuild \
  -project ios/OpenSoundCtl/OpenSoundCtl.xcodeproj \
  -scheme OpenSoundCtl \
  -destination 'platform=iOS,id=00008140-00015DA6026B001C' \
  -allowProvisioningUpdates build
```

若本机项目未预置 Team，脚本会从钥匙串 Apple Development 证书提取 Team ID 并传
`DEVELOPMENT_TEAM=...`；也可显式 `OSC_DEVELOPMENT_TEAM=XXXXXXXXXX scripts/ios-device-build.sh`。

## 使用

1. 在树莓派/Android Termux/Linux 主机运行参考桥，连接音响：
   `python3 bridge/spp_tcp_bridge.py --spp-address <MAC> --listen-port 8765`
2. iPhone 与桥接入同一局域网，App 连接页填入桥 IP 与端口 8765，点击连接。
3. 无桥时可输入不可达地址验证错误提示（Snackbar 友好报错、不崩溃）。
4. Debug 构建连接页提供“Preview connected UI (debug)”示例入口，仅用于 UI 预览/截图。

## 权限与合规

- 仅声明本地网络用途说明（`NSLocalNetworkUsageDescription`：桥在同一局域网），无其他特殊权限。
- 不实现 DFU；不暗示官方支持；不联网采集数据；免责声明见连接页与根 README。
- 不构建 iOS 原生 SPP、不使用私有 API。
