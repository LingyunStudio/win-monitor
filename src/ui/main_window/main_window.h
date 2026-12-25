#pragma once

#include "core/common.h"
#include "core/updater.h"
#include "telemetry/nt_queries.h"
#include "telemetry/process_grouper.h"
#include "telemetry/resource_recorder.h"
#include "ui/icon_cache.h"
#include "ui/tray_popup.h"
#include "ui/overlay/overlay_window.h"
#include "ui/main_window/release_notes_dialog.h"
#include <shellapi.h>

enum class MainTab : uint8_t {
    Processes = 0,
    Performance = 1,
    Services = 2,
    Startup = 3,
    Recorder = 4
};

enum class ServiceSortColumn : uint8_t {
    Name = 0,
    Description = 1,
    Pid = 2,
    Status = 3
};

enum class StartupSortColumn : uint8_t {
    Name = 0,
    Command = 1,
    Scope = 2,
    Status = 3
};

class MainWindow {
public:
    MainWindow();
    ~MainWindow();

    bool Create(HINSTANCE hInst, int nCmdShow, bool startInTray = false);
    int  RunMessageLoop();
    bool GeneratePreviewBitmaps(const std::wstring& outDir);

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    bool InitDirect2D();
    bool CreateTextFormats();
    bool EnsureRenderTarget();
    void DiscardDeviceResources(bool trimWorkingSet = false);
    void ApplyWindowChromeAndTopmost();
    void ApplySettingsToAll(bool persist = true);
    void SyncRefreshTimer();
    static void OptimizeProcessHeaps() noexcept;

    void RefreshTelemetry(bool forceFull = false);
    void RebuildRowsOnly();
    void SwitchTab(MainTab tab);
    void RefreshServicesData();
    void RefreshStartupData();
    void ReleaseSecondaryTabData();
    void ClampScrollOffset();
    void EnsureSelectedRowVisible();
    void SaveMainWindowPlacement();
    void InvalidateSearchBox();
    void SortFilteredServices();
    void SortFilteredStartupApps();
    float MeasureTextWidthDip(std::wstring_view text, IDWriteTextFormat* fmt, float maxW) const;
    void UpdateHoverTooltipState(float mx, float my);
    void RenderTooltip(float W, float H);
    int  HitTestColumnDivider(float mx, float my) const noexcept;
    void BeginColumnDividerDrag(int divIdx, float mx);
    void UpdateColumnDividerDrag(float mx);
    void ResetActiveTableColumnWidths();
    float ResolveEffectiveSidebarWidth(float winW) const noexcept;
    void DrawActiveColumnDividerOverlay(const D2D1_RECT_F& hdrRc, const D2D1_RECT_F& bodyRc, const float* divXs, int divCount);

    // Rendering
    void Render();
    void DrawAllToCurrentTarget();
    void RenderSidebar(float railW, float topY, float H, bool compact);
    void RenderListActions(const D2D1_RECT_F& bar);
    void RenderSearchBox(const D2D1_RECT_F& box);
    void RenderNavToolbar(float contentL, float W, float barY, float barH);
    void RenderTopCards(float contentL, float W, float topY, float cardH);
    void RenderProcessTable(float contentL, float W, float tableTop, float tableBottom);
    void RenderPerformanceView(float contentL, float W, float viewTop, float viewBottom);
    void RenderServicesView(float contentL, float W, float viewTop, float viewBottom);
    void RenderStartupView(float contentL, float W, float viewTop, float viewBottom);
    void RenderRecorderView(float contentL, float W, float viewTop, float viewBottom);
    void RenderStatusBar(float contentL, float W, float barTop, float H);
    void RenderSettingsPage(float contentL, float W, float topY, float bottomY);
    void DrawTableCardShell(const D2D1_RECT_F& rcContainer, float hdrH, bool drawShadow = false);
    void DrawVerticalScrollbar();
    void OpenSettingsPage(int category = -1, bool scrollToBottom = false);
    void CloseSettingsPage();
    void OpenReleaseNotesDialog();

    // Resource Recorder & Auto-Chart Actions
    bool HandleRecorderMouseDown(float mx, float my);
    bool HandleRecorderMouseMove(float mx, float my);
    bool HandleRecorderMouseWheel(int delta, float mx, float my);
    void StartRecordingFlow();
    void StopRecordingFlow(bool fromAutoComplete = false);
    void AutoExportCompletedSession(RecordingSession& sess);
    void ExportViewedSessionHtml(bool openAfter = true);
    void ExportViewedSessionPng(bool promptSaveAs = true);
    void ExportViewedSessionCsv();
    void OpenReportsDirectory();
    void ShowRecorderHistoryMenu(float dipX, float dipY);
    void QuickRecordGroup(const std::wstring& groupKey, const std::wstring& displayName, const std::wstring& iconExePath);
    void ToggleSelectedRowRecordTarget();
    void ToggleRecordFromOverlay();
    void SyncOverlayRecordingState();
    void ShowTrayRecordingCompletedBalloon(const RecordingSession& sess);

    void DrawSparkline(
        const D2D1_RECT_F& rc,
        const std::array<float, 60>& history,
        size_t headIdx,
        float maxScale,
        const D2D1_COLOR_F& color,
        float fillAlpha = 0.20f);

    float DrawDualSparkline(
        const D2D1_RECT_F& rc,
        const std::array<float, 60>& histA,
        const std::array<float, 60>& histB,
        size_t headIdx,
        const D2D1_COLOR_F& colA,
        const D2D1_COLOR_F& colB);

    // Actions
    void ToggleTheme();
    void CycleRefreshRate();
    void ToggleOverlayWithFreshData();
    void RestoreFromTray();
    void MinimizeToTray();
    void RunNewTaskDialog();
    void TerminateTargetsWithConfirm(
        bool entireGroupTree,
        const std::wstring& displayName,
        const std::vector<std::pair<uint32_t, std::wstring>>& targets);
    void TerminateSelectedRow(bool entireGroupTree);
    bool IsSelectedRowExplorer() const noexcept;
    void RestartSelectedExplorer();
    void RestartExplorerAsync(std::vector<uint32_t> targetPids);
    void RestartServicesAsync(std::vector<std::wstring> serviceNames);
    void OpenFileLocationPath(const std::wstring& path);
    void OpenFilePropertiesPath(const std::wstring& path);
    void OpenSelectedFileLocation();
    void OpenSelectedFileProperties();
    void CopySelectedRowInfo();
    void ShowRowContextMenu(int screenX, int screenY, int rowIdx);
    void ShowServiceContextMenu(int screenX, int screenY, int svcIdx);
    void ShowStartupContextMenu(int screenX, int screenY, int appIdx);
    void ToggleSelectedServiceRunning();
    void ToggleSelectedStartupEnabled();
    void OpenSelectedStartupLocation();
    void ShowTrayContextMenu();
    void EnsureTrayIcon();
    void RecreateTrayIconAfterExplorerRestart();
    bool GetTrayIconScreenRect(RECT& outRect) const noexcept;
    bool IsCursorOverTrayIcon() const noexcept;
    TrayPopupData BuildTrayPopupData() const noexcept;
    void ShowTrayPopup();
    void HideTrayPopup();
    void UpdateTrayTooltip(bool force = false);
    std::wstring FormatTrayTooltip() const;
    void RemoveTrayIcon();

    // Settings Drawer Interaction
    bool HandleSettingsMouseDown(float mx, float my);
    void UpdateOpacityFromMouseX(float mx);
    void UpdateWidthScaleFromMouseX(float mx);
    void UpdateCornerRadiusFromMouseX(float mx);
    void UpdateFontScaleFromMouseX(float mx);

    float GroupRowH() const noexcept { return settings_.compactTableRows ? 30.0f : 36.0f; }
    float ChildRowH() const noexcept { return settings_.compactTableRows ? 24.0f : 29.0f; }
    float SecRowH()   const noexcept { return settings_.compactTableRows ? 28.0f : 34.0f; }

    // Native-feel Search Box Text Editing & Selection
    ComPtr<IDWriteTextLayout> CreateSearchTextLayout() const;
    D2D1_RECT_F GetSearchTextRect() const noexcept;
    size_t HitTestSearchTextIndex(float dipX) const;
    void EnsureSearchCaretVisible();
    bool HasSearchSelection() const noexcept { return searchCaret_ != searchSelAnchor_; }
    void ClearSearchSelectionToCaret() noexcept { searchSelAnchor_ = searchCaret_; }
    void DeleteSearchSelection();
    void ReplaceSearchSelection(std::wstring_view insertText);
    void SelectSearchWordAt(size_t idx);
    void CopySearchSelectionToClipboard();
    void ResetCaretBlink();

    // Dashboard 4-of-5 Metric Selection Helper
    bool IsMetricSelected(MetricKind kind) const noexcept;
    void ToggleDashboardMetric(MetricKind kind);
    void FinalizeDashboardMetricSelection();

private:
    HINSTANCE hInst_ = nullptr;
    HWND hwnd_ = nullptr;

    ComPtr<ID2D1Factory> d2dFactory_;
    ComPtr<IDWriteFactory> dwriteFactory_;
    ComPtr<ID2D1HwndRenderTarget> hwndRt_;
    ID2D1RenderTarget* rt_ = nullptr;
    ComPtr<ID2D1SolidColorBrush> brush_;
    ComPtr<ID2D1StrokeStyle> roundStroke_;

    ComPtr<IDWriteTextFormat> fmtPageTitle_;
    ComPtr<IDWriteTextFormat> fmtNav_;
    ComPtr<IDWriteTextFormat> fmtCardTitle_;
    ComPtr<IDWriteTextFormat> fmtCardValue_;
    ComPtr<IDWriteTextFormat> fmtCardSub_;
    ComPtr<IDWriteTextFormat> fmtColHeader_;
    ComPtr<IDWriteTextFormat> fmtGroupName_;
    ComPtr<IDWriteTextFormat> fmtChildName_;
    ComPtr<IDWriteTextFormat> fmtMetric_;
    ComPtr<IDWriteTextFormat> fmtBadge_;

    IconBitmapCache iconCache_;
    AppSettings settings_{};
    ThemePalette theme_ = ThemePalette::Light(); // Default Light Mode!

    NtTelemetryCollector collector_;
    ProcessGroupingEngine grouper_;
    ResourceRecorder recorder_;
    OverlayWindow overlay_;

    std::vector<RawProcessSample> rawProcs_;
    SystemSnapshot sysSnap_{};
    std::vector<FlatTableRow> flatRows_;
    std::vector<WatchedAppItem> watchedSnapshots_;

    // Lazy-loaded Task Manager secondary tabs (0 KB when inactive!)
    std::vector<WindowsServiceItem> services_;
    std::vector<size_t> filteredServiceIndices_;
    std::vector<StartupAppItem> startupApps_;
    std::vector<size_t> filteredStartupIndices_;

    std::array<float, 60> histCpu_{};
    std::array<float, 60> histMem_{};
    std::array<float, 60> histDiskRead_{};
    std::array<float, 60> histDiskWrite_{};
    std::array<float, 60> histNetDown_{};
    std::array<float, 60> histNetUp_{};
    std::array<float, 60> histDiskTotal_{};
    std::array<float, 60> histNetTotal_{};
    std::array<float, 60> histGpu_{};
    size_t histHead_ = 0;
    uint32_t tickCounter_ = 0;

    MainTab activeTab_ = MainTab::Processes;
    SortColumn sortCol_ = SortColumn::Memory;
    bool sortDesc_ = true;
    ServiceSortColumn svcSortCol_ = ServiceSortColumn::Status;
    bool svcSortDesc_ = true;
    StartupSortColumn stSortCol_ = StartupSortColumn::Status;
    bool stSortDesc_ = true;
    bool onlyWatchedFilter_ = false;
    bool allExpanded_ = false;
    uint8_t activeFontLangIdx_ = 0xFF;

    std::unordered_set<uint32_t> ecoPids_;
    std::unordered_set<uint32_t> suspendedPids_;

    std::wstring searchText_;
    bool   searchFocused_ = false;
    size_t searchCaret_ = 0;
    size_t searchSelAnchor_ = 0;
    bool   draggingSearchSel_ = false;
    float  searchScrollX_ = 0.0f;
    bool   caretVisible_ = true;

    // Pending 5-pick-4 metric bitmask while user is toggling in Settings (bit 0..4)
    uint8_t metricEditMask_ = 0x0F; // default bits 0,1,2,3 (CPU, Mem, Disk, Net)

    float scrollY_ = 0.0f;
    float maxScrollY_ = 0.0f;
    bool draggingScrollbar_ = false;
    float scrollbarDragStartMouseY_ = 0.0f;
    float scrollbarDragStartScrollY_ = 0.0f;

    int hoveredRow_ = -1;
    int selectedRow_ = -1;
    std::wstring selectedGroupKey_;
    uint32_t selectedMemberPid_ = 0;

    int hoveredCard_ = -1;
    int hoveredBtnId_ = -1;
    int pressedBtnId_ = -1;
    int hoveredColHdr_ = -1;
    bool hoveredStartupPill_ = false;
    bool railCollapsed_ = false;

    // Resizable sidebar & table column dividers
    D2D1_RECT_F rcSidebarSplitter_{};
    bool hoveredSidebarSplitter_ = false;
    bool draggingSidebarSplitter_ = false;
    float sidebarDragStartMouseX_ = 0.0f;
    float sidebarDragStartW_ = 136.0f;
    float sidebarLastExpandedW_ = 136.0f;
    float lastClientW_ = 1120.0f;

    int hoveredColDivider_ = -1;
    int draggingColDivider_ = -1;
    MainTab draggingColTab_ = MainTab::Processes;
    float colDragStartMouseX_ = 0.0f;
    std::array<float, 7> colDragStartW_{};

    // Lightweight delayed D2D tooltip for icon buttons & truncated cells
    std::wstring tooltipPendingText_;
    std::wstring tooltipVisibleText_;
    D2D1_POINT_2F tooltipAnchorDip_{};
    bool tooltipVisible_ = false;

    // Native Full-Page Settings View State (WinUI 3 Category Rail + Grouped SettingsCards)
    bool settingsOpen_ = false;
    int  settingsCategory_ = 0; // 0: 外观与主题, 1: 悬浮窗, 2: 监控与表格, 3: 常规与更新
    float settingsScrollY_ = 0.0f;
    float settingsMaxScrollY_ = 0.0f;
    bool scrollSettingsToBottom_ = false;
    bool draggingOpacitySlider_ = false;
    bool draggingWidthSlider_ = false;
    bool draggingCornerSlider_ = false;
    bool draggingFontScaleSlider_ = false;
    bool draggingSettingsScrollbar_ = false;
    float settingsScrollDragStartMouseY_ = 0.0f;
    float settingsScrollDragStartY_ = 0.0f;
    int  hoveredSettingsHitIdx_ = -1;
    bool hoveredOpacitySlider_ = false;
    bool hoveredWidthSlider_ = false;
    bool hoveredCornerSlider_ = false;
    bool hoveredFontScaleSlider_ = false;
    ULONGLONG releasesCopiedTick_ = 0;
    ULONGLONG resetConfirmTick_ = 0;
    ULONGLONG clearPinsConfirmTick_ = 0;
    D2D1_RECT_F rcSettingsPanel_{};
    D2D1_RECT_F rcSettingsClose_{};
    D2D1_RECT_F rcSettingsReset_{};
    D2D1_RECT_F rcOpacitySlider_{};
    D2D1_RECT_F rcWidthSlider_{};
    D2D1_RECT_F rcCornerSlider_{};
    D2D1_RECT_F rcFontScaleSlider_{};
    D2D1_RECT_F rcSettingsScrollTrack_{};
    D2D1_RECT_F rcSettingsScrollThumb_{};
    std::array<D2D1_RECT_F, 4> rcSettingsCats_{};

    struct SettingsHitItem {
        int id = 0;
        int value = 0;
        D2D1_RECT_F rect{};
    };
    std::vector<SettingsHitItem> settingsHits_;

    // Interactive layout rectangles (DIPs)
    std::array<D2D1_RECT_F, 4> rcCards_{};
    std::array<std::wstring, 4> cardDetails_{};
    D2D1_RECT_F rcTabProc_{};
    D2D1_RECT_F rcTabPerf_{};
    D2D1_RECT_F rcTabSvc_{};
    D2D1_RECT_F rcTabStartup_{};
    D2D1_RECT_F rcTabRecorder_{};
    D2D1_RECT_F rcSearchBox_{};
    D2D1_RECT_F rcSearchClear_{};
    D2D1_RECT_F rcBtnOnlyWatched_{};
    D2D1_RECT_F rcBtnOverlay_{};
    D2D1_RECT_F rcBtnUnlockOverlay_{};
    D2D1_RECT_F rcBtnRefreshRate_{};
    D2D1_RECT_F rcBtnSettings_{};
    D2D1_RECT_F rcBtnTheme_{};
    D2D1_RECT_F rcBtnViewMode_{};
    D2D1_RECT_F rcBtnRunTask_{};
    D2D1_RECT_F rcBtnRecordRow_{};
    D2D1_RECT_F rcBtnOpenLoc_{};
    D2D1_RECT_F rcBtnRestart_{};
    D2D1_RECT_F rcBtnKill_{};
    D2D1_RECT_F rcBtnSecAction_{};
    D2D1_RECT_F rcBtnUpdateBadge_{};

    D2D1_RECT_F rcTableHeader_{};
    D2D1_RECT_F rcTableBody_{};
    D2D1_RECT_F rcScrollTrack_{};
    D2D1_RECT_F rcScrollThumb_{};

    struct TableColumns {
        float watchLeft = 0, watchRight = 44;
        float nameLeft = 44, nameRight = 420;
        float pidLeft = 420, pidRight = 496;
        float cpuLeft = 496, cpuRight = 592;
        float memLeft = 592, memRight = 728;
        float diskLeft = 728, diskRight = 832;
        float extraLeft = 832, extraRight = 908;
    } cols_;

    struct SecondaryTableColumns {
        float c0L = 0, c0R = 220;
        float c1L = 220, c1R = 600;
        float c2L = 600, c2R = 700;
        float c3L = 700, c3R = 810;
    } svcCols_, stCols_;

    struct RecorderStatsColumns {
        D2D1_RECT_F hdrRect{};
        std::array<float, 7> edges{}; // 6 columns => 7 boundary X positions
    } recStatsCols_;

    AppUpdater updater_;
    ReleaseNotesDialog releaseNotesDlg_;

    // Recorder Tab Interactive State & Hit Testing
    struct RecorderHitItem {
        int         id    = 0;
        int         value = 0;
        D2D1_RECT_F rect{};
    };
    struct RecorderChartPlot {
        int         chartKind = 0; // 0=CPU, 1=Mem, 2=Disk, 3=Extra
        D2D1_RECT_F plotRect{};
        D2D1_RECT_F cardRect{};
    };
    std::vector<RecorderHitItem>   recHits_;
    std::vector<RecorderChartPlot> recChartPlots_;
    std::vector<std::wstring>      recPickerGroupKeys_;
    D2D1_RECT_F                    recPickerBodyRect_{};
    D2D1_RECT_F                    recStatsBodyRect_{};
    RecorderChartFocus             recChartFocus_    = RecorderChartFocus::Grid2x2;
    RecorderFourthMetric           recFourthMetric_  = RecorderFourthMetric::Commit;
    bool                           recPickerOpen_    = false;
    bool                           recBannerDismissed_ = false;
    int                            recHoveredHitIdx_ = -1;
    int                            recHoverSampleIdx_ = -1;
    int                            recHoverChartKind_ = -1;
    D2D1_POINT_2F                  recHoverMouseDip_{};
    float                          recPickerScrollY_    = 0.0f;
    float                          recPickerMaxScrollY_ = 0.0f;
    float                          recStatsScrollY_     = 0.0f;
    float                          recStatsMaxScrollY_  = 0.0f;
    std::wstring                   recToastText_;
    ULONGLONG                      recToastTick_ = 0;

    TrayPopupWindow trayPopup_;
    NOTIFYICONDATAW nid_{};
    bool trayAdded_ = false;
    bool trayVersion4_ = false;
    bool wantTrayIcon_ = false;
    bool trayTrimPending_ = false;
    bool trayTipTimerActive_ = false;
    bool trayPopupOpenPending_ = false;
    bool hasTrayHoverCursorPos_ = false;
    POINT trayHoverCursorPos_{};
    uint8_t trayRetryCount_ = 0;
    std::wstring lastTrayTip_;
    ULONGLONG trayHoverTick_ = 0;
    ULONGLONG trayHoverStillSince_ = 0;
    ULONGLONG trayPopupLastRefreshTick_ = 0;
    ULONGLONG lastSysSampleTick_ = 0;
};
