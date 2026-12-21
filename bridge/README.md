# TCP ↔ SPP 参考桥（bridge）

iOS 没有公开的经典蓝牙 SPP/RFCOMM API，因此 iOS App 通过一个局域网 TCP 桥间接控制音响：
桥的一端用**经典蓝牙 SPP** 连接音响，另一端在局域网上监听 TCP，把 GAIA 字节流双向透传。

本目录提供一个仅依赖 Python 标准库的参考实现 [`spp_tcp_bridge.py`](spp_tcp_bridge.py)。

## 传输帧格式（桥协议 v1）

TCP 是字节流，桥与 App 都使用同一套长度前缀帧来保留消息边界；**帧内 payload 对桥完全不透明**，原样转交给 SPP：

```text
+----------------------+-------------------------------+
| u32 length (大端)     | payload bytes (length 字节)    |
+----------------------+-------------------------------+
```

- 单帧 payload 上限：`4096` 字节（与 iOS 端 `BridgeTcpTransport.maxFrameBytes` 一致）。
  收到长度超过上限的帧，桥直接关闭该 TCP 连接。
- 心跳：`length = 0` 的空帧。双方在空闲时（默认 10 秒）各发一次，接收方静默丢弃，不进入 GAIA 字节流。
- GAIA 帧本身（`[version][flags][len][seq][cmd][payload][checksum]`）在 payload 里原样透传；
  一次 TCP 帧可以包含多帧粘连的 GAIA 数据，也可以只包含半帧，由 `core/` 的 `GaiaClient` 自行拼帧与重同步。
- 桥按客户端到 SPP 的顺序**串行**转发多条命令（同一连接内逐帧写入 SPP），不会并发交错。
- 同一时间只服务一个 TCP 客户端；已有客户端时新连接会被立即关闭。
- 连接关闭（TCP 或 SPP 任一侧断开）后桥进程会记录原因并退出，非 0 表示 SPP 链路异常。

## 运行

### 1. Linux / 树莓派 / Android Termux（本机有 AF_BLUETOOTH/RFCOMM）

```sh
python3 bridge/spp_tcp_bridge.py \
  --listen-host 0.0.0.0 --listen-port 8765 \
  --spp-address AA:BB:CC:DD:EE:FF --spp-channel 1
```

### 2. 已用系统工具绑定 RFCOMM 的主机（如 `/dev/rfcomm0`）

```sh
sudo rfcomm bind 0 AA:BB:CC:DD:EE:FF 1
python3 bridge/spp_tcp_bridge.py --listen-port 8765 --spp-device /dev/rfcomm0
```

### 3. Android App 作为桥端

Android 版 OpenSoundCtl 已经通过 `SppTransport` 建立 SPP 连接；若需让 Android 手机充当桥，
可在 Termux 中以 `--spp-device` 指向已绑定的 TTY，或把本脚本的帧编解码与转发逻辑移植到 Android App
（协议保持不变）。

### 4. 无硬件冒烟（回环）

```sh
python3 bridge/spp_tcp_bridge.py --listen-host 127.0.0.1 --listen-port 8765 --spp-echo
```

`--spp-echo` 只把写入的字节回送，用于验证 TCP 分帧与 iOS 连接；不会产生 GAIA 响应，因此控制命令会超时。

## 参数

| 参数 | 默认值 | 说明 |
| --- | --- | --- |
| `--listen-host` | `0.0.0.0` | TCP 监听地址；只允许局域网访问时请绑定内网地址 |
| `--listen-port` | `8765` | TCP 监听端口（iOS 端默认 8765） |
| `--spp-address` | — | 音响蓝牙 MAC 地址（使用 RFCOMM socket） |
| `--spp-channel` | `1` | RFCOMM channel |
| `--spp-device` | — | 已绑定的 RFCOMM/串口设备路径，如 `/dev/rfcomm0` |
| `--spp-echo` | 关 | 本地回环冒烟模式 |
| `--heartbeat` | `10.0` | 空闲多少秒后发送空帧心跳，`0` 关闭 |
| `--max-frame` | `4096` | 接受的单帧最大 payload 字节数 |
| `--verbose` | 关 | 兼容参数；运行日志固定输出到 stderr |

`--spp-address`、`--spp-device`、`--spp-echo` 必须三选一。

## iOS 端对应实现

- `ios/OpenSoundCtl/OpenSoundCtl/BridgeTcpTransport.swift`：`Network.framework` `NWConnection`
  连接桥地址，按 `[u32 len][bytes]` 解帧后通过 `OSCTransport` 协议把字节流交给 `CoreBridge`，
  再由 C++20 `core/` 的 `GaiaClient` 解析 GAIA。
- 连接超时 5 秒；失败时按错误类别给用户友好提示（地址无效 / 超时 / 无法到达 / 对端关闭 / 帧格式错误）。
- App 只声明本地网络用途说明（`NSLocalNetworkUsageDescription`），不访问互联网。

## 测试

```sh
python3 bridge/test_bridge.py -v
```

覆盖帧编解码、逐字节分片重组、多帧粘连、空帧心跳、超长帧拒绝，以及 TCP↔SPP 双向转发、
多命令串行顺序、服务端心跳与超长帧只断开当前客户端。
