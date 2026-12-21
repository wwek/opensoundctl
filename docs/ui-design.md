# OpenSoundCtl Android UI 设计说明（v2）

目标：把 Android 端从开发调试工具升级为「商品级音频控制 App」的观感，同时保持 minSdk 26（Android 8.0）与现有 NativeBridge / Session 调用链不变。

## 设计 DNA 与对比对象

参考同类商业音频控制 App 的共性设计语言：**Sonos**（房间/设备卡）、**Bose Music**（设备仪表环与大控件）、**JBL Headphones**（连接状态与 EQ 预设）、**Sony | Sound Connect**（声音增强开关卡）、**Marantz / Denon AVR Remote**（设备详情与输入源分区）、**Edifier Connect**（暗色卡片与单强调色）。本 App 不复制具体视觉资产，只提炼以下六条 DNA：

1. **设备即主角**：首屏主体是设备仪表卡（音量环 + 大号百分比数字 + 设备名 + 绿色连接状态点），而不是日志或状态文本列表；未连接态用品牌感圆形图标 + 大号「连接设备」按钮 + 已配对设备卡片承接。
2. **大控件直调**：音量使用 270° 圆环 + 横贯全宽的粗滑轨（轨道 14dp、拖拽圆点 28dp）；EQ 用扁平 pill 选择器（flat / pop / rock / jazz / classical / bass / custom 七选一，选中态为强调橙填充）+ 五段竖条响应预览；低音炮/安全模式使用 iOS 风格开关卡。
3. **状态可感**：连接中显示转圈与 Connecting 文案；已连接为绿色点 + Connected；断开为中性灰；EQ/安全模式/音量/诊断刷新均有行内 loading 微动效；失败统一走底部 Snackbar（例如无蓝牙适配器时「Unable to scan for devices」），不弹模态框轰炸。
4. **暗色为主**：背景 `#0F1115` + 卡片 `#1A1D23`，全 App 只用单一品牌强调色「能量橙」`#FF7A1A`，辅以中性灰阶和语义状态色（连接绿、错误红）；数字使用等宽数字特性 `tnum`，避免音量变化时布局跳动。
5. **信息分层**：一级信息（音量、EQ、声音增强）留在首屏；二级信息（连接方式、配置文件、输入源、固件/API/模块/RSSI/电池诊断）收进「设备详情」子页，诊断只展示可读字段，不出现 raw 命令名、十六进制或 attempts 等调试文本。
6. **导航克制**：单设备场景不设底部 Tab；顶部左侧品牌/设备名 + 连接状态，右上设置图标进入详情；扫描/配对页从首页「连接设备」进入，返回与系统返回键行为一致。

## Design Tokens

### 色板

| Token | 值 | 用途 |
| --- | --- | --- |
| `Background` | `#0F1115` | 页面背景、系统栏背景 |
| `Card` | `#1A1D23` | 卡片表面（16dp 圆角） |
| `Elevated` | `#232730` | 未选中 pill、Snackbar、次级浮层 |
| `Inset` | `#14171C` | EQ 响应预览内嵌区域 |
| `Outline` | `#2D323D` | 卡片描边、分隔线、未选中边框 |
| `Track` | `#2A2F39` | 滑轨/圆环未填充段、关闭态开关轨道 |
| `TextPrimary` | `#F5F7FA` | 标题与大数字 |
| `TextSecondary` | `#A4ABB8` | 副标题、输入源标签、开关说明 |
| `TextTertiary` | `#737B8A` | 分组标题、占位提示 |
| `Accent` | `#FF7A1A` | 唯一品牌强调色：主按钮、选中 pill、圆环进度、开关开启、活跃图形 |
| `AccentSoft` | `#29FF7A1A` | 强调色 16% 透明底：图标徽章、强调描边 |
| `OnAccent` | `#1A1208` | 强调橙上的深色文字/图标（高对比度） |
| `Success` | `#35D07F` | 已连接状态点与文字（语义色） |
| `Error` | `#FF5C5C` | 断开按钮与错误语义（语义色） |

### 字号与字重

| Token | 规格 | 用途 |
| --- | --- | --- |
| `displayLarge` | 64sp / Bold / `tnum` / 字距 -2sp | 音量百分比大数字 |
| `headlineMedium` | 24sp / SemiBold | 未连接欢迎标题、详情大标题 |
| `titleLarge` | 20sp / SemiBold | 顶部设备名、页面标题 |
| `titleMedium` | 16sp / Medium | 卡片标题、设备名、列表主文案 |
| `bodyMedium` | 14sp / Normal | 说明文字、信息行 |
| `bodySmall` | 12sp / Normal | 辅助说明、状态副文案 |
| `labelLarge` | 14sp / SemiBold | 按钮、EQ pill |
| `labelMedium` | 12sp / Medium / 字距 0.6sp | 分组标题、音量标签 |
| `labelSmall` | 11sp / Medium | EQ 预览标签 |

字体使用系统默认 Roboto（不引入自定义字体或新依赖）；占位/调试文本不显示在正式 UI。

### 圆角与间距

| Token | 规格 | 用途 |
| --- | --- | --- |
| Card | 16dp | 所有信息卡、设备行、开关卡 |
| Button | 16–18dp | 主按钮、扫描按钮、断开按钮 |
| Pill | 50%（胶囊） | EQ 选择器 |
| Badge | 图标尺寸 × 0.32（约 14–16dp） | 卡片左侧图标容器 |
| Inset | 12dp | EQ 响应预览、Snackbar |
| Page padding | 20dp 左右、32dp 底部 | 页面统一边距 |
| Card padding | 14–18dp | 卡片内边距 |

## 页面结构

1. **Home / 设备页**
   - 未连接：圆形设备主视觉、标题/副文案、全宽「Connect device」主按钮（连接中显示 spinner）、已配对设备列表（空态卡片 / 设备行），DEBUG 构建底部提供「Demo mode」开关用于无设备预览。
   - 已连接：顶部设备名 + 绿点 Connected + 设置入口；音量仪表卡（圆环 + 百分比 + 粗滑轨 + 保存 loading）；EQ 卡（七选一 pill 两行排布全部可见 + 五段响应预览）；声音增强区（低音炮只读状态开关卡 + 安全模式可操作开关卡 + 保存 loading）。
2. **Scan / 配对页**
   - 扫描入口按钮（主强调色）；扫描中显示雷达脉冲动画卡 + 「Searching for devices…」+ 停止按钮；附近设备列表；已配对设备列表；DEBUG 构建保留 Demo mode 开关。
3. **Detail / 设备详情页**
   - 设备头卡（设备名、Connected 状态、连接方式、友好配置文件名称）；输入源卡；诊断卡（仅显示设备返回的固件版本、API 版本、模块 ID、信号强度、电量，缺省字段不渲染）；刷新诊断行内 loading；错误色断开连接按钮。未连接时显示空态说明。
4. **导航**
   - 不使用底部 Tab；`Home → Detail` 通过右上设置图标；`Home → Scan` 通过「Connect device」；系统返回键与顶部返回键统一回到 Home。所有协议操作仍通过现有 `DeviceRepository` → `NativeBridge` / `SppTransport` 调用链，不修改 JNI 签名与 `core/`。

## 状态与反馈

- **连接状态**：`Connected` 绿点、`Connecting…` 行内 spinner、断开灰点；连接按钮/设备行动画中禁用重复点击。
- **命令反馈**：EQ pill 待发送时显示小 spinner 与强调描边，安全模式保存时显示 spinner，音量保存时在 Volume 标签旁显示小 spinner。
- **错误反馈**：所有错误映射为 `strings.xml` 的友好文案，由底部 Snackbar 呈现；触发后自动清除，不打断当前页面。
- **本地化**：所有可见文案位于 `res/values/strings.xml`（默认英文）与 `res/values-zh-rCN/strings.xml`（简体中文）。
- **兼容性**：保持 Compose 1.5.4 / Material3 1.1.2 / AGP 8.1.4 / Gradle 8.4，无新增依赖；minSdk 26，未请求新权限；未使用 API 27+ 专有接口。DEBUG 演示数据仅在可调试构建中可见。

## 截图（docs/screenshots/ui-v2/）

| 文件 | 内容 |
| --- | --- |
| `home-disconnected.png` | 未连接首页：设备主视觉 + Connect device + 已配对设备空态 |
| `home-connected.png` | 已连接首页：音量环 + 七选一 EQ pill + 声音增强开关卡 |
| `eq-pill-selected.png` | EQ 切换到 Bass 后的选中态与五段响应预览 |
| `detail-settings.png` | 设备详情页：连接信息、输入源、可读诊断字段、断开入口 |
| `scanning.png` | 扫描中：雷达脉冲动画 + 停止扫描 + 附近/已配对列表 |
| `snackbar-error.png` | 无蓝牙适配器时的 Snackbar 错误态 |
| `api26-home.png` / `api26-home-connected.png` | Android 8.0（API 26）冷启动与界面渲染验证 |

## 验证记录

- `./gradlew assembleDebug`：BUILD SUCCESSFUL，0 Kotlin 警告。
- Android 14（API 34，AVD `osctl`）安装启动、Demo 预览、EQ 切换、详情、扫描动画、Snackbar 错误路径全部正常；`logcat` 无 `FATAL EXCEPTION` / `AndroidRuntime` 崩溃，crash buffer 为空。
- Android 8.0（API 26，AVD `osctl26`，`system-images;android-26;google_apis;x86_64`）：冷启动 `TotalTime 2078ms`，未连接与已连接 Demo 界面均正常渲染，无崩溃、无权限弹窗阻塞。
