#include "core/i18n.h"

namespace I18n {

const wchar_t* Tr(S id) noexcept {
    static constexpr const wchar_t* kTable[static_cast<size_t>(S::Count)][4] = {
        // { zh-CN, zh-TW, en-US, ja-JP }
        { L"进程", L"處理程序", L"Processes", L"プロセス" },
        { L"性能", L"效能", L"Performance", L"パフォーマンス" },
        { L"服务", L"服務", L"Services", L"サービス" },
        { L"启动项", L"啟動項目", L"Startup", L"スタートアップ" },

        { L"搜索进程、PID 或角色（支持逗号多词）", L"搜尋處理程序、PID 或角色（支援逗號多詞）", L"Search process, PID, or role (comma-separated)", L"プロセス、PID、役割を検索（カンマ区切り）" },
        { L"搜索服务名称或描述", L"搜尋服務名稱或描述", L"Search service name or description", L"サービス名または説明を検索" },
        { L"搜索启动项名称或路径", L"搜尋啟動項目名稱或路徑", L"Search startup app or path", L"スタートアップ名またはパスを検索" },

        { L"桌面悬浮窗", L"桌面懸浮窗", L"Overlay", L"オーバーレイ" },
        { L"解锁穿透", L"解鎖穿透", L"Unlock", L"透過解除" },
        { L"仅看钉选", L"僅看釘選", L"Pinned", L"ピン留め" },
        { L"仅看钉选 (%zu)", L"僅看釘選 (%zu)", L"Pinned (%zu)", L"ピン留め (%zu)" },
        { L"已暂停", L"已暫停", L"Paused", L"一時停止" },

        { L"处理器 CPU", L"處理器 CPU", L"CPU", L"CPU" },
        { L"物理内存", L"實體記憶體", L"Memory", L"メモリ" },
        { L"硬盘吞吐", L"硬碟吞吐", L"Storage", L"ストレージ" },
        { L"实时网速", L"即時網速", L"Network", L"ネットワーク" },
        { L"显卡 GPU", L"顯示卡 GPU", L"GPU", L"GPU" },

        { L"%u 核 · 内核 %.1f%%", L"%u 核心 · 核心 %.1f%%", L"%u cores · Kernel %.1f%%", L"%u コア · カーネル %.1f%%" },
        { L"%zu 块硬盘 · 读 %s · 写 %s", L"%zu 顆硬碟 · 讀 %s · 寫 %s", L"%zu drives · R %s · W %s", L"%zu 台 · 読 %s · 書 %s" },
        { L"%s · 读 %s · 写 %s", L"%s · 讀 %s · 寫 %s", L"%s · R %s · W %s", L"%s · 読 %s · 書 %s" },
        { L"读 %s · 写 %s", L"讀 %s · 寫 %s", L"R %s · W %s", L"読 %s · 書 %s" },
        { L"下行 %s · 上行 %s", L"下載 %s · 上傳 %s", L"Down %s · Up %s", L"下り %s · 上り %s" },
        { L"不可用", L"無法使用", L"N/A", L"利用不可" },
        { L"显存 %.1f / %.1f GB", L"視訊記憶體 %.1f / %.1f GB", L"VRAM %.1f / %.1f GB", L"VRAM %.1f / %.1f GB" },
        { L"未检测到硬件显卡", L"未偵測到硬體顯示卡", L"No hardware GPU detected", L"ハードウェア GPU 未検出" },

        { L"钉选", L"釘選", L"Pin", L"ピン" },
        { L"应用分组与角色", L"應用程式分組與角色", L"App Groups & Roles", L"アプリグループと役割" },
        { L"进程名称与角色", L"處理程序名稱與角色", L"Process Name & Role", L"プロセス名と役割" },
        { L"私有工作集", L"私用工作集", L"Memory", L"メモリ" },
        { L"硬盘 I/O", L"硬碟 I/O", L"Disk I/O", L"ディスク I/O" },
        { L"线程", L"執行緒", L"Threads", L"スレッド" },
        { L"句柄", L"控制代碼", L"Handles", L"ハンドル" },
        { L"提交内存", L"認可記憶體", L"Commit", L"コミット" },
        { L"分组视图", L"分組檢視", L"Grouped", L"グループ" },
        { L"平铺详情", L"平鋪詳細", L"Flat", L"フラット" },
        { L"展开全部", L"展開全部", L"Expand", L"すべて展開" },
        { L"折叠全部", L"摺疊全部", L"Collapse", L"すべて折畳" },
        { L"显示 %u / 共 %u 项", L"顯示 %u / 共 %u 項", L"%u of %u", L"%u / %u 件" },
        { L"尚未钉选应用 — 点击进程左侧的图钉图标即可钉选到桌面悬浮窗实时监控",
          L"尚未釘選應用程式 — 點擊左側圖釘即可釘選到桌面懸浮窗即時監控",
          L"No pinned apps — Click the pin icon on any process to track it in the floating overlay",
          L"ピン留めなし — 左側のピンアイコンをクリックするとオーバーレイで常時監視できます" },
        { L"没有匹配的进程或分组", L"沒有符合的處理程序或分組", L"No matching processes or groups", L"一致するプロセスがありません" },

        { L"处理器利用率 (60秒)", L"處理器使用率 (60秒)", L"CPU Utilization (60s)", L"CPU 使用率 (60秒)" },
        { L"%s  ·  句柄 %u  ·  运行 %llu:%02llu:%02llu",
          L"%s  ·  控制代碼 %u  ·  執行 %llu:%02llu:%02llu",
          L"%s  ·  Handles %u  ·  Up %llu:%02llu:%02llu",
          L"%s  ·  ハンドル %u  ·  稼働 %llu:%02llu:%02llu" },
        { L"物理内存占用 (60秒)", L"實體記憶體佔用 (60秒)", L"Memory Usage (60s)", L"メモリ使用率 (60秒)" },
        { L"已提交 %s / %s  ·  缓存 %s  ·  分页/非分页 %s / %s",
          L"已認可 %s / %s  ·  快取 %s  ·  分頁/非分頁 %s / %s",
          L"Commit %s / %s  ·  Cached %s  ·  Pool %s / %s",
          L"コミット %s / %s  ·  キャッシュ %s  ·  プール %s / %s" },
        { L"硬盘吞吐速率 (读 / 写)", L"硬碟吞吐速率 (讀 / 寫)", L"Storage Throughput (Read / Write)", L"ストレージ転送速度 (読 / 書)" },
        { L"硬盘 %u (%s)", L"硬碟 %u (%s)", L"Drive %u (%s)", L"ドライブ %u (%s)" },
        { L"硬盘 %u", L"硬碟 %u", L"Drive %u", L"ドライブ %u" },
        { L"读 %s · 写 %s", L"讀 %s · 寫 %s", L"R %s · W %s", L"読 %s · 書 %s" },
        { L"● 总读取 %s    ● 总写入 %s    ·  共 %zu 块物理硬盘",
          L"● 總讀取 %s    ● 總寫入 %s    ·  共 %zu 顆實體硬碟",
          L"● Read %s    ● Write %s    ·  %zu physical drives",
          L"● 読込 %s    ● 書込 %s    ·  計 %zu 台のドライブ" },
        { L"● 读取速率 %s    ● 写入速率 %s", L"● 讀取速率 %s    ● 寫入速率 %s", L"● Read %s    ● Write %s", L"● 読込 %s    ● 書込 %s" },
        { L"网络实时速率 (下行 / 上行)", L"網路即時速率 (下載 / 上傳)", L"Network Throughput (Down / Up)", L"ネットワーク速度 (下り / 上り)" },
        { L"↓ 实时下行 %s    ↑ 实时上行 %s", L"↓ 即時下載 %s    ↑ 即時上傳 %s", L"↓ Down %s    ↑ Up %s", L"↓ 下り %s    ↑ 上り %s" },
        { L"显卡 GPU 利用率 (60秒)", L"顯示卡 GPU 使用率 (60秒)", L"GPU Utilization (60s)", L"GPU 使用率 (60秒)" },
        { L"%s  ·  显存 %.2f / %.1f GB", L"%s  ·  視訊記憶體 %.2f / %.1f GB", L"%s  ·  VRAM %.2f / %.1f GB", L"%s  ·  VRAM %.2f / %.1f GB" },
        { L"未检测到支持 WDDM 的硬件显卡", L"未偵測到支援 WDDM 的硬體顯示卡", L"No WDDM hardware GPU detected", L"WDDM 対応のハードウェア GPU が見つかりません" },

        { L"服务名称", L"服務名稱", L"Service Name", L"サービス名" },
        { L"显示描述", L"顯示描述", L"Description", L"説明" },
        { L"状态", L"狀態", L"Status", L"状態" },
        { L"正在运行", L"執行中", L"Running", L"実行中" },
        { L"已停止", L"已停止", L"Stopped", L"停止" },
        { L"启动应用名称", L"啟動項目名稱", L"Startup App", L"アプリ名" },
        { L"启动命令路径", L"啟動命令路徑", L"Command", L"コマンド" },
        { L"作用域", L"作用域", L"Scope", L"スコープ" },
        { L"状态 (点击切换)", L"狀態 (點擊切換)", L"Status (Click)", L"状態 (クリック切替)" },
        { L"系统全局", L"系統全域", L"System", L"システム" },
        { L"当前用户", L"目前使用者", L"User", L"ユーザー" },
        { L"已启用", L"已啟用", L"Enabled", L"有効" },
        { L"已禁用", L"已停用", L"Disabled", L"無効" },

        { L"路径: ", L"路徑: ", L"Path: ", L"パス: " },
        { L"设置已自动保存  ·  按 Esc 或点击上方标签返回",
          L"設定已自動儲存  ·  按 Esc 或點擊上方標籤返回",
          L"Settings saved automatically  ·  Press Esc or select a tab to return",
          L"設定は自動保存されます  ·  Esc または上部タブで戻る" },
        { L"服务 %zu 项  ·  筛选 %zu 项", L"服務 %zu 項  ·  篩選 %zu 項", L"%zu services  ·  %zu shown", L"サービス %zu 件  ·  表示 %zu 件" },
        { L"启动项 %zu 项  ·  点击右侧状态可启用或禁用",
          L"啟動項目 %zu 項  ·  點擊右側狀態可啟用或停用",
          L"%zu startup apps  ·  Click status pill to toggle",
          L"スタートアップ %zu 件  ·  状態をクリックして切替" },
        { L"%u 进程  ·  %zu 分组  ·  已钉选 %zu 项",
          L"%u 處理程序  ·  %zu 分組  ·  已釘選 %zu 項",
          L"%u processes  ·  %zu groups  ·  %zu pinned",
          L"%u プロセス  ·  %zu グループ  ·  ピン留め %zu 件" },
        { L"自身内存 %.1f MB", L"自身記憶體 %.1f MB", L"Self %.1f MB", L"自身メモリ %.1f MB" },
        { L"结束任务", L"結束工作", L"End Task", L"タスク終了" },
        { L"打开位置", L"開啟位置", L"Open Path", L"場所を開く" },
        { L"+ 运行新任务", L"+ 執行新工作", L"+ Run Task", L"+ 新規実行" },

        { L"悬浮窗", L"懸浮窗", L"Overlay", L"オーバーレイ" },
        { L"显示与格式", L"顯示與格式", L"Display & Format", L"表示と形式" },
        { L"常规", L"一般", L"General", L"一般" },
        { L"恢复默认设置", L"還原預設設定", L"Reset Defaults", L"初期設定に戻す" },
        { L"返回主界面", L"返回主畫面", L"Back", L"戻る" },

        { L"实时预览", L"即時預覽", L"Live Preview", L"プレビュー" },
        { L"外观与布局", L"外觀與版面", L"Appearance & Layout", L"外観とレイアウト" },
        { L"视觉样式", L"視覺樣式", L"Visual Style", L"スタイル" },
        { L"深色透明", L"深色透明", L"Dark Glass", L"ダーク透過" },
        { L"极暗通透", L"極暗通透", L"Sheer HUD", L"極暗 HUD" },
        { L"跟随主题", L"跟隨主題", L"Theme", L"テーマ連動" },
        { L"浅色透明", L"淺色透明", L"Light Glass", L"ライト透過" },
        { L"布局形式", L"版面形式", L"Layout", L"レイアウト" },
        { L"标准卡片", L"標準卡片", L"Standard", L"標準カード" },
        { L"紧凑横条", L"精簡橫條", L"Compact Bar", L"コンパクトバー" },
        { L"精简卡片", L"迷你卡片", L"Mini Card", L"ミニカード" },
        { L"背景不透明度", L"背景不透明度", L"Background Opacity", L"背景の不透明度" },
        { L"窗口宽度", L"視窗寬度", L"Overlay Width", L"ウィンドウ幅" },
        { L"支持直接拖动悬浮窗左右边缘调节", L"支援直接拖曳懸浮窗左右邊緣調整", L"Drag left or right overlay edge to resize", L"左右端のドラッグでも調整可能" },
        { L"自动隐藏标题栏", L"自動隱藏標題列", L"Auto-hide Title Bar", L"タイトルバーを自動非表示" },
        { L"其它程序全屏时隐藏", L"其他程式全螢幕時隱藏", L"Hide When Another App Is Fullscreen", L"他アプリの全画面時に非表示" },
        { L"游戏、视频等全屏时自动让路，退出全屏后恢复", L"遊戲、影片等全螢幕時自動讓位，離開後恢復", L"Steps aside for fullscreen games & videos, returns after", L"全画面のゲームや動画中は隠れ、終了後に復帰" },
        { L"鼠标点击穿透", L"滑鼠點擊穿透", L"Mouse Click-Through", L"クリック透過モード" },
        { L"Ctrl+Alt+U 解锁", L"Ctrl+Alt+U 解鎖", L"Press Ctrl+Alt+U to unlock", L"Ctrl+Alt+U で解除" },
        { L"显示内容", L"顯示內容", L"Visible Metrics", L"表示項目" },
        { L"硬盘读写", L"硬碟讀寫", L"Storage R/W", L"ストレージ読/書" },
        { L"钉选进程", L"釘選處理程序", L"Pinned Apps", L"ピン留めアプリ" },

        { L"主界面与性能视图指标", L"主畫面與效能檢視指標", L"Dashboard & Performance Metrics", L"ダッシュボード表示指標" },
        { L"选择显示的 4 项指标", L"選擇顯示的 4 項指標", L"Choose 4 displayed metrics", L"表示する 4 つの指標を選択" },
        { L"已选 4 / 4 · 点击切换", L"已選 4 / 4 · 點擊切換", L"4 / 4 selected · Click to swap", L"4 / 4 選択済 · クリックで切替" },
        { L"已选 %d / 4 · 请再选 %d 项", L"已選 %d / 4 · 請再選 %d 項", L"%d / 4 selected · Pick %d more", L"%d / 4 選択済 · あと %d 個選択" },
        { L"数值格式", L"數值格式", L"Number Format", L"数値形式" },
        { L"网速单位", L"網速單位", L"Network Speed Unit", L"通信速度の単位" },
        { L"自动", L"自動", L"Auto", L"自動" },
        { L"固定 KB/s", L"固定 KB/s", L"KB/s", L"KB/s 固定" },
        { L"悬浮窗内存显示", L"懸浮窗記憶體顯示", L"Overlay Memory Format", L"オーバーレイのメモリ表示" },
        { L"百分比", L"百分比", L"Percent", L"パーセント" },
        { L"已用容量", L"已用容量", L"Used GB", L"使用量 GB" },
        { L"双显", L"雙顯", L"Both", L"両方" },
        { L"百分比保留一位小数", L"百分比保留一位小數", L"Show One Decimal Place", L"小数点第 1 位を表示" },
        { L"关闭后显示整数", L"關閉後顯示整數", L"Display whole percentages when off", L"オフ時は整数で表示" },
        { L"进程表格", L"處理程序表格", L"Process Table", L"プロセステーブル" },
        { L"列表模式", L"清單模式", L"View Mode", L"表示モード" },
        { L"智能分组", L"智慧分組", L"Grouped", L"グループ化" },
        { L"平铺详情", L"平鋪詳細", L"Flat List", L"フラット" },
        { L"扩展统计列", L"擴充統計欄", L"Extra Column", L"拡張列" },
        { L"线程数", L"執行緒數", L"Threads", L"スレッド数" },
        { L"句柄数", L"控制代碼數", L"Handles", L"ハンドル数" },
        { L"提交内存", L"認可記憶體", L"Commit", L"コミット" },

        { L"外观与语言", L"外觀與語言", L"Appearance & Language", L"外観と言語" },
        { L"界面语言", L"介面語言", L"Language", L"表示言語" },
        { L"自动", L"自動", L"Auto", L"自動" },
        { L"界面主题", L"介面主題", L"Theme", L"テーマ" },
        { L"浅色", L"淺色", L"Light", L"ライト" },
        { L"深色", L"深色", L"Dark", L"ダーク" },
        { L"刷新频率", L"重新整理頻率", L"Refresh Interval", L"更新間隔" },
        { L"暂停", L"暫停", L"Pause", L"停止" },
        { L"窗口与托盘", L"視窗與系統匣", L"Window & System Tray", L"ウィンドウとトレイ" },
        { L"点击右上角关闭按钮", L"點擊右上角關閉按鈕", L"Close Button Action", L"閉じるボタンの動作" },
        { L"最小化到托盘", L"最小化至系統匣", L"Minimize to Tray", L"トレイに格納" },
        { L"直接退出", L"直接結束", L"Exit App", L"アプリを終了" },
        { L"主窗口始终置顶", L"主視窗永遠置頂", L"Always on Top", L"常に手前に表示" },
        { L"工具", L"工具", L"Tools", L"ツール" },
        { L"运行新任务", L"執行新工作", L"Run New Task", L"新しいタスクを実行" },
        { L"快捷方式 Ctrl+N", L"快速鍵 Ctrl+N", L"Shortcut Ctrl+N", L"ショートカット Ctrl+N" },
        { L"运行...", L"執行...", L"Run...", L"実行..." },
        { L"已钉选应用", L"已釘選應用程式", L"Pinned Apps", L"ピン留めアプリ" },
        { L"清空当前所有悬浮窗钉选监控项", L"清空目前所有懸浮窗釘選監控項", L"Remove all pinned apps from overlay", L"オーバーレイのピン留めをすべて解除" },
        { L"清空全部", L"清空全部", L"Clear All", L"すべて解除" },

        { L"内存", L"記憶體", L"MEM", L"メモリ" },
        { L"硬盘", L"硬碟", L"DISK", L"ディスク" },
        { L"下行", L"下載", L"Down", L"下り" },
        { L"上行", L"上傳", L"Up", L"上り" },
        { L"硬盘读", L"硬碟讀", L"Read", L"読込" },
        { L"硬盘写", L"硬碟寫", L"Write", L"書込" },
        { L"读", L"讀", L"R", L"読" },
        { L"写", L"寫", L"W", L"書" },
        { L"GPU · 显存 %.1f/%.1fG", L"GPU · 顯存 %.1f/%.1fG", L"GPU · VRAM %.1f/%.1fG", L"GPU · VRAM %.1f/%.1fG" },
        { L"钉选监控 (%zu)", L"釘選監控 (%zu)", L"Pinned (%zu)", L"ピン留め (%zu)" },
        { L"钉选合计 (%u)", L"釘選合計 (%u)", L"Total (%u)", L"合計 (%u)" },
        { L" (已退出)", L" (已結束)", L" (Exited)", L" (終了)" },
        { L"穿透 · Ctrl+Alt+U", L"穿透 · Ctrl+Alt+U", L"Locked · Ctrl+Alt+U", L"透過 · Ctrl+Alt+U" },
        { L"鼠标穿透中 · Ctrl+Alt+U 解锁", L"滑鼠穿透中 · Ctrl+Alt+U 解鎖", L"Click-through · Ctrl+Alt+U", L"透過中 · Ctrl+Alt+U で解除" },
        { L"悬浮窗样式", L"懸浮窗樣式", L"Overlay Style", L"オーバーレイスタイル" },
        { L"布局形式", L"版面形式", L"Overlay Layout", L"レイアウト" },
        { L"锁定鼠标穿透 (Ctrl+Alt+U 解锁)", L"鎖定滑鼠穿透 (Ctrl+Alt+U 解鎖)", L"Enable Click-Through (Ctrl+Alt+U)", L"クリック透過を有効化 (Ctrl+Alt+U)" },
        { L"悬浮窗设置...", L"懸浮窗設定...", L"Overlay Settings...", L"オーバーレイ設定..." },
        { L"打开主界面", L"開啟主畫面", L"Open Main Window", L"メイン画面を開く" },
        { L"隐藏悬浮窗", L"隱藏懸浮窗", L"Hide Overlay", L"オーバーレイを隠す" },

        { L"WinMonitor · 系统资源监视器 (Ctrl+Alt+O 悬浮窗)",
          L"WinMonitor · 系統資源監視器 (Ctrl+Alt+O 懸浮窗)",
          L"WinMonitor · System Monitor (Ctrl+Alt+O Overlay)",
          L"WinMonitor · システムモニター (Ctrl+Alt+O)" },
        { L"取消钉选监控", L"取消釘選監控", L"Unpin from Overlay", L"ピン留めを解除" },
        { L"钉选到桌面悬浮窗 (汇总全组子进程树)", L"釘選到桌面懸浮窗 (彙總全組子處理程序樹)", L"Pin to Overlay (Aggregate Group)", L"オーバーレイにピン留め (グループ合算)" },
        { L"隐藏桌面悬浮窗", L"隱藏桌面懸浮窗", L"Hide Overlay", L"オーバーレイを隠す" },
        { L"钉选并打开桌面悬浮窗", L"釘選並開啟桌面懸浮窗", L"Pin & Show Overlay", L"ピン留めしてオーバーレイを表示" },
        { L"清空全部钉选 (仅看系统指标)", L"清空全部釘選 (僅看系統指標)", L"Clear All Pins", L"すべてのピン留めを解除" },
        { L"折叠该分组", L"摺疊此分組", L"Collapse Group", L"グループを折りたたむ" },
        { L"展开查看组内子进程角色", L"展開檢視組內子處理程序角色", L"Expand Group", L"グループを展開" },
        { L"实时", L"即時", L"Realtime", L"リアルタイム" },
        { L"高", L"高", L"High", L"高" },
        { L"高于正常", L"高於標準", L"Above Normal", L"通常以上" },
        { L"正常", L"標準", L"Normal", L"通常" },
        { L"低于正常", L"低於標準", L"Below Normal", L"通常以下" },
        { L"低", L"低", L"Low", L"低" },
        { L"设置优先级", L"設定優先順序", L"Set Priority", L"優先度の設定" },
        { L"开启效率模式 (节能降耗)", L"開啟效率模式 (節能降耗)", L"Enable Efficiency Mode (EcoQoS)", L"効率モードを有効化 (EcoQoS)" },
        { L"关闭效率模式 (恢复正常)", L"關閉效率模式 (恢復正常)", L"Disable Efficiency Mode", L"効率モードを無効化" },
        { L"挂起进程", L"暫停處理程序", L"Suspend Process", L"プロセスを一時停止" },
        { L"恢复进程", L"繼續處理程序", L"Resume Process", L"プロセスを再開" },
        { L"进程控制 (效率模式 / 挂起)", L"處理程序控制 (效率模式 / 暫停)", L"Process Control", L"プロセス制御" },
        { L"文件属性", L"檔案內容", L"Properties", L"プロパティ" },
        { L"复制进程与命令行详情", L"複製處理程序與命令列詳情", L"Copy Process Details", L"プロセス詳細をコピー" },
        { L"运行新任务...", L"執行新工作...", L"Run New Task...", L"新しいタスクを実行..." },
        { L"结束此单个进程", L"結束此單一處理程序", L"End This Process", L"このプロセスを終了" },
        { L"结束整个应用分组树 (%u 个进程)", L"結束整個應用程式分組樹 (%u 個處理程序)", L"End Entire Group Tree (%u processes)", L"グループ全体を終了 (%u プロセス)" },
        { L"启动服务", L"啟動服務", L"Start Service", L"サービスを開始" },
        { L"停止服务", L"停止服務", L"Stop Service", L"サービスを停止" },
        { L"重新启动服务", L"重新啟動服務", L"Restart Service", L"サービスを再起動" },
        { L"复制服务名称", L"複製服務名稱", L"Copy Service Name", L"サービス名をコピー" },
        { L"刷新服务列表", L"重新整理服務清單", L"Refresh Services", L"サービス一覧を更新" },
        { L"禁用此启动项", L"停用此啟動項目", L"Disable Startup App", L"スタートアップを無効化" },
        { L"启用此启动项", L"啟用此啟動項目", L"Enable Startup App", L"スタートアップを有効化" },
        { L"复制启动命令行", L"複製啟動命令列", L"Copy Command Line", L"コマンドをコピー" },
        { L"刷新启动项列表", L"重新整理啟動項目清單", L"Refresh Startup Apps", L"スタートアップ一覧を更新" },
        { L"打开 WinMonitor 主界面", L"開啟 WinMonitor 主畫面", L"Open WinMonitor", L"WinMonitor を開く" },
        { L"隐藏桌面悬浮窗 (Ctrl+Alt+O)", L"隱藏桌面懸浮窗 (Ctrl+Alt+O)", L"Hide Overlay (Ctrl+Alt+O)", L"オーバーレイを隠す (Ctrl+Alt+O)" },
        { L"显示桌面悬浮窗 (Ctrl+Alt+O)", L"顯示桌面懸浮窗 (Ctrl+Alt+O)", L"Show Overlay (Ctrl+Alt+O)", L"オーバーレイを表示 (Ctrl+Alt+O)" },
        { L"解除悬浮窗鼠标穿透 (Ctrl+Alt+U)", L"解除懸浮窗滑鼠穿透 (Ctrl+Alt+U)", L"Unlock Overlay Click-Through (Ctrl+Alt+U)", L"クリック透過を解除 (Ctrl+Alt+U)" },
        { L"偏好设置...", L"偏好設定...", L"Settings...", L"設定..." },
        { L"退出 WinMonitor", L"結束 WinMonitor", L"Exit WinMonitor", L"WinMonitor を終了" },

        { L"运行新任务", L"執行新工作", L"Run New Task", L"新しいタスクを実行" },
        { L"键入程序、文件夹、文档或 Internet 资源的名称，Windows 将为你打开它。",
          L"輸入程式、資料夾、文件或網際網路資源的名稱，Windows 將為您開啟它。",
          L"Type the name of a program, folder, document, or Internet resource, and Windows will open it for you.",
          L"プログラム、フォルダー、ドキュメント、またはインターネットリソースの名前を入力してください。" },
        { L"操作已保护", L"操作已保護", L"Action Protected", L"保護された操作" },
        { L"该进程属于受保护的系统关键进程或本程序自身，已阻止结束操作以防止系统崩溃。",
          L"此處理程序屬於受保護的系統關鍵處理程序或本程式自身，已阻止結束操作以防止系統當機。",
          L"This is a protected critical system process or WinMonitor itself. Termination was blocked to keep your system stable.",
          L"これは保護されたシステム重要プロセスまたは本アプリ自身のため、終了操作をブロックしました。" },
        { L"确认结束进程组树", L"確認結束處理程序組樹", L"End Process Group Tree", L"プロセスグループ終了の確認" },
        { L"确定要结束“%s”整个分组树（共 %u 个进程）吗？\n未保存的数据可能会丢失。",
          L"確定要結束「%s」整個分組樹（共 %u 個處理程序）嗎？\n未儲存的資料可能會遺失。",
          L"End the entire \"%s\" process tree (%u processes)?\nUnsaved data may be lost.",
          L"「%s」のグループ全体（計 %u プロセス）を終了しますか？\n未保存のデータは失われる可能性があります。" },
        { L"确认结束进程", L"確認結束處理程序", L"End Process", L"プロセス終了の確認" },
        { L"确定要结束进程 %s (PID: %u) 吗？", L"確定要結束處理程序 %s (PID: %u) 嗎？", L"End process %s (PID: %u)?", L"プロセス %s (PID: %u) を終了しますか？" },
        { L"服务控制", L"服務控制", L"Service Control", L"サービス制御" },
        { L"启动服务失败，可能需要以管理员身份运行 WinMonitor。", L"啟動服務失敗，可能需要以系統管理員身分執行 WinMonitor。", L"Failed to start service. Try running WinMonitor as Administrator.", L"サービスの開始に失敗しました。管理者権限で実行してください。" },
        { L"停止服务失败，可能需要以管理员身份运行 WinMonitor。", L"停止服務失敗，可能需要以系統管理員身分執行 WinMonitor。", L"Failed to stop service. Try running WinMonitor as Administrator.", L"サービスの停止に失敗しました。管理者権限で実行してください。" },
        { L"重启服务失败，可能需要以管理员身份运行 WinMonitor。", L"重新啟動服務失敗，可能需要以系統管理員身分執行 WinMonitor。", L"Failed to restart service. Try running WinMonitor as Administrator.", L"サービスの再起動に失敗しました。管理者権限で実行してください。" },
        { L"启动项管理", L"啟動項目管理", L"Startup Apps", L"スタートアップ管理" },
        { L"修改全局启动项需要管理员权限。", L"修改全域啟動項目需要系統管理員權限。", L"Modifying system-wide startup apps requires Administrator privileges.", L"システム全体のスタートアップ変更には管理者権限が必要です。" },

        { L"软件更新", L"軟體更新", L"Software Update", L"ソフトウェア更新" },
        { L"启动时自动检查更新", L"啟動時自動檢查更新", L"Check for Updates on Startup", L"起動時に更新を自動確認" },
        { L"优先使用系统代理，无代理自动直连 GitHub", L"優先使用系統代理，無代理自動直連 GitHub", L"Prefers system proxy, falls back to direct GitHub connection", L"システムプロキシ優先、未設定時は GitHub へ直接接続" },
        { L"在线更新", L"線上更新", L"Online Update", L"オンライン更新" },
        { L"当前版本 v%s · 来自 GitHub Releases", L"目前版本 v%s · 來自 GitHub Releases", L"Current version v%s · GitHub Releases", L"現在のバージョン v%s · GitHub Releases" },
        { L"正在连接 GitHub 检查新版本...", L"正在連線 GitHub 檢查新版本...", L"Checking GitHub for updates...", L"GitHub で最新バージョンを確認中..." },
        { L"当前已是最新版本 (v%s · %s)", L"目前已是最新版本 (v%s · %s)", L"Up to date (v%s · %s)", L"最新バージョンです (v%s · %s)" },
        { L"发现新版本 %s (%s)", L"發現新版本 %s (%s)", L"New version %s available (%s)", L"新しいバージョン %s (%s)" },
        { L"正在下载 %s · %d%%", L"正在下載 %s · %d%%", L"Downloading %s · %d%%", L"%s をダウンロード中 · %d%%" },
        { L"下载完成，正在自动替换并重启...", L"下載完成，正在自動替換並重啟...", L"Download complete, restarting...", L"ダウンロード完了、再起動中..." },
        { L"连接 GitHub 失败，请检查网络或系统代理设置", L"連線 GitHub 失敗，請檢查網路或系統代理設定", L"Failed to reach GitHub. Check network or proxy settings.", L"GitHub への接続に失敗しました。ネットワークまたはプロキシを確認してください" },
        { L"安装包校验失败，已取消替换以保障安全", L"安裝檔校驗失敗，已取消替換以保障安全", L"Downloaded binary failed PE validation; update aborted.", L"ファイルの検証に失敗したため更新を中止しました" },
        { L"无法写入更新文件，请稍后重试或授权管理员权限", L"無法寫入更新檔，請稍後重試或授權管理員權限", L"Unable to replace executable. Please retry or grant permission.", L"更新ファイルの書き込みに失敗しました" },
        { L"系统代理", L"系統代理", L"System Proxy", L"プロキシ経由" },
        { L"直连", L"直連", L"Direct", L"直接接続" },
        { L"检查更新", L"檢查更新", L"Check Now", L"更新を確認" },
        { L"下载并更新", L"下載並更新", L"Update Now", L"今すぐ更新" },
        { L"检查中...", L"檢查中...", L"Checking...", L"確認中..." },
        { L"重试", L"重試", L"Retry", L"再試行" },
        { L"新版本 %s", L"新版本 %s", L"Update %s", L"更新 %s" },
        { L"手动下载更新 (Releases)", L"手動下載更新 (Releases)", L"Manual Download (Releases)", L"手動ダウンロード (Releases)" },
        { L"打开发布页", L"開啟發佈頁", L"Open Page", L"ページを開く" },
        { L"复制地址", L"複製網址", L"Copy URL", L"URLをコピー" },
        { L"已复制", L"已複製", L"Copied", L"コピー済" },

        { L"没有匹配的系统服务", L"沒有符合的系統服務", L"No matching services", L"一致するサービスがありません" },
        { L"没有匹配的启动项", L"沒有符合的啟動項目", L"No matching startup apps", L"一致するスタートアップがありません" },
        { L"启动服务", L"啟動服務", L"Start", L"開始" },
        { L"停止服务", L"停止服務", L"Stop", L"停止" },
        { L"启用", L"啟用", L"Enable", L"有効化" },
        { L"禁用", L"停用", L"Disable", L"無効化" },
        { L"再次点击确认", L"再次點擊確認", L"Click to Confirm", L"もう一度クリック" },
        { L"清空全部钉选", L"清空全部釘選", L"Clear All Pins", L"すべてのピン留めを解除" },
        { L"确定要清空当前所有已钉选的悬浮窗监控项吗？",
          L"確定要清空目前所有已釘選的懸浮窗監控項嗎？",
          L"Remove all pinned apps from the floating overlay?",
          L"オーバーレイのピン留め項目をすべて解除しますか？" },
        { L"进程控制", L"處理程序控制", L"Process Control", L"プロセス制御" },
        { L"操作未能应用到目标进程，可能需要以管理员身份运行 WinMonitor。",
          L"操作未能套用到目標處理程序，可能需要以系統管理員身分執行 WinMonitor。",
          L"Could not apply the action to the target process. Try running WinMonitor as Administrator.",
          L"対象プロセスへの操作に失敗しました。管理者権限で実行してください。" },
        { L"效率模式", L"效率模式", L"Eco", L"効率" },
        { L"已挂起", L"已暫停", L"Suspended", L"一時停止" },
        { L"分组名称: ", L"分組名稱: ", L"Group: ", L"グループ名: " },
        { L"进程数量: ", L"處理程序數量: ", L"Processes: ", L"プロセス数: " },
        { L"全组 CPU: ", L"全組 CPU: ", L"Group CPU: ", L"グループ CPU: " },
        { L"全组私有工作集: ", L"全組私用工作集: ", L"Group Private WS: ", L"グループ専用メモリ: " },
        { L"路径: ", L"路徑: ", L"Path: ", L"パス: " },
        { L"包标识: ", L"套件識別碼: ", L"Package: ", L"パッケージ: " },
        { L"进程: ", L"處理程序: ", L"Process: ", L"プロセス: " },
        { L"角色: ", L"角色: ", L"Role: ", L"役割: " },
        { L"私有工作集: ", L"私用工作集: ", L"Private WS: ", L"専用メモリ: " },
        { L"命令行: ", L"命令列: ", L"Command Line: ", L"コマンドライン: " },
        { L"偏好设置", L"偏好設定", L"Settings", L"設定" },
        { L"切换到深色主题", L"切換至深色主題", L"Switch to Dark Theme", L"ダークテーマに切替" },
        { L"切换到浅色主题", L"切換至淺色主題", L"Switch to Light Theme", L"ライトテーマに切替" },
        { L"切换刷新频率（当前点击循环）", L"切換重新整理頻率（點擊循環）", L"Cycle refresh interval", L"更新間隔を切替" },
        { L"显示或隐藏桌面悬浮窗 (Ctrl+Alt+O)", L"顯示或隱藏桌面懸浮窗 (Ctrl+Alt+O)", L"Toggle floating overlay (Ctrl+Alt+O)", L"オーバーレイを表示/非表示 (Ctrl+Alt+O)" },
        { L"仅显示已钉选的进程分组", L"僅顯示已釘選的處理程序分組", L"Show only pinned app groups", L"ピン留めグループのみ表示" },
        { L"切换透明视觉样式", L"切換透明視覺樣式", L"Cycle visual style", L"スタイルを切替" },
        { L"悬浮窗设置", L"懸浮窗設定", L"Overlay settings", L"オーバーレイ設定" },
        { L"锁定鼠标穿透 (Ctrl+Alt+U 解锁)", L"鎖定滑鼠穿透 (Ctrl+Alt+U 解鎖)", L"Lock click-through (Ctrl+Alt+U)", L"クリック透過をロック (Ctrl+Alt+U)" },
        { L"打开主界面", L"開啟主畫面", L"Open main window", L"メイン画面を開く" },
        { L"隐藏悬浮窗", L"隱藏懸浮窗", L"Hide overlay", L"オーバーレイを隠す" },
        { L"总读取 %s", L"總讀取 %s", L"Read %s", L"読込 %s" },
        { L"总写入 %s", L"總寫入 %s", L"Write %s", L"書込 %s" },
        { L"·  共 %zu 块物理硬盘", L"·  共 %zu 顆實體硬碟", L"·  %zu physical drives", L"·  計 %zu 台のドライブ" },
        { L"实时下行 %s", L"即時下載 %s", L"Down %s", L"下り %s" },
        { L"实时上行 %s", L"即時上傳 %s", L"Up %s", L"上り %s" },
        { L"已用", L"已用", L"In Use", L"使用中" },
        { L"缓存", L"快取", L"Cached", L"キャッシュ" },
        { L"峰值 %s", L"峰值 %s", L"Peak %s", L"最大 %s" },
        { L"WinMonitor 桌面悬浮窗", L"WinMonitor 桌面懸浮窗", L"WinMonitor Floating Overlay", L"WinMonitor オーバーレイ" },
        { L"锁定悬浮窗鼠标穿透 (Ctrl+Alt+U 解锁)", L"鎖定懸浮窗滑鼠穿透 (Ctrl+Alt+U 解鎖)", L"Lock Overlay Click-Through (Ctrl+Alt+U)", L"クリック透過をロック (Ctrl+Alt+U)" },
        { L"滚轮 +%d", L"滾輪 +%d", L"+%d scroll", L"スクロール +%d" },
    };

    size_t idx = static_cast<size_t>(id);
    if (idx >= static_cast<size_t>(S::Count)) return L"";
    return kTable[idx][ActiveLangIndex() % 4];
}

// Localize process role badge strings produced by NtTelemetryCollector / ProcessGroupingEngine
std::wstring LocalizeRole(std::wstring_view role) {
    uint8_t lang = ActiveLangIndex();
    if (lang == 0 || role.empty()) return std::wstring(role);

    auto mapExact = [&](const wchar_t* zhCn, const wchar_t* zhTw, const wchar_t* enUs, const wchar_t* jaJp) -> const wchar_t* {
        if (role == zhCn) {
            if (lang == 1) return zhTw;
            if (lang == 2) return enUs;
            return jaJp;
        }
        return nullptr;
    };

    if (const wchar_t* r = mapExact(L"GPU 进程", L"GPU 處理程序", L"GPU Process", L"GPU プロセス")) return r;
    if (const wchar_t* r = mapExact(L"呈现器", L"轉譯器", L"Renderer", L"レンダラー")) return r;
    if (const wchar_t* r = mapExact(L"扩展呈现器", L"擴充轉譯器", L"Extension", L"拡張レンダラー")) return r;
    if (const wchar_t* r = mapExact(L"实用工具: 网络", L"公用程式: 網路", L"Utility: Network", L"ユーティリティ: ネットワーク")) return r;
    if (const wchar_t* r = mapExact(L"实用工具: 音频", L"公用程式: 音訊", L"Utility: Audio", L"ユーティリティ: オーディオ")) return r;
    if (const wchar_t* r = mapExact(L"实用工具: 存储", L"公用程式: 儲存", L"Utility: Storage", L"ユーティリティ: ストレージ")) return r;
    if (const wchar_t* r = mapExact(L"实用工具: 视频", L"公用程式: 視訊", L"Utility: Video", L"ユーティリティ: ビデオ")) return r;
    if (const wchar_t* r = mapExact(L"实用工具", L"公用程式", L"Utility", L"ユーティリティ")) return r;
    if (const wchar_t* r = mapExact(L"崩溃守护", L"當機守護", L"Crashpad", L"クラッシュ監視")) return r;
    if (const wchar_t* r = mapExact(L"插件进程", L"外掛處理程序", L"Plugin", L"プラグイン")) return r;
    if (const wchar_t* r = mapExact(L"代理宿主", L"代理宿主", L"Broker", L"ブローカー")) return r;
    if (const wchar_t* r = mapExact(L"主进程", L"主處理程序", L"Main", L"メイン")) return r;
    if (const wchar_t* r = mapExact(L"系统内核", L"系統核心", L"System Kernel", L"システムカーネル")) return r;
    if (const wchar_t* r = mapExact(L"无头终端宿主", L"無頭終端機宿主", L"Headless Console", L"ヘッドレス端末")) return r;
    if (const wchar_t* r = mapExact(L"终端控制台宿主", L"終端機主控台宿主", L"Console Host", L"コンソールホスト")) return r;
    if (const wchar_t* r = mapExact(L"运行时代理 (Broker)", L"執行階段代理 (Broker)", L"Runtime Broker", L"ランタイムブローカー")) return r;
    if (const wchar_t* r = mapExact(L"WebView2 主进程", L"WebView2 主處理程序", L"WebView2 Host", L"WebView2 ホスト")) return r;
    if (const wchar_t* r = mapExact(L"COM 代理宿主", L"COM 代理宿主", L"COM Surrogate", L"COM サロゲート")) return r;

    auto replacePrefix = [&](std::wstring_view pfx, const wchar_t* tw, const wchar_t* en, const wchar_t* ja) -> std::wstring {
        if (role.starts_with(pfx)) {
            const wchar_t* rep = (lang == 1) ? tw : (lang == 2 ? en : ja);
            return std::wstring(rep) + std::wstring(role.substr(pfx.size()));
        }
        return {};
    };

    if (auto s = replacePrefix(L"服务: ", L"服務: ", L"Service: ", L"サービス: "); !s.empty()) return s;
    if (auto s = replacePrefix(L"服务组: ", L"服務群組: ", L"Service Group: ", L"サービスグループ: "); !s.empty()) return s;
    if (auto s = replacePrefix(L"实用工具: ", L"公用程式: ", L"Utility: ", L"ユーティリティ: "); !s.empty()) return s;
    if (auto s = replacePrefix(L"COM 宿主: ", L"COM 宿主: ", L"COM Host: ", L"COM ホスト: "); !s.empty()) return s;
    if (auto s = replacePrefix(L"子进程: ", L"子處理程序: ", L"Child: ", L"子プロセス: "); !s.empty()) return s;

    return std::wstring(role);
}

} // namespace I18n
