# iOS 截图（iPhone 17 模拟器，深色外观）

由 `scripts/ios-simulator-screenshots.sh` 在 macOS + Xcode 上生成：

- `connect.png`：连接页（桥 IP/端口输入 + 连接按钮 + 状态）
- `dashboard.png`：已连接仪表盘（音量环 + 滑杆 + EQ pills + 增强开关）
- `eq-bass.png`：EQ 选择 Bass 后的选中态与五段响应预览
- `detail.png`：设备详情页（连接方式、Profile、输入源、诊断字段、断开）
- `connect-error.png`：不可达桥地址的错误 Snackbar（`-OSCHost 127.0.0.1 -OSCPort 1 --auto-connect`）

当前仓库提交节点为 Linux 主机，没有 Xcode / iOS 模拟器，以上 PNG 需在 macOS 上执行脚本后补齐。
