# 独立只读审查报告（OpenSoundCtl v1）

- 审查对象：`/home/wwek/Projects/yxd/opensoundctl`，commit `c2b7dfa283354b9a9a9cbab4532927735535fc3e`
- 审查日期：2026-12-21
- 审查方式：纯静态阅读 + 只读复现。除本报告外原仓库未修改（写入本报告前后 `git status --short` 仅显示 `?? docs/review-report.md`）。
  - CI / audit 在 `/tmp/opencode/ci-test-repo` 的仓库副本中执行，并删除副本中全部 build 目录以获得**干净构建**。
  - 流解析缺陷用 `/tmp/opencode/verify_stream.cpp`、`verify_stream2.cpp` 独立编译，链接仓库既有 `build/libopensoundctl_core.a` 复现，未改动仓库源码。
- 结论：**NEEDS-FIX**。P0 = 1，P1 = 2，P2 = 7。

---

## 一、自验收声明复核

| 声明 | 复核结果 |
| --- | --- |
| CI 0 警告 | **部分不成立**。C++ 部分确为 0 warning（`scripts/ci.sh:16-21` 只 grep `build.log`）；但 `assembleDebug` 输出含 Kotlin 弃用警告：`MainActivity.kt:70:15 'onRequestPermissionsResult(...)' is deprecated. Deprecated in Java`。整体不是“0 警告”。 |
| ctest 4/4 | 成立。干净目录执行 `./scripts/ci.sh` 退出码 0，`100% tests passed, 0 tests failed out of 4`。 |
| audit 通过 | 成立，且**确实能抓问题**：在副本中分别注入 `TODO` 标记与商标词，`audit.sh` 均退出 1 并精确报告文件。 |
| Android assembleDebug 成功 | 成立。`BUILD SUCCESSFUL in 34s`，四个 ABI 的 JNI/CMake 均构建；无真机仪器测试（报告已声明）。 |

CI 完整日志：`/tmp/opencode/ci-run.log`；audit 负例日志：`/tmp/opencode/audit-negative*.log`。

---

## 二、P0（必须修复）

### P0-1　GaiaClient 把“合法帧 + 尾随字节”当成坏帧并销毁，合并读导致响应丢失/事件丢失

**位置**：`core/src/gaia_client.cpp:45-71`（尤其 `:52-57`）、`core/src/gaia_frame.cpp:79-88`。

`parse_frame()` 在 `data.size() > total` 时返回 `UnexpectedTrailingBytes`，但**已经把 `*consumed` 正确设置为合法帧前缀长度 `total`**（`gaia_frame.cpp:80-82`）。`GaiaClient::request()` 对**所有非 Ok 错误**一律忽略 `consumed`，只从缓冲区头部删除 **1 个字节**并重解析：

```cpp
if (parse_error != FrameError::Ok) {
    buffer_.erase(buffer_.begin());          // 丢弃一字节，而不是消费 consumed 字节
    last_error = ...; progressed = true; continue;
}
```

这不是纯理论问题：`platform/cli/rfcomm_transport.cpp:202-210` 的 `recv()` 一次最多读 4096 字节，Android `JniTransport::read()` 也从队列一次返回整块；真实 SPP 流中一帧、多帧、半帧都可能出现。用仓库静态库独立复现（期望均为 ok=1、events=1）：

| 单次 read 的内容 | 实测结果 |
| --- | --- |
| `[匹配响应][事件帧]` | `ok=0, code=6 (invalid version/ProtocolError), events=1` —— **响应被逐字节重同步销毁，命令失败** |
| `[事件帧][匹配响应]` | `ok=1, events=0` —— 事件被静默丢弃 |
| `[合法响应][1 字节杂讯]` | `ok=0, events=0` —— 一字节尾随数据导致整帧丢失 |
| `[坏校验帧][合法响应]` | `ok=1`，但逐字节扫描才恢复，且首帧事件丢失 |

根因有两层：① `parse_frame` 对尾随字节返回错误而不是“帧已解析成功、剩余字节留待下一帧”；② 客户端在错误分支丢弃 `consumed`。正确做法：对 `UnexpectedTrailingBytes` 用 `consumed` 消费合法前缀并作为正常帧处理，仅对 `BadChecksum/InvalidVersion/LengthMismatch` 做逐字节重同步。

**测试为何没抓到**：`tests/test_support.hpp:56-66` 的 `MockTransport::read()` 每次只返回 `incoming` 中的一个元素；`test_session_mock.cpp:98-108`、`104-109` 的事件分发与坏帧重同步用例都把每帧放在**独立的 read** 中。因此“坏帧重同步”只覆盖了单帧隔离场景，完全没有覆盖多帧合并/尾随字节。`tests/test_frame.cpp:55-57` 反而断言 `UnexpectedTrailingBytes` 时 `consumed == 11`，证明 API 已给出正确前缀长度，只是调用方没用。

---

## 三、P1（应修复）

### P1-1　命令表中 0x0013–0x0016 无出处，且与 mibar 常量顺序/项目自身配置冲突

`core/include/opensoundctl/gaia_commands.hpp:35-38` 定义：

```cpp
SET_USER_EQ_CONTROL      = 0x0013
GET_USER_EQ_CONTROL      = 0x0014
SET_USER_EQ_CONTROL_GROUP= 0x0015
GET_USER_EQ_CONTROL_GROUP= 0x0016
```

问题：

- `/home/wwek/orca/material/mibar_strings.txt:759-770` 中 `COMMAND_SET_BASS_BOOST_CONTROL` / `COMMAND_GET_BASS_BOOST_CONTROL` / `COMMAND_SET_3D_ENHANCEMENT_CONTROL` / `COMMAND_GET_3D_ENHANCEMENT_CONTROL` 紧邻 `COMMAND_SET_EQ_CONTROL/GET_EQ_CONTROL` 之后；用户 EQ 相关只有 `COMMAND_SET_USER_EQ_CONTROL`、`COMMAND_GET_USER_EQ_CONTROL`、`COMMAND_GET_USER_EQ_CONTROL_GROUP`，**根本没有 `SET_USER_EQ_CONTROL_GROUP` 常量**。
- 项目自身的 `profiles/xiaomi_soundbar_2014.json:33-34` 把用户 EQ 映射到 `538/539`（`0x21A/0x21B`），与 mibar 中 `UserEQ0x21A` 类名一致；也就是说 0x0013–0x0016 与实际数据路径不一致。
- `docs/protocol_notes.md:44-46,60` 只笼统称“数值来自社区线索、未真机验证”，没有为这四个数值给出任何 CSR 规范条目或 mibar 字符串依据。

这些常量目前**仅被 `tests/test_commands.cpp` 使用**，运行时能力层全部走 profile JSON，因此暂无设备侧功能损害；但任务要求“表内每个 ID 有出处”，这四项不满足。建议删除无法溯源的常量，或补上明确出处并把数值改为 0x21A/0x21B 体系。

另：`VENDOR_SPECIFIC = 0xFF01`、`GAIA_COMMAND_INVALID = 0xFFFF` 在 mibar dump 中也没有对应常量名，`VENDOR_CSR = 0xFF00` 只有名字没有数值出处（`protocol_notes.md:10` 仅提及常量名）。同类轻微溯源问题。

### P1-2　默认参数下没有重试，与“超时重试”声明不符

`core/include/opensoundctl/gaia_client.hpp:32` 声明 `unsigned retries = 1`，`core/src/gaia_client.cpp:24` 用 `attempts = retries == 0 ? 1 : retries`。因此 `retries` 实际语义是“**尝试次数（下限 1）**”而不是“重试次数”：默认 1 次尝试 = 0 次重试。所有生产调用点（`capabilities.hpp`、`session.cpp`、`jni_bridge.cpp:376`）都用默认值，即**实际运行中没有重试**。

`tests/test_session_mock.cpp:89-94` 显式传 `retries=2` 并断言 `written.size()==2`，只证明“传 2 就写 2 次”，不能证明默认有重试；独立复现确认默认只写 1 次。自验收报告“超时重试”的表述夸大了默认行为。若保持语义，应把参数改名为 `attempts` 并把默认值设为 2；若保持“retries”语义，应改为 `attempts = retries + 1`。

---

## 四、P2（建议改进）

1. **分段能力是死代码，文档过度描述**。`segment_payload()` / `PayloadAssembler`（`gaia_frame.cpp:115-144`）只被 `test_frame.cpp:84-101` 使用，`GaiaClient` 完全不处理 `FLAG_MORE`。`protocol_notes.md:39` 声称“重组结果在最终帧返回”，实际运行时分段响应会被当作普通短帧。`PayloadAssembler::add()` 对累计长度无上限，若将来接入不可信流可导致内存增长；`reset()` 也未在连接重置时调用。
2. **`parse_frame` 的错误路径也写 `consumed`**。`gaia_frame.cpp:80-82` 在长度校验前就写入 `consumed = total`；`Truncated` 时该值大于 `data.size()`。当前客户端在 `Truncated` 分支直接 break，未误用；但这是危险的 API 契约，应仅在成功/尾随字节时填写。
3. **协议表述与外部事实的可核实性**。实现与 `docs/protocol_notes.md` **完全自洽**：golden `10 40 00 02 01 02 00 11 05 01 6C` 校验和 0x6C 已手工与代码核对，版本 `0x10`、flags `0x00/0x80/0x40/0x01`、大端长度/序号/命令、纯累加和无取反、payload≤254、`Truncated`/`UnexpectedTrailingBytes`/`BadChecksum` 分类均一致。但 mibar dump 中存在 `SOF`、`OFFS_SOF`、`OFFS_VENDOR_ID(_H/_L)`、`PROTOCOL_VERSION`、`DEFAULT_FLAGS`，且任务描述中的“version=0x01 / checksum 取反”与文档不同。文档把它称为“公开 CSR GAIA 语义”缺乏引用支撑；好在文档与代码都声明“未真机验证”，不构成自洽缺陷，建议措辞改为“本项目自定义实现，待设备实测校准”。
4. **“0 warning”口径不统一**。`scripts/ci.sh:17` 只检查 C++ 日志；Kotlin 的弃用警告不进门禁。`MainActivity.kt:65-74` 应改用 `ActivityResultLauncher` 注册权限回调，或在 README/自验收中明确“0 warning 仅指 C++”。
5. **JNI 每次能力调用都重连**。`jni_bridge.cpp:183-197` 的 `guarded()` 对每个 JNI 入口先调用 `session->connect()`。虽然 `connect()` 在 Ready 时幂等，但这意味着任何状态异常都会在普通读操作中触发 `transport.open()`（Android 侧是阻塞的 `BluetoothSocket.connect()`），与 `protocol_notes.md:71`“只有 Ready 接受能力调用”的模型不一致；应在入口处检查状态而不是重连。
6. **Kotlin 读线程句柄可见性**。`SppTransport.kt:31-32,102-118` 的 `nativeHandle` / `reading` 是普通字段，由 UI 线程写、IO 读线程读，无 `@Volatile`；`dispose()` 后读循环可能多跑一段。native 侧 `pushData` 用 `g_live_handles` 校验，所以不是 UAF，只是生命周期竞态。建议 `@Volatile` 或 `AtomicLong`。
7. **JSON 解析器基本安全但非严格**。`core/src/json.cpp` 为手写解析；递归深度在 `:149-153` 限制为 32，`parse_hex4`、字符串与控制字符、数值结束符都有边界检查，未发现越界或栈溢出路径。`\uD83D\uDE00` 会被编码成两个孤立代理项的非法 UTF-8（无内存安全问题），`1.` 这类非标准 JSON 数字被 `strtod` 接受；若 profile 文件来自外部，建议补严格校验。

---

## 五、正面结论

- 帧实现与 `docs/protocol_notes.md` 自洽，golden 向量、坏校验、截断、尾随、超长、非法版本、分段切块均有单测覆盖（`tests/test_frame.cpp`）。
- 内存/异常安全总体良好：无裸 new/delete 泄漏路径，JNI 全局引用在析构中释放，`g_handles_mutex` 与 transport mutex 无 inverted lock，`Json::Value` 与容器访问均有边界检查。
- GPL-3.0：`LICENSE` 为 GPL-3.0 全文，所有源文件含 `SPDX-License-Identifier: GPL-3.0-or-later`；对照 mibar dump 的字符串常量扫描，**源码中没有小米 jar 的代码或类名痕迹**（仅 `docs/protocol_notes.md` 中以事实性说明出现 `UserEQ0x21A`、`TraceInfo0x816` 常量名，属于允许范围）。
- CI 可重复性：干净 build 目录下 `./scripts/ci.sh` 退出 0；`audit.sh` 注入负例能被检出。
- Android `assembleDebug` 四个 ABI 全部成功；JNI 桥的空指针、全局引用、异常检查路径基本完整。

---

## 六、最终结论

**NEEDS-FIX**。修复门槛为 P0 清单：

- **P0-1**：修复 `GaiaClient::request` 对 `UnexpectedTrailingBytes` 的处理，使用 `parse_frame` 返回的 `consumed` 消费合法帧前缀；仅在真正的非法帧上做逐字节重同步；补充“单次 read 含两帧”“合法帧+尾随字节”的 MockTransport 测试。

P1 项（命令 ID 溯源、默认重试语义）建议在同一次修复中一并处理。审查者未修改任何 P0 相关文件。

---

## v1.1 复审结论

- 复审对象：commit `e78e019`（fix(reviewer-findings)），复审日期：2026-12-21。
- 复审方式：只读复审。验证全部在干净副本 `/tmp/opencode/v11-recheck`（`git archive e78e019` 展开，**无任何 build/.cxx/.gradle 缓存与 local.properties**）中执行；另用 `/tmp/opencode/verify_v11.cpp`、`verify_defer.cpp` 直接编译副本 core 源码做独立复现。本仓库除本节追加外未改动（`git status --short` 为空）。
- 结论：**LGTM（可发布）**。P0 剩余 = 0，P1 剩余 = 0。P2 已知项 4 个（见 `docs/compatibility.md`）+ 复审新增非阻塞观察 1 项（见下）。

### 1　P0-1 复核：已修复

- **`parse_frame` consumed 契约**（`core/src/gaia_frame.cpp:60-105`）：`consumed` 在入口清 0，仅在完整帧通过版本/长度/校验全部检查后写入 `total`（`:96-98`）；`Ok` 与 `UnexpectedTrailingBytes` 均代表"已成功解析一帧"，`Truncated`/`InvalidVersion`/`LengthMismatch`/`BadChecksum` 全部保持 0。P2-2 一并消除。
- **读循环语义**（`core/src/gaia_client.cpp:33-118`）：`buffer_` 跨 read 持久，逐帧解析——每成功一帧只消费 `consumed` 字节、余量留缓冲继续（`:73-74`）；`Truncated` 等待下一次 read（`:54-56`）；仅 `BadChecksum`/`InvalidVersion`/`LengthMismatch`（及 `PayloadTooLarge`）逐字节重同步，且重同步时清空未完成分段（`:57-68`）。逐字节重同步合理：while 循环每次迭代要么消费 ≥1 字节要么 break，重同步单调前进，不会死循环；`Truncated` 声明长度 ≤254 上限保证缓冲有界（每帧至多 263 字节必然补齐或报错），不会丢后续合法帧（用例 D/E 实测确认）。
- **4 个新增 MockTransport 测试均为真回归测试**（对照 c2b7dfa 旧实现逐一推演 + 实测）：①两帧粘连"事件+匹配响应"（`test_session_mock.cpp:111-121`）——旧代码对首帧返回 `UnexpectedTrailingBytes` 走逐字节销毁，事件丢失（审查实测 ok=1/events=0），旧代码必失败、新代码通过；②"合法帧+1 字节尾随"（`:123-130`）——旧代码 ok=0 整帧丢失，新代码通过；③分段响应粘连重组（`:132-145`）——旧代码无重组会把首个 FLAG_MORE 分段当完整响应（payload 只有 {0xAA,0xBB}），断言 {0xAA,0xBB,0xCC} 在旧代码必失败；④默认参数"首超次成"（`:147-162`）——旧默认 retries=1 只写 1 次且超时，断言 written==2 且成功在旧代码必失败。
- **独立复现**（verify_v11，8 场景全部通过）：`[响应][事件]`、`[事件][响应]`、`[合法帧+杂讯]`、`[坏校验帧][合法响应]`、跨两次 read 的半帧、FLAG_MORE 两帧粘连、默认 attempts 首超次成、`attempts=1` 恰好一次发送即超时。
- **复审新增观察（非阻塞）**：`[匹配响应][事件帧]` 粘连时，响应匹配成功即返回，尾随事件帧留缓冲、延迟到**下一次 `request()`** 才派发（verify_defer 实测：request1 返回时 events=0，request2 时 events=1 且序保持）。字节不丢失、FIFO 保序，与"仅 request() 期间读/解析"的同步架构一致（旧架构下无请求时的非请求字节本来就无人读取），不构成数据丢失缺陷；建议真机化阶段考虑"匹配成功后先冲刷缓冲中剩余完整帧再返回"或在文档写明该时序。

### 2　P1-1 复核：已修复

- `SET/GET_USER_EQ_CONTROL(_GROUP)`（0x0013–0x0016）、`VENDOR_SPECIFIC`（0xFF01）、`GAIA_COMMAND_INVALID`（0xFFFF）已删除，全仓库无残留引用（仅文档事实性说明）。
- 与 `/home/wwek/orca/material/mibar_strings.txt` 对照核实：`COMMAND_SET/GET_EQ_CONTROL` 之后紧邻的是 bass boost / 3D enhancement / switch EQ（:761-765），用户 EQ 三个符号（:768-770）中 `COMMAND_GET_USER_EQ_CONTROL_GROUP` 仅有名无数值；`gaia_commands.hpp:53-54` 的删除注释与事实一致。
- 用户 EQ 数据路径为 profile `user_eq_get/set = 538/539`（0x21A/0x21B，`profiles/xiaomi_soundbar_2014.json:33-34`），与 `UserEQ0x21A` 类名一致，无冲突。
- 全部 23 个常量均带来源类别注释（CSR 公开规范 / 参考 jar 字符串名 / 待真机验证数值），并与 profile 覆写值对照。唯一保留意见：`VENDOR_CSR = 0xFF00` 标注 `[CSR 公开规范]`，其数值离线无法独立核实；但该常量仅用于 `test_commands.cpp` 断言、不进运行时数据路径，且注释本身如实写明"jar 字符串只有常量名无数值"——维持非阻塞。

### 3　P1-2 复核：已修复

- 第 5 参数改名 `attempts`，语义 = 总发送次数（下限 1，`:26`），默认 2（`gaia_client.hpp:40-43`）；头文件注释与 `docs/protocol_notes.md:49` 表述一致。生产调用点全部使用默认值，即运行时实际为"首次 + 1 次超时重试"。
- 新测试为真重试路径：read hook 首次返回 Timeout 直至第 2 次 write，默认参数（4 参调用）下断言 `written.size()==2` 且成功、payload 正确；独立复现另验证 `attempts=1` 恰好一次发送、超时返回 `StatusCode::Timeout`。

### 4　P2 抽查（修的 3 项）：均确认

- **P2-1**：`GaiaClient` 以成员 `assembler_` 接入运行时，FLAG_MORE 重组后才做命令/序号匹配；累计上限 `pending_bytes() + payload > 4096` 时丢弃并报 ProtocolError（`gaia_client.cpp:83-91`）；`reset_stream()` 同时清缓冲与分段状态，且在 `Session::connect()`/`close()` 均被调用（`session.cpp:68,80`）。
- **P2-2**：`parse_frame` 错误路径不再写 `consumed`；`test_frame.cpp` 补充断言尾随字节场景 `consumed == 11` 且 frame 内容有效。
- **P2-4**：`MainActivity.kt:46-49` 改用 `registerForActivityResult(ActivityResultContracts.RequestPermission())`，弃用覆写已删；本次干净重编译 Kotlin 0 警告（见下）。

### 5　复跑验证（干净构建目录）

`git archive e78e019` 展开至 `/tmp/opencode/v11-recheck`（零缓存），`JAVA_HOME=/usr/lib/jvm/java-17-openjdk-amd64` 执行 `./scripts/ci.sh`，退出码 0，`ALL CI STEPS PASSED`：

- CMake + 构建：`build: 0 errors, 0 warnings`，cmake/build 日志无任何 warning 行。
- ctest：`100% tests passed, 0 tests failed out of 4`。
- Android `./gradlew assembleDebug`（50 个 task 全量）：`BUILD SUCCESSFUL in 34s`，四个 ABI `buildCMakeDebug` 与 `:app:compileDebugKotlin` 均执行，日志中 `warning`/`w:`/`deprecated` 匹配数为 **0**。
- `AUDIT PASSED`（47 个必需文件、GPL 头、商标措辞、遗留标记；`audit.sh:106` 对 `docs/review-report.md` 的排除仅限该报告引用标记字样作证据，范围合理）。

### 6　最终结论

**LGTM（可发布）**。P0 = 0，P1 = 0；P2 已知项 4 个已如实记入 `docs/compatibility.md`，另加复审新增非阻塞观察 1 项（事件帧延迟派发时序）。真机化/hardening 阶段按已知项表逐项处理即可。
