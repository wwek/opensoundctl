# 兼容性矩阵

状态定义：

- **已验证**：真机连接、命令读写与返回值均已设备实测/实测确认。
- **待验证**：有社区线索与 Profile 配置，但本仓库尚未在真机上运行。
- **不支持**：平台或协议路线不存在，或本期明确不实现。

| 设备/平台 | 传输 | Profile | 状态 | 备注 |
| --- | --- | --- | --- | --- |
| 小米电视 2 / 小米电视 3 配套回音壁（小米 SoundBar，2014–2015；非 Mini/2 代后续型号） | 经典蓝牙 SPP | `soundbar_2014_spp` | 待验证 | 依据社区公开资料；名称前缀（MiBar / Xiaomi SoundBar / Mi SoundBar / SoundBar）与命令覆写需真机实测校准。本行为描述兼容性的事实性引用，非官方支持声明 |
| 其他 SPP 音频外设 | 经典蓝牙 SPP | 无 | 待验证 | 需新增 Profile；仅有 SPP UUID 不会被自动匹配 |
| Android（API 26+） | BluetoothSocket RFCOMM | 同上 | 待验证 | 需要 `BLUETOOTH_CONNECT` 运行时权限；无真机不跑仪器测试 |
| Linux / macOS CLI | RFCOMM socket | 同上 | 部分验证 | 构建与无设备错误路径已自动化；真机连接待验证 |
| iOS 原生 SPP | Classic SPP 不可用 | — | 不支持 | iOS 无公开 Classic SPP/RFCOMM API，见 `ios/README.md` |
| iOS App（路线 2：局域网 TCP ↔ SPP 桥） | `Network.framework` TCP → 参考桥 → 经典蓝牙 SPP | `soundbar_2014_spp` | 待验证 | 见 `docs/ios-bridge.md`、`bridge/README.md`；真机编译/装机/桥链路待 macOS + 真机实测 |
| DFU / 固件升级 | — | — | 不支持 | 本期明确不做 |
| 电视/灯/扫地机等非音频设备 | — | — | 不支持 | 不属于项目范围 |

## 本期自动验证覆盖

| 项目 | 结果来源 |
| --- | --- |
| CMake 构建与 0 warning | `scripts/ci.sh` 构建日志 |
| 4 组单元测试（含 golden 帧与坏校验） | `ctest --test-dir build` |
| CLI 无蓝牙环境退出码 2 | `scripts/ci.sh` 冒烟步骤 |
| Android `assembleDebug` | `scripts/ci.sh` Gradle 步骤 |
| 仓库树/GPL/禁用词/残留标记审计 | `scripts/audit.sh` |

报告见 `docs/selfcheck-report.md`。独立性审查由项目协调方另派审查者执行，不在本报告内。

## v1.1 已知项（独立审查 P2，未修）

本轮已修复 P2-1（分段重组接入运行时）、P2-2（`parse_frame` 错误路径不再写 `consumed`）、
P2-4（Kotlin 权限回调改用 `ActivityResultLauncher`，消除 assembleDebug 的弃用警告）。
其余 P2 作为已知项保留，不影响本期门禁，但真机化/ hardening 前需处理：

| 编号 | 已知项 | 现状与风险 | 建议 |
| --- | --- | --- | --- |
| P2-3 | 协议表述的可核实性 | 帧格式与文档自洽并声明未真机验证，但“公开 CSR GAIA 语义”缺少引用；任务材料中的 version/checksum 说法与文档不同 | 设备实测后按结果重写措辞，明确区分“本项目自定义实现”与外部规范 |
| P2-5 | JNI 每次能力调用都 `connect()` | `connect()` 在 Ready 时幂等，但状态异常会在普通读操作里触发阻塞的 `BluetoothSocket.connect()` | 入口先检查 Session 状态，不是 Ready 就直接返回 `NotConnected` |
| P2-6 | Kotlin 读线程字段可见性 | `nativeHandle` / `reading` 非 `@Volatile`，`dispose()` 后读循环可能多跑一段；native 侧句柄校验避免 UAF | 改为 `@Volatile` 或 `AtomicLong` |
| P2-7 | JSON 解析器非严格 | 手写解析限制深度 32 且无越界路径，但接受 `1.` 这类非标准数字，孤立代理项会生成非法 UTF-8 | 若 profile 来自外部，补严格数字/Unicode 校验 |
