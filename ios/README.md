# iOS 路线说明（占位）

Apple 的 iOS 公钥 API 不提供 Classic Bluetooth SPP/RFCOMM 通道；External Accessory 框架要求 MFi 认证配件，
本文目标设备不属于该类别。因此本仓库**不实现 iOS 原生 SPP 客户端**。

可选的后续路线（均不在本期范围）：

1. **BLE 验证路线**：先确认目标设备是否广播可用 GATT 服务；若存在，可把 GAIA 帧映射到 BLE 特征读写，并复用 `core/`。
2. **外部桥接路线**：通过 ESP32 等双模模块做 SPP↔BLE 桥，手机与桥接器通信，桥接器再与音响建立 SPP。
3. **不路线**：私有 API、越狱、企业证书分发。

在路线确定前，本目录只保留说明文件；不添加 iOS target，也不在 CI 中构建 iOS。
