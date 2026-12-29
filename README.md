# WinMonitor

**简体中文** | [繁體中文](docs/README.zh-TW.md) | [English](docs/README.en.md) | [日本語](docs/README.ja.md)

[![Release](https://img.shields.io/github/v/release/LingyunStudio/win-monitor?label=Release&color=2456bd)](https://github.com/LingyunStudio/win-monitor/releases/latest)
![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20x64-1f2329)
![Stack](https://img.shields.io/badge/C%2B%2B20-Win32%20%2F%20Direct2D-1f2329)
[![MIT License](https://img.shields.io/badge/license-MIT-2456bd)](LICENSE)

WinMonitor 是一款适用于 Windows 10 / 11 x64 的轻量原生系统监视器。按应用分组查看 CPU、内存、硬盘 I/O 与实时网络连接，深入诊断进程模块/线程/句柄，将常用应用钉选到桌面悬浮窗，或录制一段时间内的资源变化并生成交互式图表报告。

**[下载 WinMonitor.exe](https://github.com/LingyunStudio/win-monitor/releases/latest/download/WinMonitor.exe)** · x64 · 1,008.5 KiB · [v1.7.1 更新日志](https://github.com/LingyunStudio/win-monitor/releases/tag/v1.7.1)

下载后双击即可运行，无需安装。已使用旧版时，可在 **设置 → 常规** 中检查更新。程序采用 C++20、Win32 与 Direct2D / DirectWrite 原生构建，无需单独安装 VC++ 运行库或 .NET。

## v1.7 界面一览

**v1.7.1** 修复了高分辨率屏幕上主窗口和进程详情窗口的文字发虚问题。即使将 Windows 缩放设为 250%，两个窗口也会按实际像素绘制。

v1.7.0 带来了全新左侧可折叠导航栏、Windows 11 风格分核性能视图、实时网络连接监控、进程详情诊断弹窗、自绘 Direct2D 右键菜单与托盘悬停速览卡，并对启动速度、软件体积与内存占用进行了全面优化。

| 进程分组树（浅瓷白） | 进程分组树（午夜深蓝） |
| :---: | :---: |
| ![进程分组树（浅瓷白）](docs/images/main-processes-light.png) | ![进程分组树（午夜深蓝）](docs/images/main-processes-dark.png) |

| Win11 风格分核性能视图（浅色） | 性能视图（午夜深蓝） |
| :---: | :---: |
| ![Win11 风格分核性能视图（浅色）](docs/images/main-performance-light.png) | ![性能视图（午夜深蓝）](docs/images/main-performance-dark.png) |

| 实时网络连接监控 | 进程详情诊断（模块 / 线程 / 句柄 / 网络） |
| :---: | :---: |
| ![实时网络连接监控](docs/images/main-network-light.png) | ![进程详情诊断](docs/images/inspector-modules-light.png) |

## 录制应用资源占用

1. 打开 **录制 → 选择软件**，勾选最多 8 个应用，点击 **完成选择**；也可以用 **导入钉选** 一键加入悬浮窗中已钉选的应用，或在进程页右键菜单选择「立即录制此应用」。
2. 选择采样间隔（0.5、1、2 或 5 秒）与时长，点击 **开始录制**。例如设为 5 分钟、每秒采样一次，复现一次卡顿；录制期间可随时暂停与继续。
3. 点击 **停止并生成** 或等待定时结束。在图表上移动鼠标即可同步对比各应用在同一时刻的 CPU、内存与磁盘 I/O，打开 **系统基线** 可对照整机负载。
4. 开启 **自动保存** 后，录制结束时会自动生成交互式 HTML 报告与 PNG 图表，也可随时导出 CSV。报告默认保存在 `%USERPROFILE%\Documents\WinMonitor Reports`。

**历史记录** 保留本次运行中最近 12 次完成的录制；需要长期留存时，请在退出前保存报告。

![录制页示例，使用演示数据](docs/images/recorder-light.png)

## 核心特性

### 1. 现代化任务管理器与 4 层智能进程分组
- **4 层智能归因与分组**：自动按 UWP/MSIX `PackageFamilyName`、进程树父子关系、宿主隔离（`svchost.exe` / `dllhost.exe` / `conhost.exe` / `RuntimeBroker.exe` / `msedgewebview2.exe`）与同路径可执行文件聚合，清晰标注子进程角色（`主进程` / `GPU 进程` / `呈现器` / `实用工具` / `服务` / `COM 宿主`）及 WebView2 宿主归属。
- **分组视图 / 平铺详情 & 自由调节列宽**：支持按 CPU、内存、硬盘 I/O、PID、线程数、句柄数、提交内存排序；支持在窗口及全屏模式下自由拖动任意表头分隔线调整列宽（双击分隔线或右键表头一键重置），侧边栏亦支持拖拽宽度与折叠为极简图标栏。
- **进程详情诊断窗口**：选中进程点击「详情」或右键打开，可按需查看已加载模块（DLL 基址/大小/路径）、实时线程（TID、单线程 CPU%、优先级与状态）、内核句柄与该进程的网络连接，关闭后立即释放诊断缓存。
- **完整进程控制与自绘主题菜单**：全新 Direct2D 主题化右键菜单，支持设置优先级、开关 Windows 11 **效率模式 (EcoQoS)**、挂起/恢复进程、打开文件位置、文件属性、`Ctrl+N` 运行新任务，并内置系统关键进程防误杀保护。

### 2. Win11 风格性能视图、实时网络连接与按需服务管理
- **分核性能视图与多硬件遥测**：左侧设备缩略图导轨实时预览 CPU、内存、多块物理硬盘、网卡与 GPU 曲线；支持 CPU 逻辑处理器分核网格与总体利用率切换、内存组成与内核池明细、分盘读写与响应时间，以及基于 `D3DKMTQueryStatistics` 的零额外常驻内存 GPU/显存监控。
- **5 选 4 顶部指标自由配置**：在 **设置 → 监控与表格** 中可从 **处理器 CPU / 物理内存 / 硬盘吞吐 / 实时网速 / 显卡 GPU** 5 项指标任选 4 项展示，点击指标卡即可快捷按该资源排序。
- **实时网络连接页**：查看全部 TCP / TCPv6 / UDP / UDPv6 活动连接与监听端口，支持按状态与协议（`全部` / `已建立` / `监听中` / `TCP` / `UDP`）筛选及关键词搜索，支持一键定位到对应进程或复制端点地址。
- **按需加载服务与启动项**：仅在切换到 **服务** / **启动项** 标签时动态查询，离开后自动释放内存；支持服务启停/重启与开机启动项一键启用/禁用。

### 3. 桌面悬浮窗、钉选监控与托盘悬停预览

| 标准卡片 | 紧凑横条 | 精简卡片 | 托盘悬停速览卡 |
| :---: | :---: | :---: | :---: |
| ![标准卡片](docs/images/overlay-dark-glass.png) | ![紧凑横条](docs/images/overlay-compact-bar.png) | ![精简卡片](docs/images/overlay-mini-clean.png) | ![托盘悬停速览卡](docs/images/tray-popup-light.png) |

- **每像素 Alpha 预乘渲染 & 多种样式布局**：通过 `UpdateLayeredWindow` 实现通透桌面悬浮窗，提供 **深色透明（默认）**、**极暗通透**、**跟随主题**、**浅色透明** 4 种样式与 **标准卡片**、**紧凑横条**、**精简卡片** 3 种布局，支持不透明度（`35%–100%`）、宽度（`70%–140%`，或直接拖拽左右边缘）、圆角与字体缩放调节。
- **钉选监控、多屏全屏自动隐藏 & 贴边锚定**：点击进程左侧图钉图标即可将应用组钉选至悬浮窗，实时汇总整棵进程树的 CPU 与内存占用；支持鼠标点击穿透（`Ctrl+Alt+U` 解锁）、多显示器独立全屏隐藏、靠边锚定防偏移以及重启自动恢复开启状态。
- **托盘悬停速览卡**：鼠标悬停在系统托盘图标上时自动弹出主题化 Direct2D 轻卡片，即时查看 CPU、内存与实时上下行网速。

### 4. 原生多语言、极低内存驻留与在线自动更新
- **4 语言即时热切换**：内置 **自动跟随系统 / 简体中文 / 繁體中文 / English / 日本語**，无需重启即可全域切换主界面、悬浮窗、角色标签与右键菜单。
- **静默开机自启 & 托盘 `< 1 MB` 驻留**：支持在 **设置 → 常规** 开启开机自启（静默驻留托盘并恢复上次悬浮窗状态）；关闭窗口默认退入托盘，自动释放 Direct2D 表面、图标缓存与进程元数据，后台静默常驻私有内存 `< 1 MB`。所有配置持久化保存在 `%LOCALAPPDATA%\WinMonitor\settings.ini`。
- **GitHub 在线自动更新**：延迟加载 WinHTTP 客户端（零常驻开销），自动优先使用 Windows 系统代理并支持无感直连回退；内置主题化 Release Notes 对话框展示版本对比与更新日志，具备 HTTPS 域名白名单、x64 PE 完整性校验与原子自替换重启。

---

## 快捷键一览

| 快捷键 | 功能 |
| :--- | :--- |
| `Ctrl + Alt + O` | 显示 / 隐藏桌面悬浮窗（全局热键） |
| `Ctrl + Alt + U` | 解除悬浮窗鼠标点击穿透（全局热键） |
| `Ctrl + F` | 聚焦并全选顶部搜索框 |
| `Ctrl + N` | 打开系统「运行新任务」对话框 |
| `F5` | 立即刷新当前视图数据 |
| `Delete` | 结束当前选中的进程 / 进程组 |
| `Esc` | 清空搜索框或退出设置页面 |

---

## 模块化代码架构

```text
.
├── README.md                             # 简体中文文档
├── docs/                                 # 多语言文档 (繁體中文 / English / 日本語) 与截图
├── CMakeLists.txt
├── build.bat
└── src/
    ├── main.cpp                          # 入口、单实例互斥、--verify 与 --preview
    ├── core/
    │   ├── common.h / common.cpp         # ComPtr、AppSettings INI 持久化、主题色板、格式化
    │   ├── version.h                     # 版本号与 GitHub 仓库元数据
    │   ├── i18n.h / i18n.cpp             # 零堆分配 4 语言国际化引擎与角色本地化
    │   └── updater.h / updater.cpp       # 系统代理优先 + 直连回退的 GitHub 在线自动更新器
    ├── telemetry/
    │   ├── nt_queries.h / _internal.h    # 系统遥测接口与内部 NT/D3DKMT 声明
    │   ├── nt_queries.cpp                # 核心 CPU / 内存 / 进程快照采集
    │   ├── nt_queries_meta.cpp           # 进程静态元数据缓存、命令行角色与 WebView2 归因
    │   ├── nt_queries_devices.cpp        # 多物理硬盘、网卡/TCP/UDP 连接与 D3DKMT GPU/显存
    │   ├── nt_queries_system.cpp         # 服务、启动项、优先级 / EcoQoS / 挂起控制
    │   ├── nt_queries_inspector.cpp      # 按需进程诊断（模块 / 线程 / 句柄 / 进程网络）
    │   ├── resource_recorder.h / .cpp    # 录制会话与统计
    │   ├── resource_recorder_export.cpp  # HTML、PNG 与 CSV 报告导出
    │   └── process_grouper.h / .cpp      # 4 层智能应用分组树、过滤、排序与钉选汇总
    ├── ui/
    │   ├── ui_drawing.h / ui_drawing.cpp # 纯 Direct2D 矢量图标与原生控件原语
    │   ├── icon_cache.h / .cpp           # 有界 PE 图标位图缓存
    │   ├── context_menu.h / .cpp         # 主题化自绘 Direct2D 右键菜单
    │   ├── tray_popup.h / .cpp           # 托盘悬停速览卡与停留检测
    │   ├── overlay/
    │   │   ├── overlay_window.h / _internal.h
    │   │   ├── overlay_window.cpp        # 悬浮窗生命周期、分层 DIB 表面与交互
    │   │   └── overlay_window_render.cpp # 4 种样式配色与 3 种布局渲染
    │   └── main_window/
    │       ├── main_window.h / _internal.h
    │       ├── main_window.cpp           # 生命周期、D2D 管理、列宽拖拽、托盘与采样循环
    │       ├── main_window_views.cpp     # 可折叠侧边栏、顶部四项实时指标、工具栏与状态栏
    │       ├── main_window_process_table.cpp # 虚拟化进程树 / 平铺详情表格
    │       ├── main_window_perf.cpp      # Win11 风格性能视图（分核 CPU / 内存 / 磁盘 / 网卡 / GPU）
    │       ├── main_window_tabs.cpp      # 网络连接、服务、启动项视图
    │       ├── main_window_recorder.cpp  # 应用选择、趋势图与录制历史
    │       ├── main_window_settings.cpp  # Direct2D 设置页与 5 选 4 指标配置
    │       ├── main_window_actions.cpp   # 进程/网络/服务/启动项右键菜单与操作
    │       ├── main_window_search.cpp    # DirectWrite 搜索框命中测试、选区与编辑
    │       ├── main_window_input.cpp     # 窗口消息分发、鼠标/键盘/光标交互
    │       ├── main_window_preview.cpp   # 离线脱敏预览图导出（--preview）
    │       ├── process_inspector_dialog.h / .cpp # 进程详情诊断弹窗
    │       └── release_notes_dialog.h / .cpp     # 主题化更新日志弹窗
    └── resources/
        └── app.ico / app.rc / app.manifest / resource.h
```

---

## 编译与运行

环境要求：Windows 10 / 11 (x64)、CMake 3.20+、MSVC (Visual Studio Build Tools, C++20)。

在 **x64 Native Tools Command Prompt for VS** 中运行以下命令。使用 `build.bat` 时，请先将脚本中的 Visual Studio 和 CMake 路径改为本机安装路径。

```bat
cmake -S . -B build -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

编译产物位于 `build\WinMonitor.exe`（单文件约 1,008.5 KiB，使用 Windows 10/11 系统内置 Universal CRT，无需安装 VC++ 运行库或 .NET，任意 64 位 Win10/11 电脑开箱即用）。

## 许可证

WinMonitor 采用 [MIT 许可证](LICENSE) 发布。

Copyright (c) 2026 LingyunStudio
