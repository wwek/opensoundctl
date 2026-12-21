<div align="center">

# OpenSoundCtl 中文说明

  <a href="README.zh-CN.md">简体中文</a> | <a href="README.md">English</a>

</div>

首个支持设备：小米电视 2 / 小米电视 3 配套回音壁（小米电视音响，2014–2015）——兼容性矩阵见 docs/compatibility.md。

## 为什么做

很多 2014 年前后的蓝牙音响仍然可用，但厂商 App 已经停止维护。OpenSoundCtl 把“能做什么”写成开放数据（Profile），
把“怎么通信”写成可测试的 C++20 核心，让社区可以为同一类设备贡献配置，而不是各自维护一套不可复用的控制代码。

项目遵守：

- 不复制任何闭源实现代码；实现依据是公开的 GAIA 协议常量名/语义与社区整理的事实性资料。
- 不使用硬件厂商商标做宣传；Profile 中出现的匹配字符串只用于识别设备广播，不构成背书。
- 许可证 GPL-3.0-or-later，防止闭源魔改。

## 组件关系

1. `ITransport` 只负责打开/关闭、字节读写和通知回调；Android 用 `BluetoothSocket`，Linux/macOS 用 RFCOMM socket，单测用 `MockTransport`。
2. `gaia_frame` 实现 8 字节头、payload 上限 254、FLAG_CHECK 校验和与分段重组。
3. `GaiaClient` 在同一 transport 上做同步请求-响应，处理超时、重试、序号匹配和非目标帧事件回调。
4. `DeviceProfile` 由 JSON 描述匹配规则、能力集与命令覆写；`ProfileRegistry` 负责加载和匹配。
5. `Session` 持有状态机（Disconnected → Connecting → Ready/Failed → Disconnected）并组装各能力门面。
6. Android UI 通过 JNI 调用同一个 `Session`；CLI 直接调用同一个 `Session`，行为一致。

## 构建与验收

```sh
cmake -S . -B build
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/osctl list
cd android && ./gradlew assembleDebug
cd ../../ && scripts/audit.sh
```

`scripts/ci.sh` 会依次执行构建（检查 0 warning）、ctest、CLI 冒烟、Android `assembleDebug` 与仓库审计，
并把每步摘要写入 `docs/selfcheck-report.md`。Android 仪器测试需要真机，本期不运行，报告中会注明。

## 设备匹配规则

`ProfileRegistry::match` 要求：广播的服务 UUID 命中 Profile 的 `service_uuids`，且设备名前缀或厂商 ID 至少命中一项。
只有标准 SPP UUID 的设备不会被误匹配，避免把任意串口设备当成音响。

## 数据文件约定

- `commands` 的键名是能力层使用的语义名（如 `volume_get`、`eq_set`、`trace_get`），值是 16 位命令 ID。
- `eq_styles`、`sources` 把应用可用字符串映射为单字节载荷值。
- `volume.min/max/step` 控制音量范围（目标设备为 1–31 步进）。
- 未知命令不猜测：能力接口返回 `Unsupported`，UI/CLI 显示明确错误。

## 安全与隐私

- 不联网、不上传设备信息、不申请定位以外的权限（Android 扫描在旧系统可能需要位置权限）。
- 安全模式命令只封装设备已有的防扫描功能，是否生效取决于固件。
- 所有输入（名称、MAC、JSON、帧长、序号、校验和）在解析时都会校验；坏帧被丢弃或拒绝，不会越界读写。

## 路线

- 近期：在设备上实测校准命令覆写表，补充 golden 帧样例，完善兼容性矩阵。
- iOS：已实现路线 2（SwiftUI App 经局域网 TCP ↔ SPP 参考桥复用同一 C++20 core），见 `docs/ios-bridge.md`、`ios/README.md`、`bridge/README.md`；真机校准待完成。
- 后续：更多设备 Profile。
- 不在路线内：DFU、云服务、非音频设备。

## 支持的设备

OpenSoundCtl 以「设备 Profile」方式扩展支持范围。当前内置：

| 设备 | 传输 | 状态 |
|---|---|---|
| 2014 年电视配套回音壁（社区资料） | 蓝牙经典 SPP | 待设备实测校准 |

新增设备 = 在 `profiles/` 添加一个 JSON（匹配规则 + 命令覆写），并在 `docs/compatibility.md` 登记；无需改动核心代码。欢迎提交 Issue/PR 扩充设备支持。