# WinMonitor

[简体中文](../README.md) | **繁體中文** | [English](README.en.md) | [日本語](README.ja.md)

[![Release](https://img.shields.io/github/v/release/LingyunStudio/win-monitor?label=Release&color=2456bd)](https://github.com/LingyunStudio/win-monitor/releases/latest)
![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20x64-1f2329)
![Stack](https://img.shields.io/badge/C%2B%2B20-Win32%20%2F%20Direct2D-1f2329)
[![MIT License](https://img.shields.io/badge/license-MIT-2456bd)](../LICENSE)

輕量的 Windows 10 / 11 x64 系統監視器。依應用程式查看 CPU、記憶體和磁碟用量，將常用程式釘選到桌面，或錄製一段時間的資源變化，找出系統變慢時的用量尖峰。

**[下載 WinMonitor.exe](https://github.com/LingyunStudio/win-monitor/releases/latest/download/WinMonitor.exe)** · x64 · 885 KiB · [v1.6.0 更新日誌](https://github.com/LingyunStudio/win-monitor/releases/tag/v1.6.0)

下載後按兩下即可執行，無需安裝。已使用舊版的使用者可在 **設定 → 一般** 檢查更新。程式採用 C++20、Win32 和 Direct2D / DirectWrite，無需另行安裝 VC++ 執行階段或 .NET。

## 使用 v1.6.0 錄製應用程式的資源用量

1. 開啟 **錄製 → 選擇軟體**，勾選最多 8 個應用程式，按 **完成選擇**。也可以用 **匯入釘選** 加入懸浮窗中的應用程式。
2. 選擇取樣間隔（0.5、1、2 或 5 秒），按 **開始錄製**。例如，設定錄製 5 分鐘、每秒取樣一次，再重現造成延遲的操作。錄製期間可以暫停與繼續。
3. 按 **停止並產生** 或等候計時結束。在圖表上移動滑鼠，對照同一時間各程式的 CPU、私用工作集及磁碟 I/O。開啟 **系統基線** 即可比較整台電腦的負載。
4. 開啟 **自動儲存** 後，錄製結束時會產生互動式 HTML 報告及 PNG 圖片。按 **報告目錄** 查看檔案，或選擇 **匯出 CSV** 分析取樣資料。 報告預設儲存於 `%USERPROFILE%\Documents\WinMonitor Reports`。

**歷史記錄** 僅保留本次執行期間最近 12 次完成的錄製。若要長期保留，請在結束程式前儲存報告。

![錄製頁面範例，使用示範資料](images/recorder-light.png)

## 即時監控與處理程序排序

頂部監控列與 **效能** 頁面共用四項指標。按一下 CPU、記憶體或硬碟指標即可依該項目排序。長條以目前篩選結果中的最大值為基準，方便比較各處理程序的相對用量。

| 淺色主題 · CPU、記憶體、硬碟與 GPU | 午夜深藍 · 網路下載與上傳 |
| :---: | :---: |
| ![淺色主題 · CPU、記憶體、硬碟與 GPU](images/main-performance-light.png) | ![午夜深藍 · 網路下載與上傳](images/main-performance-dark.png) |

## 核心特色

### 1. 現代化工作管理員與 4 層智慧處理程序分組
- **4 層智慧歸因與分組**：自動依 UWP/MSIX `PackageFamilyName`、處理程序樹父子關係、宿主白名單隔離（`svchost.exe` / `dllhost.exe` / `conhost.exe` / `RuntimeBroker.exe` / `msedgewebview2.exe`）與同路徑執行檔彙整，並精準標註子處理程序角色（`主處理程序` / `GPU 處理程序` / `轉譯器` / `公用程式` / `服務` / `COM 宿主`）。
- **分組檢視 / 平鋪詳細一鍵切換**：支援依 CPU、私用工作集、硬碟 I/O、PID、執行緒數、控制代碼數、認可記憶體排序。
- **完整處理程序控制與安全保護**：右鍵支援設定優先順序、開關 Windows 11 **效率模式 (EcoQoS)**、暫停/繼續處理程序、開啟檔案位置、檔案內容、`Ctrl+N` 執行新工作；內建系統關鍵處理程序保護。
- **原生體驗搜尋框**：支援逗號分隔多詞檢索（如 `chrome, gpu`），完整支援滑鼠點擊定位、拖曳選取、連按兩下選詞、`Ctrl+A/C/X/V` 與方向鍵選區編輯。

### 2. 自訂 4 項核心指標與多硬碟 / GPU 即時監控
- **5 選 4 指標自由配置**：在 **設定 → 顯示與格式** 中可從 **處理器 CPU / 實體記憶體 / 硬碟吞吐 / 即時網速 / 顯示卡 GPU** 5 項指標任選 4 項展示，頂部監控列與效能頁 2×2 大圖即時同步。
- **多顆實體硬碟分碟監控**：無需系統管理員權限，自動偵測所有實體硬碟（`PhysicalDrive0..15`）及對應磁碟機代號與型號，效能頁即時顯示每顆硬碟的獨立讀寫速率與活動負載條。
- **零額外常駐記憶體 GPU 與視訊記憶體監控**：啟動時短暫透過 DXGI 取得硬體顯示卡資訊後即刻卸載，穩態直接呼叫 `gdi32.dll` 內建 `D3DKMTQueryStatistics` 核心介面，即時取得與工作管理員同源的 GPU 使用率與全系統視訊記憶體用量。
- **按需載入服務與啟動項目**：僅於切換至 **服務** / **啟動項目** 分頁時動態查詢，離開後立即釋放記憶體；支援服務啟停/重啟與啟動項目一鍵啟用/停用。

### 3. 高可讀性深色透明桌面懸浮窗 & 釘選監控

| 標準卡片 | 緊湊橫條 | 精簡卡片 |
| :---: | :---: | :---: |
| ![標準卡片](images/overlay-dark-glass.png) | ![緊湊橫條](images/overlay-compact-bar.png) | ![精簡卡片](images/overlay-mini-clean.png) |

- **每像素 Alpha 預乘渲染 & 3 種版面**：提供 **深色透明（預設）**、**極暗通透**、**跟隨主題**、**淺色透明** 4 種樣式與 **標準卡片**、**精簡橫條**、**迷你卡片（無標題直式極簡膠囊，滑鼠懸停浮現操作列）** 3 種版面，`35%–100%` 不透明度即時預覽微調。
- **視窗寬度自由調整 & 貼邊智慧錨定**：可透過設定頁滑桿（`70%–140%`）或**直接拖曳懸浮窗左右邊緣**縮放寬度；貼近螢幕右側或底側時，鎖定穿透或調整寬度會自動維持貼邊不位移。
- **釘選監控、多螢幕全螢幕自動隱藏 & 狀態記憶**：點擊左側圖釘圖示即可將應用程式分組釘選至懸浮窗，即時彙總整棵處理程序樹的 CPU 與私用工作集記憶體；支援滑鼠點擊穿透（`Ctrl+Alt+U` 解鎖）、多螢幕獨立全螢幕自動隱藏，並自動記憶懸浮窗開啟狀態於重啟時恢復。

### 4. 原生多語言、靜默開機自啟與系統匣極省記憶體常駐
- **4 語言即時熱切換**：內建 **自動跟隨系統 / 简体中文 / 繁體中文 / English / 日本語**，無需重新啟動即可全域切換。
- **可選開機自啟 & 系統匣極省記憶體常駐**：支援在 **設定 → 一般** 中開啟「開機自動啟動」（開機靜默駐留系統匣、不彈出主畫面，並自動恢復懸浮窗狀態）；點擊右上角關閉按鈕預設縮入系統匣並深度釋放渲染與處理程序快取（常駐私用工作集 `< 1 MB`），設定自動儲存於 `%LOCALAPPDATA%\WinMonitor\settings.ini`。
- **GitHub 線上自動更新（版本對比 + Release Notes + 優先系統代理）**：內建延遲載入的 WinHTTP 更新器，優先使用電腦系統代理連線 GitHub Releases，無代理或代理異常時自動直連；清晰展示目前版本與目標版本對比並內建顯示 Release Notes 更新日誌，具備 HTTPS 網域白名單、x64 PE 完整性校驗與原子自動替換重啟，並於設定頁提供 Releases 網址一鍵開啟與複製。

---

## 快速鍵一覽

| 快速鍵 | 功能 |
| :--- | :--- |
| `Ctrl + Alt + O` | 顯示 / 隱藏桌面懸浮窗（全域快速鍵） |
| `Ctrl + Alt + U` | 解除懸浮窗滑鼠點擊穿透（全域快速鍵） |
| `Ctrl + F` | 聚焦並全選搜尋框 |
| `Ctrl + N` | 開啟「執行新工作」對話方塊 |
| `F5` | 立即重新整理目前檢視 |
| `Delete` | 結束選取的處理程序 / 分組 |
| `Esc` | 清空搜尋框或返回主畫面 |

---

## 編譯與執行

環境需求：Windows 10 / 11 (x64)、CMake 3.20+、MSVC (Visual Studio Build Tools, C++20)。

請在 **x64 Native Tools Command Prompt for VS** 中執行下列指令。如使用 `build.bat`，請先將 Visual Studio 與 CMake 路徑改為本機安裝路徑。

```bat
cmake -S . -B build -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

編譯產物位於 `build\WinMonitor.exe`（單一執行檔約 885 KiB，靜態連結 CRT，無需安裝 VC++ 執行階段，任意 64 位元 Win10/11 電腦直接執行）。

## 授權條款

WinMonitor 採用 [MIT 授權條款](../LICENSE) 發布。

Copyright (c) 2026 LingyunStudio
