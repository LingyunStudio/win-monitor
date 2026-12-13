# WinMonitor

[简体中文](../README.md) | **繁體中文** | [English](README.en.md) | [日本語](README.ja.md)

[![Release](https://img.shields.io/github/v/release/LingyunStudio/win-monitor?label=Release&color=1f2329)](https://github.com/LingyunStudio/win-monitor/releases/latest)
![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20x64-1f2329)
![Stack](https://img.shields.io/badge/C%2B%2B20-Win32%20%2F%20Direct2D-1f2329)

基於 **C++20 + Win32 + Direct2D / DirectWrite** 打造的輕量級高效能 Windows 系統資源監視器。零第三方框架相依，預設採用通透清爽的 **Porcelain 淺色介面 + 曜石黑克制互動配色**，主畫面穩態私用工作集記憶體約 **15 MB**，關閉至系統匣背景常駐僅 **< 1 MB**，開啟懸浮窗記憶體佔用約 **6 MB**。

![WinMonitor 主畫面與 3 種桌面懸浮窗樣式](images/winmonitor-showcase.png)

## 快速下載與使用

- 前往 **[GitHub Releases 最新版本](https://github.com/LingyunStudio/win-monitor/releases/latest)** 下載單一執行檔 `WinMonitor.exe`（約 685 KB）。
- **純綠色免安裝**：靜態連結執行階段，無需安裝 VC++ 或 .NET，任意 64 位元 Windows 10（1703+）/ Windows 11 電腦雙擊即可執行。
- **內建線上自動更新 + Release Notes**：自動透過系統代理（無代理時直連）檢查 GitHub Releases，支援目前版本與新版本對比、直接檢視更新日誌（Release Notes）與一鍵下載替換重啟，設定頁亦內建倉庫 Releases 網址一鍵開啟與複製。

---

## 介面預覽

| 效能 2×2 即時圖表（含多硬碟與 GPU） | 深色主題（午夜深藍） |
| :---: | :---: |
| ![WinMonitor 效能檢視](images/main-performance-light.png) | ![WinMonitor 深色主題](images/main-processes-dark.png) |

---

## 核心特色

### 1. 現代化工作管理員與 4 層智慧處理程序分組
- **4 層智慧歸因與分組**：自動依 UWP/MSIX `PackageFamilyName`、處理程序樹父子關係、宿主白名單隔離（`svchost.exe` / `dllhost.exe` / `conhost.exe` / `RuntimeBroker.exe` / `msedgewebview2.exe`）與同路徑執行檔彙整，並精準標註子處理程序角色（`主處理程序` / `GPU 處理程序` / `轉譯器` / `公用程式` / `服務` / `COM 宿主`）。
- **分組檢視 / 平鋪詳細一鍵切換**：支援依 CPU、私用工作集、硬碟 I/O、PID、執行緒數、控制代碼數、認可記憶體排序。
- **完整處理程序控制與安全保護**：右鍵支援設定優先順序、開關 Windows 11 **效率模式 (EcoQoS)**、暫停/繼續處理程序、開啟檔案位置、檔案內容、`Ctrl+N` 執行新工作；內建系統關鍵處理程序保護。
- **原生體驗搜尋框**：支援逗號分隔多詞檢索（如 `chrome, gpu`），完整支援滑鼠點擊定位、拖曳選取、連按兩下選詞、`Ctrl+A/C/X/V` 與方向鍵選區編輯。

### 2. 自訂 4 項核心指標與多硬碟 / GPU 即時監控
- **5 選 4 指標自由配置**：在 **設定 → 顯示與格式** 中可從 **處理器 CPU / 實體記憶體 / 硬碟吞吐 / 即時網速 / 顯示卡 GPU** 5 項指標任選 4 項展示，頂部 4 張 KPI 卡片與效能頁 2×2 大圖即時同步。
- **多顆實體硬碟分碟監控**：無需系統管理員權限，自動偵測所有實體硬碟（`PhysicalDrive0..15`）及對應磁碟機代號與型號，效能頁即時顯示每顆硬碟的獨立讀寫速率與活動負載條。
- **零額外常駐記憶體 GPU 與視訊記憶體監控**：啟動時短暫透過 DXGI 取得硬體顯示卡資訊後即刻卸載，穩態直接呼叫 `gdi32.dll` 內建 `D3DKMTQueryStatistics` 核心介面，即時取得與工作管理員同源的 GPU 使用率與全系統視訊記憶體用量。
- **按需載入服務與啟動項目**：僅於切換至 **服務** / **啟動項目** 分頁時動態查詢，離開後立即釋放記憶體；支援服務啟停/重啟與啟動項目一鍵啟用/停用。

### 3. 高可讀性深色透明桌面懸浮窗 & 釘選監控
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

```bat
build.bat
```

編譯產物位於 `build\WinMonitor.exe`（單一執行檔約 685 KB，靜態連結 CRT，無需安裝 VC++ 執行階段，任意 64 位元 Win10/11 電腦直接執行）。
