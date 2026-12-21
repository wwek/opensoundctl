# AGENTS.md — OpenSoundCtl 贡献者与 AI 协作规范

本文件适用于所有进入本仓库的贡献者（人类或 AI agent）。项目的核心约束是：**纯净的 C++20 语义核心 + 数据驱动的设备 Profile + 可审计的合规边界**。任何改动都不得破坏以下规定。

## 0. AI agent 必读与硬性禁令

- AI 修改本仓库前，必须先阅读 `docs/protocol_notes.md`、`docs/compatibility.md` 与本文件；涉及 iOS/桥接时还必须阅读 `docs/ios-bridge.md`。
- **禁止绕过 `scripts/ci.sh`**：不得删减/跳过其中的构建、ctest、CLI 冒烟、Android 构建或 `scripts/audit.sh` 步骤来让改动“变绿”；也不得用屏蔽 warning、删除失败测试或放宽审计规则的方式通过。
- **禁止直接 push `main`**：所有改动经分支 + PR，或由参谋/维护者代推；提交前必须本地 `scripts/ci.sh` 全绿。
- 不得提交任何密钥、token、签名私钥或本机私有配置（如 `android/local.properties`）。
- 提交信息遵循约定式前缀（`feat:` / `fix:` / `docs:` / `refactor:` / `test:` / `chore:`），docs 类改动与代码类改动分开提交。
- 每次改动完成后运行 `scripts/ci.sh`；禁止在 CI/审计失败的状态下宣称完成。

## 1. 合规红线

- **不使用任何厂商商标做宣传**：项目名、图标、宣传文案、商店描述不得使用设备厂商商标；商标仅允许在 `docs/` 与 `profiles/` 中作事实性、指明兼容对象的描述（nominative use）。
- **协议实现保持中性表述**：文档与注释只描述公开规范或社区整理的事实性线索；禁止使用“逆向”“抓包”“破解”等表述，禁止复制任何闭源实现源码。
- **不实现 DFU / 固件升级**：不得添加 DFU 命令执行路径、升级入口或相关 UI。
- **不承诺官方支持**：所有输出与 UI 保持“非官方社区项目、与厂商无关”的免责声明；兼容状态如实标注。
- **隐私零联网**：
  - Android 不得添加 `INTERNET` 权限或任何遥测/崩溃上报 SDK；
  - iOS 仅允许连接同一局域网内的桥（`NSLocalNetworkUsageDescription` 说明“桥在同一局域网”），不得访问公网、不得加入第三方统计/广告 SDK；
  - 不采集、不上传任何设备数据或用户数据。

## 2. 架构铁律

- `core/` 是**纯 C++20、零平台依赖**的语义核心；禁止在 `core/` 中包含/导入任何平台头文件（`jni.h`、`Foundation/…`、`Network/…`、Android/Compose 等），不得引入第三方依赖。
- 所有平台差异必须通过 `ITransport` 抽象注入（Android SPP、Linux RFCOMM、iOS `Network.framework` 桥、`MockTransport`）；`core/` 只依赖 `ITransport` 与纯 std。
- **Capability 语义层不可绕过**：UI/桥/CLI 必须通过 `Session` 的 `VolumeControl`、`EqControl`、`Safety`、`Subwoofer`、`Diagnostics` 等语义接口操作设备；禁止在平台层直接拼发裸 GAIA 命令帧——除非该命令已在 Profile 的 `commands` 表中有明确定义并被语义层使用。
- Profile 数据驱动：设备差异只放在 `profiles/*.json`，不得在 `core/`、UI 或 Transport 中硬编码设备名、命令 ID、EQ 映射或音量范围。
- iOS 直接编译 `core/src/*.cpp` + `core/include`（不使用 CMake），桥协议由独立 Transport 实现；新增平台时同样不得复制核心逻辑。

## 3. Profile 纪律

- **新设备 = 新增 JSON Profile + 在 `docs/compatibility.md` 登记**；不得通过修改已有 Profile 来伪装支持新设备。
- 每条命令覆写都必须标注来源类别：`公开规范` / `mibar 字符串` / `待真机验证`；**无出处的数值禁止入库**。
- 未在真机上完成读写验证的能力，状态一律标为“待验证”；不得把社区线索或字符串表推断值写成“已验证/实测值”。
- 校准后只改 JSON 与 `docs/compatibility.md`，不改核心算法；无出处或冲突的命令 ID 必须删除并记录原因。
- 删除/改名 Profile 字段或语义键时，必须同步更新测试、文档与所有平台适配层。

## 4. 质量门槛

- 每个 PR 前必须在本地完整运行 `scripts/ci.sh`，且满足：
  - C++ 构建 **0 error / 0 warning**（项目将 warning 视为失败）；
  - `ctest` 全部通过；
  - CLI 无蓝牙环境冒烟退出码 2 且提示明确；
  - Android `assembleDebug` 通过；
  - `scripts/audit.sh` 通过（必需文件、GPL 头、商标用语策略、残留标记）。
- 提交信息使用约定式前缀；**docs 类与代码类分开提交**，避免文档改动混入功能代码提交。
- 不引入不必要的依赖；新依赖必须说明理由、许可证兼容（GPL-3.0-or-later）并通过审计。
- 所有源码文件带 GPL-3.0-or-later SPDX 头；不得留下任务标记词（审计会扫描）。

## 5. 测试要求

- **任何帧格式/协议编解码改动必须带 golden 测试**：固定字节样例的编码/解析/错误路径（坏校验、截断、尾随、超长等）都要覆盖。
- **任何 `GaiaClient` 行为改动必须带 `MockTransport` 回归测试**，且必须包含**多帧粘连**场景（一次 read 返回多帧/响应+事件/半帧 + 多帧），以及超时重试、分段重组与坏帧重同步。
- 能力层/Session/Profile 行为改动必须补对应单元测试；桥协议改动必须补 `bridge/test_bridge.py` 用例。
- 测试必须可离线、可重复运行，不依赖真实设备或网络；不得删除或削弱既有断言来通过。

## 6. 安全与隐私

- 不采集、不上传任何用户/设备数据；日志与 UI 不输出 raw 十六进制命令或调试详情到正式界面。
- 密钥、token、证书、签名私钥、个人路径配置一律不入库；`local.properties` 等只保留 example。
- 公开仓提交前必须执行**泄漏三查**：
  1. 工作树全文 grep（密钥/token/私钥/个人路径/内部域名）；
  2. 全历史 blob grep（`git rev-list --all` + `git grep`/`git cat-file` 扫描历史对象）；
  3. 提交元数据检查（author/committer 邮箱、commit message、tag 中不得含敏感信息）。
- 外部输入（网络、桥帧、Profile JSON、JNI 边界）必须做长度/边界/空指针检查，避免越界与无界内存增长。

## 7. 平台红线

- **iOS**：不碰私有 API、越狱路线、企业证书分发、MobileSubstrate 等；只使用公开 `Network.framework`/SwiftUI/Foundation；不实现原生 Classic SPP；仅本地网络连接桥；无第三方 UI 库。
- **Android**：不申请多余权限（仅必要的蓝牙连接/扫描权限，禁止 `INTERNET`）；不引入统计/广告 SDK；保持 minSdk 26。
- **不做非音频设备**：电视、灯具、扫地机等设备不支持，不得为其添加 Profile 或功能。
- 不实现 DFU/固件升级；不承诺官方支持；跨平台输出保持同样的合规免责声明。

## 8. 交付检查清单（提交前）

1. `scripts/ci.sh` 本地全绿，`scripts/audit.sh` 通过；桥改动额外跑 `python3 bridge/test_bridge.py -v`。
2. 协议/帧/GaiaClient 改动带对应 golden / MockTransport 回归测试。
3. 新 Profile 已登记 `docs/compatibility.md`，来源类别与“待验证”状态标注完整。
4. UI/文档包含非官方支持与无 DFU 声明；商标仅作事实性兼容描述。
5. 提交信息前缀正确，docs 与代码分开提交，未直接 push `main`。
6. 泄漏三查通过，无密钥/token/本机私有配置入库。
