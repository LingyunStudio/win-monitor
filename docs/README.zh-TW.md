# WinMonitor

[简体中文](../README.md) | **繁體中文** | [English](README.en.md) | [日本語](README.ja.md)

[![Release](https://img.shields.io/github/v/release/LingyunStudio/win-monitor?label=Release&color=2456bd)](https://github.com/LingyunStudio/win-monitor/releases/latest)
![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20x64-1f2329)
![Stack](https://img.shields.io/badge/C%2B%2B20-Win32%20%2F%20Direct2D-1f2329)
[![MIT License](https://img.shields.io/badge/license-MIT-2456bd)](../LICENSE)

WinMonitor 是一款適用於 Windows 10 / 11 x64 的輕量原生系統監視器。依應用程式分組檢視 CPU、記憶體、硬碟 I/O 與即時網路連線，深入診斷處理程序模組/執行緒/控制代碼，將常用程式釘選至桌面懸浮窗，或錄製一段時間的資源變化並產生互動式圖表報告。

**[下載 WinMonitor.exe](https://github.com/LingyunStudio/win-monitor/releases/latest/download/WinMonitor.exe)** · x64 · 1,008.5 KiB · [v1.7.1 更新日誌](https://github.com/LingyunStudio/win-monitor/releases/tag/v1.7.1)

下載後按兩下即可執行，無需安裝。已使用舊版時，可在 **設定 → 一般** 中檢查更新。程式採用 C++20、Win32 與 Direct2D / DirectWrite 原生建置，無需另行安裝 VC++ 執行階段或 .NET。

## v1.7 介面一覽

**v1.7.1** 修正了高解析度螢幕上主視窗和處理程序詳細資料視窗的文字模糊問題。即使將 Windows 縮放比例設為 250%，兩個視窗也會依實際像素繪製。

v1.7.0 帶來全新左側可摺疊導覽列、Windows 11 風格分核心效能檢視、即時網路連線監控、處理程序詳情診斷視窗、自繪 Direct2D 右鍵選單與系統匣懸停預覽卡，並全面最佳化啟動速度、檔案體積與記憶體佔用。

| 處理程序分組樹（淺瓷白） | 處理程序分組樹（午夜深藍） |
| :---: | :---: |
| ![處理程序分組樹（淺瓷白）](images/main-processes-light.png) | ![處理程序分組樹（午夜深藍）](images/main-processes-dark.png) |

| Win11 風格分核心效能檢視（淺色） | 效能檢視（午夜深藍） |
| :---: | :---: |
| ![Win11 風格分核心效能檢視（淺色）](images/main-performance-light.png) | ![效能檢視（午夜深藍）](images/main-performance-dark.png) |

| 即時網路連線監控 | 處理程序詳情診斷（模組 / 執行緒 / 控制代碼 / 網路） |
| :---: | :---: |
| ![即時網路連線監控](images/main-network-light.png) | ![處理程序詳情診斷](images/inspector-modules-light.png) |

## 錄製應用程式資源用量

1. 開啟 **錄製 → 選擇軟體**，勾選最多 8 個應用程式，按 **完成選擇**；也可用 **匯入釘選** 加入懸浮窗中的應用程式，或在處理程序頁右鍵選擇「立即錄製此應用」。
2. 選擇取樣間隔（0.5、1、2 或 5 秒）與時長，按 **開始錄製**。錄製期間可隨時暫停與繼續。
3. 按 **停止並產生** 或等候計時結束。在圖表上移動滑鼠即可對照同一時間各程式的 CPU、記憶體與磁碟 I/O，開啟 **系統基線** 即可比較整機負載。
4. 開啟 **自動儲存** 後，錄製結束會自動產生互動式 HTML 報告與 PNG 圖表，亦可匯出 CSV。報告預設儲存於 `%USERPROFILE%\Documents\WinMonitor Reports`。

**歷史記錄** 保留本次執行期間最近 12 次完成的錄製；若需長期留存，請在結束前儲存報告。

![錄製頁面範例，使用示範資料](images/recorder-light.png)

## 核心特色

### 1. 現代化工作管理員與 4 層智慧處理程序分組
- **4 層智慧歸因與分組**：自動依 UWP/MSIX `PackageFamilyName`、處理程序樹父子關係、宿主隔離（`svchost.exe` / `dllhost.exe` / `conhost.exe` / `RuntimeBroker.exe` / `msedgewebview2.exe`）與同路徑執行檔彙整，精準標註子處理程序角色與 WebView2 宿主歸屬。
- **分組檢視 / 平鋪詳細 & 自由調整欄寬**：支援依 CPU、記憶體、硬碟 I/O、PID、執行緒數、控制代碼數、認可記憶體排序；視窗與全螢幕下皆可自由拖曳任意表頭分隔線調整欄寬（連按兩下分隔線即可重置），左側導覽列支援拖曳寬度與摺疊為圖示欄。
- **處理程序詳情診斷視窗**：點選「詳情」或從右鍵選單開啟，可按需檢視已載入模組（DLL 基址/大小/路徑）、即時執行緒（TID、單執行緒 CPU%、優先順序與狀態）、控制代碼與該處理程序的網路連線，關閉即釋放診斷記憶體。
- **完整處理程序控制與自繪主題選單**：全新 Direct2D 主題化右鍵選單，支援設定優先順序、開關 Windows 11 **效率模式 (EcoQoS)**、暫停/繼續處理程序、開啟檔案位置、檔案內容、`Ctrl+N` 執行新工作與系統關鍵處理程序保護。

### 2. Win11 風格效能檢視、即時網路連線與按需服務管理
- **分核心效能檢視與多硬體遙測**：左側裝置縮圖導軌即時預覽 CPU、記憶體、多顆實體硬碟、網路卡與 GPU 曲線；支援 CPU 邏輯處理器分核心網格與整體利用率切換、記憶體組成與核心集區明細、分碟讀寫與回應時間，以及基於 `D3DKMTQueryStatistics` 的零額外常駐記憶體 GPU/視訊記憶體監控。
- **5 選 4 頂部指標自由配置**：在 **設定 → 監控與表格** 中可從 **處理器 CPU / 實體記憶體 / 硬碟吞吐 / 即時網速 / 顯示卡 GPU** 任選 4 項顯示，點擊指標卡即可快捷排序。
- **即時網路連線頁**：檢視全部 TCP / TCPv6 / UDP / UDPv6 活動連線與監聽連接埠，支援狀態與通訊協定篩選及搜尋，一鍵定位至對應處理程序或複製端點位址。
- **按需載入服務與啟動項目**：僅於切換至 **服務** / **啟動項目** 分頁時查詢，離開後立即釋放記憶體；支援服務啟停/重啟與啟動項目一鍵啟用/停用。

### 3. 桌面懸浮窗、釘選監控與系統匣懸停預覽

| 標準卡片 | 緊湊橫條 | 精簡卡片 | 系統匣懸停速覽卡 |
| :---: | :---: | :---: | :---: |
| ![標準卡片](images/overlay-dark-glass.png) | ![緊湊橫條](images/overlay-compact-bar.png) | ![精簡卡片](images/overlay-mini-clean.png) | ![系統匣懸停速覽卡](images/tray-popup-light.png) |

- **每像素 Alpha 預乘渲染 & 多種樣式版面**：提供 **深色透明（預設）**、**極暗通透**、**跟隨主題**、**淺色透明** 4 種樣式與 **標準卡片**、**精簡橫條**、**迷你卡片** 3 種版面，支援不透明度（`35%–100%`）、寬度（`70%–140%` 或直接拖曳左右邊緣）、圓角與字型縮放調整。
- **釘選監控、多螢幕全螢幕自動隱藏 & 貼邊錨定**：點擊左側圖釘圖示即可將應用程式分組釘選至懸浮窗，即時彙總整棵處理程序樹的 CPU 與記憶體用量；支援滑鼠穿透（`Ctrl+Alt+U` 解鎖）、多螢幕獨立全螢幕隱藏、靠邊錨定與重啟自動恢復狀態。
- **系統匣懸停速覽卡**：滑鼠停留於系統匣圖示上方即彈出主題化 Direct2D 卡片，即時檢視 CPU、記憶體與即時下載/上傳網速。

### 4. 原生多語言、極省記憶體駐留與線上自動更新
- **4 語言即時熱切換**：內建 **自動跟隨系統 / 简体中文 / 繁體中文 / English / 日本語**，無需重啟即可全域切換。
- **靜默開機自啟 & 系統匣 `< 1 MB` 常駐**：開啟「開機自動啟動」後靜默駐留系統匣並恢復上次懸浮窗狀態；關閉視窗預設縮入系統匣並深度釋放渲染表面與快取（常駐記憶體 `< 1 MB`），設定儲存於 `%LOCALAPPDATA%\WinMonitor\settings.ini`。
- **GitHub 線上自動更新**：延遲載入 WinHTTP，優先使用系統代理並支援自動直連回退；內建主題化 Release Notes 視窗展示版本對比與更新日誌，具備 HTTPS 網域白名單、x64 PE 完整性校驗與原子自動替換重啟。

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
| `Esc` | 清空搜尋框或退出設定頁面 |

---

## 編譯與執行

環境需求：Windows 10 / 11 (x64)、CMake 3.20+、MSVC (Visual Studio Build Tools, C++20)。

請在 **x64 Native Tools Command Prompt for VS** 中執行下列指令。如使用 `build.bat`，請先將 Visual Studio 與 CMake 路徑改為本機安裝路徑。

```bat
cmake -S . -B build -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

編譯產物位於 `build\WinMonitor.exe`（單一執行檔約 1,008.5 KiB，使用 Windows 10/11 系統內建 Universal CRT，無需安裝 VC++ 執行階段或 .NET，任意 64 位元 Win10/11 電腦直接執行）。

## 授權條款

WinMonitor 採用 [MIT 授權條款](../LICENSE) 發布。

Copyright (c) 2026 LingyunStudio
