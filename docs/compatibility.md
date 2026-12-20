# 兼容性矩阵

状态定义：

- **已验证**：真机连接、命令读写与返回值均已设备实测/实测确认。
- **待验证**：有社区线索与 Profile 配置，但本仓库尚未在真机上运行。
- **不支持**：平台或协议路线不存在，或本期明确不实现。

| 设备/平台 | 传输 | Profile | 状态 | 备注 |
| --- | --- | --- | --- | --- |
| 2014 年电视配套回音壁（社区协议适配资料） | 经典蓝牙 SPP | `soundbar_2014_spp` | 待验证 | 名称前缀与命令覆写来自社区线索；需真机校准 |
| 其他 SPP 音频外设 | 经典蓝牙 SPP | 无 | 待验证 | 需新增 Profile；仅有 SPP UUID 不会被自动匹配 |
| Android（API 26+） | BluetoothSocket RFCOMM | 同上 | 待验证 | 需要 `BLUETOOTH_CONNECT` 运行时权限；无真机不跑仪器测试 |
| Linux / macOS CLI | RFCOMM socket | 同上 | 部分验证 | 构建与无设备错误路径已自动化；真机连接待验证 |
| iOS 原生 | Classic SPP 不可用 | — | 不支持 | 见 `platform/ios/README.md` |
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
