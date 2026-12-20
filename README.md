# WinMonitor

**简体中文** | [繁體中文](docs/README.zh-TW.md) | [English](docs/README.en.md) | [日本語](docs/README.ja.md)

[![Release](https://img.shields.io/github/v/release/LingyunStudio/win-monitor?label=Release&color=2456bd)](https://github.com/LingyunStudio/win-monitor/releases/latest)
![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20x64-1f2329)
![Stack](https://img.shields.io/badge/C%2B%2B20-Win32%20%2F%20Direct2D-1f2329)
[![MIT License](https://img.shields.io/badge/license-MIT-2456bd)](LICENSE)

WinMonitor 是一款适用于 Windows 10 / 11 x64 的轻量系统监视器。按应用查看 CPU、内存和磁盘占用，将常用应用钉选到桌面悬浮窗，或录制一段时间的资源变化，找出卡顿发生时的峰值。

**[下载 WinMonitor.exe](https://github.com/LingyunStudio/win-monitor/releases/latest/download/WinMonitor.exe)** · x64 · 885 KiB · [v1.6.0 更新日志](https://github.com/LingyunStudio/win-monitor/releases/tag/v1.6.0)

下载后双击运行，无需安装。使用旧版时，可在 **设置 → 常规** 中检查更新。程序使用 C++20、Win32 和 Direct2D / DirectWrite 构建，无需单独安装 VC++ 运行库或 .NET。

## 用 v1.6.0 录制应用资源占用

1. 打开 **录制 → 选择软件**，勾选最多 8 个应用，点击 **完成选择**。也可以用 **导入钉选** 加入悬浮窗中的应用。
2. 选择采样间隔（0.5、1、2 或 5 秒），点击 **开始录制**。例如，设为 5 分钟、每秒采样一次，然后复现一次卡顿。录制期间可以暂停和继续。
3. 点击 **停止并生成**，或等待定时录制结束。在图表上移动鼠标，比较同一时刻各应用的 CPU、私有工作集和磁盘 I/O。打开 **系统基线** 可对照整机负载。
4. 开启 **自动保存** 后，录制结束时会生成交互式 HTML 报告和 PNG 图片。点击 **报告目录** 查看文件，或选择 **导出 CSV** 分析采样数据。 报告默认保存在 `%USERPROFILE%\Documents\WinMonitor Reports`。

**历史记录** 只保留本次运行中最近 12 次完成的录制。需要长期留存时，请在退出前保存报告。

![录制页示例，使用演示数据](docs/images/recorder-light.png)

## 实时监控与进程排序

顶部监控栏和 **性能** 页共用四项指标。点击顶部的 CPU、内存或硬盘指标可直接按该项排序。彩条长度以当前筛选结果中的最大值为基准，便于比较各进程的相对占用。

| 浅色主题 · CPU、内存、硬盘与 GPU | 午夜深蓝 · 网络上下行对比 |
| :---: | :---: |
| ![浅色主题 · CPU、内存、硬盘与 GPU](docs/images/main-performance-light.png) | ![午夜深蓝 · 网络上下行对比](docs/images/main-performance-dark.png) |

## 核心特性

### 1. 现代化任务管理器与 4 层智能进程分组
- **4 层智能归因与分组**：自动按 UWP/MSIX `PackageFamilyName`、进程树父子关系、宿主白名单隔离（`svchost.exe` / `dllhost.exe` / `conhost.exe` / `RuntimeBroker.exe` / `msedgewebview2.exe`）与同路径可执行文件聚合，并精准标注子进程角色（`主进程` / `GPU 进程` / `呈现器` / `实用工具` / `服务` / `COM 宿主`）。
- **分组视图 / 平铺详情一键切换**：支持按 CPU、私有工作集、硬盘 I/O、PID、线程数、句柄数、提交内存排序。
- **完整进程控制与安全保护**：右键支持设置进程优先级、开关 Windows 11 **效率模式 (EcoQoS)**、挂起/恢复进程、打开文件位置、文件属性、`Ctrl+N` 运行新任务；内置系统关键进程保护（阻止误杀 `csrss` / `lsass` / `dwm` / `System` 等关键进程）。
- **原生体验搜索框**：支持逗号分隔多关键词检索（如 `chrome, gpu`），完整支持鼠标点击定位、拖选、双击选词、`Ctrl+A/C/X/V` 与方向键选区编辑。

### 2. 可定制 4 项核心指标与多硬盘 / GPU 实时监控
- **5 选 4 指标自由配置**：在 **设置 → 显示与格式** 中可从 **处理器 CPU / 物理内存 / 硬盘吞吐 / 实时网速 / 显卡 GPU** 5 项指标中自由选择 4 项展示，顶部监控栏与性能页 2×2 大图实时同步。
- **多块物理硬盘分盘监控**：无需管理员权限，自动识别本机全部物理硬盘（`PhysicalDrive0..15`）及对应盘符与型号，性能页实时呈现每块硬盘的独立读写速率与活动负载条。
- **零额外驻留内存 GPU 与显存监控**：启动时瞬时通过 DXGI 获取硬件显卡信息后立即卸载 DLL，稳态直接调用 `gdi32.dll` 内置的 `D3DKMTQueryStatistics` 内核接口，实时获取与任务管理器同源的 GPU 利用率与全系统显存占用。
- **按需加载服务与启动项**：切换到 **服务** / **启动项** 标签时才动态查询，离开后自动释放内存；支持服务启停/重启与开机启动项一键启用/禁用。

### 3. 高可读性深色透明桌面悬浮窗 & 钉选监控

| 标准卡片 | 紧凑横条 | 精简卡片 |
| :---: | :---: | :---: |
| ![标准卡片](docs/images/overlay-dark-glass.png) | ![紧凑横条](docs/images/overlay-compact-bar.png) | ![精简卡片](docs/images/overlay-mini-clean.png) |

- **每像素 Alpha 预乘渲染 & 3 种鲜明布局**：通过 `UpdateLayeredWindow` 实现顺滑通透悬浮窗，提供 **深色透明（默认）**、**极暗通透**、**跟随主题**、**浅色透明** 4 种样式与 **标准卡片**、**紧凑横条**、**精简卡片（竖版无标题极简胶囊，悬停浮现快捷操作栏）** 3 种布局，不透明度支持 `35%–100%` 实时预览微调。
- **窗口宽度自由调节 & 贴边智能锚定**：支持在 **设置 → 悬浮窗** 中通过滑块（`70%–140%`）或**直接拖动悬浮窗左右边缘**自由缩放宽度，窄幅下自动适配排版；当悬浮窗靠屏幕右边缘或底边缘放置时，锁定穿透或调整尺寸会自动保持贴边锚定不偏移。
- **钉选监控、多屏全屏自动隐藏 & 状态记忆**：点击进程左侧图钉图标即可将 1 个或多个应用组钉选至悬浮窗，实时汇总整棵进程树的 CPU 与私有工作集内存；支持鼠标穿透模式（`Ctrl+Alt+U` 解锁）、全屏应用自动让路（多显示器独立感知当前显示器全屏状态）以及自动记忆悬浮窗开启状态并在重启/开机自启时恢复。

### 4. 原生多语言、静默开机自启与托盘极省内存常驻
- **4 语言即时热切换**：内置 **自动跟随系统 / 简体中文 / 繁體中文 / English / 日本語**，切换后无需重启，主界面、悬浮窗、角色标签与右键菜单同步更新。
- **可选开机自启 & 托盘极省内存常驻**：支持在 **设置 → 常规** 中开启「开机自动启动」（开机静默驻留托盘、不弹出主界面，并自动恢复上次悬浮窗状态）；点击右上角关闭按钮默认退入系统托盘（可在设置中改为直接退出），自动释放 Direct2D 渲染目标、进程元数据与临时缓存，后台常驻私有工作集 `< 1 MB`。所有配置持久化保存在 `%LOCALAPPDATA%\WinMonitor\settings.ini`。
- **GitHub 在线自动更新（版本对比 + Release Notes + 系统代理优先）**：内置延迟加载的 WinHTTP 客户端（零常驻内存开销，退出时即时中断阻塞请求），启动时静默检查 GitHub Releases 最新版本；自动优先使用 Windows 系统代理（支持手动代理与 PAC 自动配置），未开启代理或代理不可用时自动无缝回退直连；支持清晰展示当前版本与目标版本对比、内置展示 Release Notes 更新日志、HTTPS + GitHub 域名白名单校验、下载后 x64 PE 头部完整性校验与无感原子替换重启，并在设置页提供仓库 Releases 地址一键打开与复制。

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
├── docs/                                 # 多语言文档 (繁體中文 / English / 日本語)
├── CMakeLists.txt
├── build.bat
└── src/
    ├── main.cpp                          # 入口、单实例互斥、--verify 与 --preview
    ├── core/
    │   ├── common.h                      # ComPtr、AppSettings INI 持久化、色板、格式化
    │   ├── version.h                     # 版本号与 GitHub 仓库元数据
    │   ├── i18n.h / i18n.cpp             # 零堆分配 4 语言国际化引擎与角色本地化
    │   └── updater.h / updater.cpp       # 系统代理优先 + 直连回退的 GitHub 在线自动更新器
    ├── telemetry/
    │   ├── nt_queries.h / _internal.h    # 系统遥测接口与内部 NT/D3DKMT 声明
    │   ├── nt_queries.cpp                # 核心 CPU / 内存 / 进程快照采集
    │   ├── nt_queries_meta.cpp           # 进程静态元数据缓存与命令行角色归因
    │   ├── nt_queries_devices.cpp        # 多物理硬盘、网络接口与 D3DKMT GPU/显存
    │   ├── nt_queries_system.cpp         # 服务、启动项、优先级 / EcoQoS / 挂起控制
    │   ├── resource_recorder.h / .cpp    # 录制会话与统计
    │   ├── resource_recorder_export.cpp  # HTML、PNG 和 CSV 导出
    │   └── process_grouper.h / .cpp      # 4 层智能应用分组树、过滤、排序与钉选汇总
    ├── ui/
    │   ├── ui_drawing.h                  # 纯 Direct2D 矢量图标与原生控件原语
    │   ├── icon_cache.h / .cpp           # 有界 PE 图标位图缓存
    │   ├── overlay/
    │   │   ├── overlay_window.h / _internal.h
    │   │   ├── overlay_window.cpp        # 悬浮窗生命周期、分层 DIB 表面与交互
    │   │   └── overlay_window_render.cpp # 4 种样式配色与 3 种布局渲染
    │   └── main_window/
    │       ├── main_window.h / _internal.h
    │       ├── main_window.cpp           # 生命周期、D2D 管理、托盘与采样主循环
    │       ├── main_window_views.cpp     # 导航栏、四项实时指标、状态栏
    │       ├── main_window_process_table.cpp # 虚拟化进程树 / 平铺详情表格
    │       ├── main_window_tabs.cpp      # 性能 2×2 视图（多硬盘/GPU）、服务、启动项
    │       ├── main_window_recorder.cpp  # 应用选择、趋势图与录制历史
    │       ├── main_window_settings.cpp  # Direct2D 设置页与 5 选 4 指标配置
    │       ├── main_window_actions.cpp   # 进程/服务/启动项右键菜单、托盘菜单与动作
    │       ├── main_window_search.cpp    # DirectWrite 搜索框命中测试、选区与编辑
    │       ├── main_window_input.cpp     # 窗口消息分发、鼠标/键盘/光标交互
    │       └── main_window_preview.cpp   # 离线预览图导出（--preview）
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

编译产物位于 `build\WinMonitor.exe`（单文件约 885 KiB，静态链接 CRT，无需安装 VC++ 运行库，任意 64 位 Win10/11 电脑开箱即用）。

## 许可证

WinMonitor 采用 [MIT 许可证](LICENSE) 发布。

Copyright (c) 2026 LingyunStudio
