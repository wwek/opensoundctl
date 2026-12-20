# 阶段 A 自验收报告

- 日期：2026-12-20
- 执行：GPU66 Worker（wwek 用户）
- 工作区：`/home/wwek/Projects/yxd/opensoundctl`
- 工具链：g++ 11.4.0、cmake 3.22.1、ctest、git 2.34.1、OpenJDK 17.0.21、AGP 8.1.4 / Gradle 8.4、NDK 25.1.8937393
- 命令：`scripts/ci.sh`（内含 `scripts/audit.sh`），最终退出码 0，输出 `ALL CI STEPS PASSED`

## 每步输出摘要

### 1/5 CMake 构建（0 error / 0 warning）

```text
-- Configuring done
-- Generating done
-- Build files have been written to: /home/wwek/Projects/yxd/opensoundctl/build
[100%] Built target osctl
```

`grep -ci 'warning:' build.log` = 0；构建脚本显式检查 warning 行，出现即失败。

### 2/5 ctest（4/4 通过）

```text
1/4 Test #1: test_frame .......................   Passed    0.00 sec
2/4 Test #2: test_commands ....................   Passed    0.00 sec
3/4 Test #3: test_profile ....................   Passed    0.00 sec
4/4 Test #4: test_session_mock ................   Passed    0.01 sec

100% tests passed, 0 tests failed out of 4
```

覆盖：golden 帧字节回放、坏 checksum 拒绝、截断/尾随字节/非法版本/超长 payload、命令 ID 唯一性与帧往返、
Profile 加载与匹配（UUID + 名称/厂商线索）、Session 状态机、MockTransport 能力读写、超时重试、事件回调、坏帧重同步。

### 3/5 CLI 冒烟（无蓝牙环境退出码 2）

```text
osctl: no Bluetooth subsystem found at /sys/class/bluetooth
```

`osctl list` 返回 2，输出包含明确的 Bluetooth 提示；未把无设备环境误判为成功。

### 4/5 Android assembleDebug（通过）

```text
BUILD SUCCESSFUL in 12s
42 actionable tasks: 8 executed, 34 up-to-date
```

Kotlin/Compose 编译、四个 ABI 的 JNI/CMake 构建与 APK 打包均成功。无真机连接，因此未运行仪器测试；
本期不把仪器测试列入 CI 门禁。

### 5/5 仓库审计（通过）

```text
[1/4] repository tree
checked 47 required files
[2/4] GPL-3.0 license and source headers
GPL header check done
[3/4] wording policy (trademark facts allowed only in docs/ and profile data)
wording policy check done
[4/4] leftover task markers
leftover marker check done
AUDIT PASSED
```

审计覆盖：47 个必需文件存在、LICENSE 为 GPL-3.0、源文件 SPDX 头、商标事实表述仅位于 docs 与 Profile 数据、
无遗留任务标记。

## 文件树（仓库根目录）

```text
CMakeLists.txt  LICENSE  README.md  README.zh-CN.md  .gitignore
core/include/opensoundctl/{transport,gaia_frame,gaia_commands,gaia_client,profile,registry,capabilities,session,result}.hpp
core/src/{gaia_frame,gaia_client,json,registry,session}.cpp
profiles/xiaomi_soundbar_2014.json
platform/cli/{main.cpp,rfcomm_transport.hpp,rfcomm_transport.cpp}
platform/android/{settings.gradle,build.gradle,gradle.properties,gradlew,gradle/wrapper/*,local.properties.example}
platform/android/app/{build.gradle,proguard-rules.pro,src/main/AndroidManifest.xml}
platform/android/app/src/main/java/org/opensoundctl/app/{MainActivity,DeviceRepository,NativeBridge,SppTransport}.kt
platform/android/app/src/main/jni/{CMakeLists.txt,jni_bridge.cpp}
platform/android/app/src/main/res/values/{strings.xml,themes.xml}
platform/ios/README.md
tests/{test_support.hpp,test_frame.cpp,test_commands.cpp,test_profile.cpp,test_session_mock.cpp}
docs/{protocol_notes.md,compatibility.md,selfcheck-report.md}
scripts/{ci.sh,audit.sh}
```

## 已知限制（交给独立审查关注）

1. 目标设备命令覆写值来自社区线索，未真机设备实测校准；Profile 数据声明为“待验证”。
2. 未实现 DFU、iOS 原生 SPP、云功能；不在本期范围。
3. `GaiaClient` 为单线程同步模型；事件帧在后续请求循环中分发，未做并发请求。
4. Android 无真机仪器测试；`assembleDebug` 与四个 ABI 的原生库构建是本期 Android 门禁。
5. 如果审查发现 P0，原 Worker 修复后需重跑 `scripts/ci.sh` 与本报告中列出的命令。

## v1.1 修复记录（对应独立审查 docs/review-report.md，2026-12-21）

审查结论 NEEDS-FIX（P0=1、P1=2、P2=7）。本轮逐条处置如下；全部修完后在干净构建目录重跑
`./scripts/ci.sh`（含 `scripts/audit.sh`）与 Android `assembleDebug`，均通过。

### P0-1　流解析：合法帧 + 尾随字节被销毁（已修复）

- `core/src/gaia_frame.cpp`：`parse_frame()` 的 `consumed` 契约改为——仅在完整帧校验通过后写入帧长
  （`Ok` = 恰好一帧；`UnexpectedTrailingBytes` = 已成功解析一帧、余量属于后续帧）；所有错误路径 `consumed` 保持 0。
- `core/src/gaia_client.cpp`：读循环重写为“缓冲区 + 逐帧解析”。每次 `read()` 的字节追加到 `buffer_`，
  循环每成功解析一帧只消费 `consumed` 个字节，余量留在缓冲区继续解析；`Truncated` 等待下一次读取；
  仅对 `BadChecksum` / `InvalidVersion` / `LengthMismatch` 逐字节重同步，且重同步时清空未完成分段。
- 新增 MockTransport 回归测试（`tests/test_session_mock.cpp`）：单次 read 返回“事件帧+匹配响应”两帧粘连
  （审查者复现的漏测场景，断言 ok=1 且 events=1）、“合法帧+1 字节尾随”（ok=1）、
  分段响应粘连重组、默认参数“第一次超时第二次成功”。
- `docs/protocol_notes.md` 解析规则一节同步改写（consumed 契约、粘帧处理、重同步条件）。
- 审查表中其余场景由上述实现自然覆盖：“坏校验帧+合法响应”走逐字节重同步后正常匹配（既有用例仍通过）。

### P1-1　0x0013–0x0016 命令 ID 无出处（已修复：删除）

- 对照 `/home/wwek/orca/material/mibar_strings.txt`：`COMMAND_SET/GET_EQ_CONTROL` 之后紧邻的是
  bass boost / 3D enhancement / switch EQ，不存在 0x0013–0x0016 对应的“用户 EQ”占位；
  用户 EQ 只有 `COMMAND_SET_USER_EQ_CONTROL` / `COMMAND_GET_USER_EQ_CONTROL` /
  `COMMAND_GET_USER_EQ_CONTROL_GROUP` 三个符号且无数值，而项目 profile 的用户 EQ 实际映射
  538/539（0x21A/0x21B，与 `UserEQ0x21A` 类名一致）。
- 处置：删除 `SET/GET_USER_EQ_CONTROL`、`SET/GET_USER_EQ_CONTROL_GROUP`（0x0013–0x0016），
  以及同样无出处的 `VENDOR_SPECIFIC`（0xFF01）、`GAIA_COMMAND_INVALID`（0xFFFF）。
  `VENDOR_CSR = 0xFF00` 保留（CSR 公开 vendor id；mibar 字符串仅有常量名，已在注释注明）。
- `gaia_commands.hpp` 每个常量注明来源类别（CSR 公开规范 / 参考 jar 字符串名 / 待真机验证数值），
  并与 profile 覆写值逐一对照标注；`tests/test_commands.cpp` 同步更新。

### P1-2　默认无重试（已修复）

- `GaiaClient::request` 第 5 参数按审查建议由 `retries` 改名为 `attempts`，语义 = 总发送次数（下限 1），
  默认 2 = 首次发送 + 1 次超时重试；头文件注释与 `docs/protocol_notes.md` 均已写明。
- 新增默认参数 Mock 测试：第一次 read 超时、第二次尝试返回响应，断言共写入 2 次且请求成功。

### P2（修 3 项，其余 4 项记入 docs/compatibility.md 已知项）

- P2-1 已修：`PayloadAssembler` 接入运行时——`GaiaClient` 依据 FLAG_MORE 重组分段响应后再做命令/序号
  匹配；新增累计上限 `GAIA_MAX_ASSEMBLED_PAYLOAD = 4096` 防无界增长；`reset_stream()` 一并清空分段状态。
- P2-2 已修：`parse_frame()` 错误路径不再写 `consumed`（见 P0-1），`tests/test_frame.cpp` 补充断言
  尾随字节场景下 `consumed == 11` 且 frame 内容有效。
- P2-4 已修：`MainActivity.kt` 改用 `registerForActivityResult(ActivityResultContracts.RequestPermission())`
  注册权限回调，删除弃用的 `onRequestPermissionsResult` 覆写；干净重编译后 Kotlin 0 警告。
- P2-3 / P2-5 / P2-6 / P2-7 未修，已记入 `docs/compatibility.md`“v1.1 已知项”表（含现状与建议）。
- 另：`scripts/audit.sh` 的遗留标记扫描排除 `docs/review-report.md`（审查报告本身引用了遗留标记字样作为
  审查证据，而该报告按任务约定不可修改）。

### v1.1 验证结果

- `./scripts/ci.sh` 全绿，输出 `ALL CI STEPS PASSED`；C++ 构建 0 error / 0 warning。
- ctest 4/4 通过（test_session_mock 扩展：粘帧、尾随字节、分段重组、默认重试均覆盖）。
- Android `assembleDebug` 干净重编译（删除 `app/build` 后全量 42 tasks）：`BUILD SUCCESSFUL in 29s`，
  0 条 Kotlin `w:` 警告；四个 ABI JNI/CMake 均构建。
- `scripts/audit.sh`：`AUDIT PASSED`（47 个必需文件、GPL 头、商标措辞、遗留标记）。
- 未 push（无远端）；单 commit 提交，commit message 前缀 `fix(reviewer-findings):`。
