# 协议笔记：GAIA 帧与命令表

本文记录 OpenSoundCtl 使用的协议事实与 clean-room 设计选择。实现只依据公开的 GAIA 常量名/语义和社区协议适配得到的
事实性线索，未复制任何闭源实现的源码。

## 已核实的事实依据

- 传输为蓝牙经典 SPP（RFCOMM），服务 UUID `00001101-0000-1000-8000-00805F9B34FB`。
- GAIA 服务 UUID `00001107-D102-11E1-9B23-00025B00A5A5`。
- 参考实现中 `PACKET_HEADER_SIZE = 8`、`MAX_PACKET_PAYLOAD = 254`，存在 `FLAG_CHECK`、`OFFS_COMMAND_ID_H/L`、`VENDOR_CSR` 等常量名。
- 参考 jar 中没有 `BluetoothGatt` 调用，因此本期不走 BLE GATT 路线。
- 应用层观察到音量 1–31 步进（getVolume/changeVolume）、低音炮连接状态、安全模式（防蓝牙扫描）、
  用户 EQ 载荷 `UserEQ0x21A`、状态跟踪 `TraceInfo0x816`（A2DP/AVRCP/低音炮/声源）。

## 帧布局（本项目实现）

| 偏移 | 长度 | 含义 |
| --- | --- | --- |
| 0 | 1 | 版本字节：高 4 位 = 协议版本 1，低 4 位保留为 0（`0x10`） |
| 1 | 1 | 标志位：`0x00` 命令、`0x80` 响应/事件；`0x40` 表示附带校验和；`0x01` 表示后续还有分段 |
| 2–3 | 2 | payload 长度（大端，0–254） |
| 4–5 | 2 | 序号（大端，请求与响应匹配；响应也可回 0） |
| 6–7 | 2 | 命令 ID（大端，即 `OFFS_COMMAND_ID_H/L`） |
| 8.. | n | payload |
| 末字节 | 1 | 累加和校验（仅 FLAG_CHECK 置位时存在），对前面所有字节按 8 位回绕求和 |

Golden 样例（写入 `SET_EQ_CONTROL` 风格命令，payload `{0x05, 0x01}`，序号 `0x0102`）：

```text
10 40 00 02 01 02 00 11 05 01 6C
```

校验和 = `0x10+0x40+0x00+0x02+0x01+0x02+0x00+0x11+0x05+0x01 = 0x6C`。

解析规则：

- 头长固定 8，payload 超过 254 直接拒绝；声明长度与缓冲区不符时返回 `Truncated` 或 `UnexpectedTrailingBytes`。
- 版本号不匹配直接拒绝；校验和不匹配返回 `BadChecksum`，调用方不应把该帧交给能力层。
- 分段 payload 由 `segment_payload()` 切块，`PayloadAssembler` 依据 FLAG_MORE 重组；重组结果在最终帧返回。
- `GaiaClient` 收到非目标命令帧时调用事件回调；目标命令的响应还需序号匹配（或序号为 0）。

## 命令族

`core/include/opensoundctl/gaia_commands.hpp` 列出标准 GAIA 命令 ID：API 版本、模块 ID、应用版本、
RAW/LED/TONE、默认音量、恢复出厂、改音量、设备复位、关机、设备名、EQ/用户 EQ（含分组）、低音增强、
3D 增强、EQ 切换、RSSI、电池等。DFU 系列命令存在但**本项目不实现**。

应用层私有能力通过 `profiles/*.json` 的 `commands` 覆写表映射到同一能力接口，例如：

| 语义键 | 用途 |
| --- | --- |
| `volume_get` / `volume_set` / `volume_change` | 绝对音量读取/设置与步进 |
| `eq_get` / `eq_set` / `eq_switch` | EQ 风格读写与切换 |
| `user_eq_get` / `user_eq_set` | `UserEQ0x21A` 一带用户 EQ 数据 |
| `bass_boost_*` / `enhancement_3d_*` | 开关型音效 |
| `trace_get` | `TraceInfo0x816` 一带状态跟踪 |
| `subwoofer_get` / `safety_get` / `safety_set` | 低音炮连接状态、安全模式 |
| `api_version_get` / `module_id_get` / `application_version_get` / `rssi_get` / `battery_get` | 诊断 |

数值来自社区线索，未真机验证前不应视为设备实测值；真机设备实测后只改 JSON，不改核心算法。

## Session 状态机

```text
         connect() 成功
Disconnected ──────────────> Connecting ──> Ready
     ^                            │
     └──── close() ───────────────┴──> Failed（open 失败时）
```

- 只有 `Ready` 状态接受能力调用；其他状态返回 `NotConnected`。
- `connect()` 在已 Ready 时是幂等操作；`close()` 清空解析缓冲并回到 Disconnected。
- 单个命令失败不会自动把状态改成 Failed，因为设备可能只是不支持该命令；传输层错误才会导致连接错误。

## 异常与内存安全

- 所有外部输入都经过长度检查；容器访问使用 `at`/迭代器界限或显式 size 检查。
- JSON 解析器为自写轻量实现，限制嵌套深度，拒绝非法转义和非法数值；不引入第三方依赖。
- JNI 边界检查空指针、异常与全局引用释放；Kotlin 读线程只调用 `pushData`，不直接访问 Session。
