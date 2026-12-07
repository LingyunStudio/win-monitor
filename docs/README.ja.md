# WinMonitor

[简体中文](../README.md) | [繁體中文](README.zh-TW.md) | [English](README.en.md) | **日本語**

[![Release](https://img.shields.io/github/v/release/LingyunStudio/win-monitor?label=Release&color=1f2329)](https://github.com/LingyunStudio/win-monitor/releases/latest)
![Platform](https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20x64-1f2329)
![Stack](https://img.shields.io/badge/C%2B%2B20-Win32%20%2F%20Direct2D-1f2329)
[![LINUX DO](https://img.shields.io/badge/LINUX_DO-Community-blue?style=flat-square)](https://linux.do)
**C++20 + Win32 + Direct2D / DirectWrite** のみで構築された、超軽量・高性能な Windows システムリソースモニターです。外部フレームワーク不使用、落ち着いた **ポーセリンライト + オブシディアンブラック** のネイティブ UI を採用し、メイン画面表示時のプライベートワーキングセットは約 **15 MB**、タスクトレイ格納時は **1 MB 未満**、デスクトップオーバーレイ表示時でも約 **6 MB** で常駐します。

![WinMonitor デスクトップオーバーレイ一覧](https://cdn.jsdelivr.net/gh/LingyunStudio/LingyunImg@master/2026/12/upgit_20261208_1796661468.png)

## ダウンロード

- **[GitHub Releases 最新版](https://github.com/LingyunStudio/win-monitor/releases/latest)** から `WinMonitor.exe`（約 880 KB）をダウンロードしてください。
- **依存関係ゼロのポータブル版**：CRT 静的リンク済みのため、VC++ 再頒布可能パッケージや .NET は不要です。64 ビット Windows 10 (1703+) / Windows 11 でそのまま実行できます。
- **自動アップデート内蔵**：システムプロキシ優先（未設定時は直接接続）で GitHub Releases からワンクリック更新できます。

---

## 主な機能

### 1. モダンタスクマネージャーと 4 層インテリジェントプロセス分類
- **4 層グループ化エンジン**：UWP/MSIX の `PackageFamilyName`、親子プロセスツリー、システムホスト分離（`svchost.exe` / `dllhost.exe` / `conhost.exe` / `RuntimeBroker.exe` / `msedgewebview2.exe`）、実行ファイルパスによって自動分類し、子プロセスの役割（`メイン` / `GPU プロセス` / `レンダラー` / `ユーティリティ` / `サービス` / `COM ホスト`）を明示します。
- **グループ表示 / フラット表示のワンクリック切替**：CPU、メモリ（プライベートワーキングセット）、ディスク I/O、PID、スレッド数、ハンドル数、コミットサイズでの並べ替えに対応。
- **高度なプロセス制御と安全保護**：右クリックから優先度変更、Windows 11 **効率モード (EcoQoS)**、プロセスの一時停止/再開、ファイルの場所を開く、プロパティ、`Ctrl+N` 新しいタスクを実行が可能。重要システムプロセスは誤終了から保護されます。
- **ネイティブ操作感の検索ボックス**：カンマ区切り複数キーワード検索（例：`chrome, gpu`）に対応し、マウスドラッグ選択、ダブルクリック単語選択、`Ctrl+A/C/X/V`、矢印キー選択を完全サポート。

### 2. 5 項目から 4 項目を自由に選べる監視指標・マルチドライブ & GPU 対応
- **表示指標のカスタマイズ**：**設定 → 表示と形式** で **CPU / メモリ / ストレージ / ネットワーク / GPU** の 5 指標から任意の 4 つを選択可能。上部 KPI カードとパフォーマンス画面の 2×2 グラフに即時反映されます。
- **複数物理ドライブの個別監視**：管理者権限不要で接続済みの全物理ドライブ（`PhysicalDrive0..15`）とドライブ文字・モデル名を自動検出し、パフォーマンス画面でドライブごとの読込/書込速度と稼働バーを表示します。
- **常駐メモリ増加ゼロの GPU & VRAM 監視**：起動時のみ DXGI でハードウェア GPU 情報を取得して即座に DLL を解放し、定常監視は `gdi32.dll` の `D3DKMTQueryStatistics` カーネル API でタスクマネージャー同等の GPU 使用率とシステム全体の VRAM 使用量を取得します。
- **オンデマンドのサービス / スタートアップ管理**：該当タブを開いた時のみ取得し、タブ移動時にメモリを解放。サービスの開始/停止/再起動およびスタートアップの有効/無効切替に対応。

### 3. 高視認性ダーク透過オーバーレイ & ピン留め監視
- **ピクセル単位アルファ合成（`UpdateLayeredWindow`）**：**ダーク透過（標準）**・**極暗 HUD**・**テーマ連動**・**ライト透過** の 4 スタイルと **標準カード**・**コンパクトバー**・**ミニカード** の 3 レイアウトを搭載。不透明度 `35%–100%` のリアルタイムプレビュー調整とクリック透過モード（`Ctrl+Alt+U` で解除）に対応。
- **ピン留め監視**：プロセス左側のピンアイコンをクリックすると、アプリグループ全体の CPU・メモリ合算値をオーバーレイに常時表示できます。

### 4. 多言語リアルタイム切替 & 超省メモリトレイ常駐
- **4 言語ホットスイッチ**：**自動（システム連動）/ 简体中文 / 繁體中文 / English / 日本語** を再起動なしで即時切替。
- **トレイ格納による極小メモリ**：右上の閉じるボタンで標準ではタスクトレイに格納され、Direct2D サーフェスと一時バッファを解放して **1 MB 未満** で待機します。設定は `%LOCALAPPDATA%\WinMonitor\settings.ini` に自動保存されます。
- **GitHub オンライン自動更新（システムプロキシ優先 + 直接接続フォールバック）**：遅延読み込みの WinHTTP により、Windows のシステムプロキシを優先して GitHub Releases から更新を確認・ダウンロードし、プロキシ未設定時は自動で直接接続します。HTTPS・GitHub ドメイン検証、x64 PE 検証、アトミック置換再起動に対応。

---

## ショートカットキー

| キー | 機能 |
| :--- | :--- |
| `Ctrl + Alt + O` | オーバーレイの表示 / 非表示（グローバル） |
| `Ctrl + Alt + U` | オーバーレイのクリック透過解除（グローバル） |
| `Ctrl + F` | 検索ボックスにフォーカスして全選択 |
| `Ctrl + N` | 「新しいタスクを実行」ダイアログを開く |
| `F5` | 現在のビューを即時更新 |
| `Delete` | 選択中のプロセス / グループを終了 |
| `Esc` | 検索クリアまたは設定画面を閉じる |

---

## ビルドと実行

動作環境：Windows 10 / 11 (x64)、CMake 3.20+、MSVC (Visual Studio Build Tools, C++20)。

```bat
build.bat
```

ビルド成果物：`build\WinMonitor.exe`（単一実行ファイル約 880 KB、CRT 静的リンク済み・VC++ 再頒布可能パッケージ不要で 64 ビット Windows 10/11 ですぐに動作）。
