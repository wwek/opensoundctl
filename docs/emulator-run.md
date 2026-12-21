# Android 模拟器实跑记录（gpu66）

日期：2026-12-21 · HEAD：`7ad6710` · 目的：验证「gpu66 能否高效跑 Android 模拟器」，并用无头模拟器对 Android App 做一次完整冒烟（安装 → 启动 → UI 渲染 → 崩溃检查）。

**结论：可以。** gpu66 具备 KVM 硬件加速，Android 14 x86_64 无头模拟器冷启动约 94 秒；App 安装、启动、UI 渲染全部正常，全程 0 崩溃。模拟器无蓝牙适配器，SPP 连接路径仍需真机验证。

## 环境与准备

| 项 | 值 |
| --- | --- |
| 主机 | gpu66，32 核 / 47GB RAM，Linux |
| KVM | `/dev/kvm` 对 wwek 可读写；`emulator -accel-check` → `KVM (version 12) is installed and usable` |
| Android SDK | `/home/wwek/Android/Sdk`；本次补装 `emulator`、`system-images;android-34;google_apis;x86_64`、`platform-tools`（sdkmanager 退出码 0） |
| AVD | `osctl` = `pixel_6` + Android 14（API 34）google_apis/x86_64，512MB sdcard |
| JDK / Gradle | Java 17；仓库自带 wrapper，`assembleDebug` BUILD SUCCESSFUL |

## 启动与耗时（效率证据）

无头启动命令：

```sh
emulator -avd osctl -no-window -no-audio -no-boot-anim -gpu swiftshader_indirect \
         -no-snapshot -memory 4096 -cores 4 &
```

- 冷启动耗时：**94 秒**（从 emulator 进程启动到 `adb wait-for-device` + `getprop sys.boot_completed` == 1 的墙钟时间，首次冷启动，无快照）。
- 之后每次操作（`am start`、截图、UI 遍历）均为秒级响应；GPU 用 `swiftshader_indirect` 软渲染仍流畅。
- `adb devices`：`emulator-5554 device`；系统版本 Android 14，`ro.product.model` = `sdk_gphone64_x86_64`。

## App 安装与实跑结果

| 步骤 | 命令 | 结果 |
| --- | --- | --- |
| 构建 | `./gradlew assembleDebug`（仓库 wrapper） | BUILD SUCCESSFUL，APK 13.2MB |
| 安装 | `adb install -r app/build/outputs/apk/debug/app-debug.apk` | `Success` |
| 启动 | `adb shell am start -n org.opensoundctl.app/.MainActivity` | 正常启动，系统弹出 `BLUETOOTH_CONNECT` 运行时权限对话框（API 34 预期行为） |
| 授权 | 点击「Allow」 | 回到主界面，不再显示权限缺失提示 |
| 主界面 | Compose UI | 「设备 / Devices」卡（`Profile: soundbar_2014_spp`、「已配对设备」「扫描」）、「控制 / Control」（连接状态）、「状态 / Status」「诊断 / Diagnostics」全部渲染正常 |
| 扫描 | 点击「扫描」 | 优雅失败：显示「错误: Bluetooth discovery permission denied」（模拟器无蓝牙适配器，符合预期的降级路径，不崩溃） |
| 停止/重启 | `am force-stop` + `am start` | 重启正常，进程存活 |

截图（`docs/screenshots/`）：

- `emulator-permission.png` — 首次启动的系统权限对话框
- `emulator-home.png` — 授权后的主界面（设备卡 + 控制卡）
- `emulator-scan.png` — 点击「扫描」后的降级提示（无蓝牙环境）
- `emulator-control.png` — 下滑后的控制/状态/诊断卡

## 崩溃检查

- `adb logcat -d | grep -i "FATAL\|AndroidRuntime"`：唯一一条 FATAL 来自系统自带 `com.google.android.googlequicksearchbox:search`（Google 搜索框在模拟器上的已知问题），与本项目无关；`AndroidRuntime` 行均为 uiautomator 正常启停。
- `logcat -b crash` 中无 `org.opensoundctl.app` 条目；`Force finishing activity org.opensoundctl.app` 计数为 0。
- 结论：**App 全程 0 崩溃**。

## 资源占用

| 项 | 值 |
| --- | --- |
| 模拟器配置 | `-memory 4096 -cores 4`（即 4GB 内存 / 4 核上限） |
| App 内存 | `dumpsys meminfo`：TOTAL PSS ≈ 55.5 MB（含 Compose UI） |
| 主机余量 | 32 核 / 47GB：同时跑模拟器（≤4GB）+ Gradle 构建余量充足 |

## 局限与后续

- 模拟器镜像没有经典蓝牙适配器，SPP/RFCOMM 连接与 GAIA 命令路径只能在真机验证；模拟器适合做 UI 回归、权限流、崩溃冒烟。
- 后续可把「无头模拟器启动 + install + launch + 截图 + logcat 崩溃检查」纳入 CI 冒烟步骤（可复用本文档命令）。
