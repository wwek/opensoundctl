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
