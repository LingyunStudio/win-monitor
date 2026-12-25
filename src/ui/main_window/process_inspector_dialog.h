#pragma once

#include "core/common.h"
#include "telemetry/nt_queries.h"
#include "ui/icon_cache.h"
#include <unordered_map>

enum class InspectorTab : uint8_t {
    Modules = 0,
    Threads = 1,
    Handles = 2,
    Network = 3
};

struct InspectorMemberOption {
    uint32_t     pid = 0;
    std::wstring imageName;
    std::wstring roleLabel;
    std::wstring exePath;
};

class ProcessInspectorDialog {
public:
    ProcessInspectorDialog() : iconCache_(16) {}
    ~ProcessInspectorDialog();

    ProcessInspectorDialog(const ProcessInspectorDialog&) = delete;
    ProcessInspectorDialog& operator=(const ProcessInspectorDialog&) = delete;

    void Show(
        HINSTANCE hInst,
        HWND ownerHwnd,
        ID2D1Factory* d2dFactory,
        IDWriteFactory* dwriteFactory,
        const ThemePalette& theme,
        NtTelemetryCollector* collector,
        uint32_t targetPid,
        const std::wstring& displayName,
        const std::wstring& iconPath,
        const std::vector<InspectorMemberOption>& groupMembers,
        const std::vector<RawProcessSample>& currentProcs,
        InspectorTab initialTab);

    void Close();
    bool IsOpen() const noexcept { return hwnd_ != nullptr && IsWindow(hwnd_); }

    void SetTheme(const ThemePalette& theme);
    void OnParentTelemetryTick(const std::vector<RawProcessSample>& rawProcs);

    void RenderPreview(
        ID2D1RenderTarget* externalRt,
        ID2D1Factory* d2dFactory,
        IDWriteFactory* dwriteFactory,
        const ThemePalette& theme,
        NtTelemetryCollector* collector,
        uint32_t targetPid,
        const std::wstring& displayName,
        const std::wstring& iconPath,
        const std::vector<RawProcessSample>& currentProcs,
        InspectorTab tab,
        float W,
        float H);

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    void ApplyChrome();
    bool EnsureRenderTarget();
    void DiscardDeviceResources();
    void CreateTextFormats();
    void RefreshActiveTabData(const std::vector<RawProcessSample>* knownProcs = nullptr, bool forceAllCounts = false);
    void UpdateLiveHeaderFromProcs(const std::vector<RawProcessSample>& rawProcs);
    void RebuildFilteredRows();
    void ClampScroll();
    void ShowMemberSwitchMenu(int screenX, int screenY);
    void ShowRowContextMenu(int screenX, int screenY, int rowIdx);
    void Render();
    void DrawToTarget(ID2D1RenderTarget* rt, float W, float H);
    float MeasureTextW(std::wstring_view text, IDWriteTextFormat* fmt, float maxW) const;

private:
    HINSTANCE hInst_ = nullptr;
    HWND hwnd_ = nullptr;
    HWND ownerHwnd_ = nullptr;

    ID2D1Factory* d2dFactory_ = nullptr;
    IDWriteFactory* dwriteFactory_ = nullptr;
    NtTelemetryCollector* collector_ = nullptr;

    ComPtr<ID2D1HwndRenderTarget> hwndRt_;
    ComPtr<ID2D1SolidColorBrush> brush_;
    ComPtr<ID2D1StrokeStyle> roundStroke_;
    IconBitmapCache iconCache_;

    ComPtr<IDWriteTextFormat> fmtTitle_;
    ComPtr<IDWriteTextFormat> fmtSub_;
    ComPtr<IDWriteTextFormat> fmtTab_;
    ComPtr<IDWriteTextFormat> fmtTabActive_;
    ComPtr<IDWriteTextFormat> fmtColHdr_;
    ComPtr<IDWriteTextFormat> fmtCell_;
    ComPtr<IDWriteTextFormat> fmtCellMono_;
    ComPtr<IDWriteTextFormat> fmtBadge_;
    uint8_t activeLangIdx_ = 0xFF;

    ThemePalette theme_ = ThemePalette::Light();

    uint32_t targetPid_ = 0;
    std::wstring procName_;
    std::wstring iconPath_;
    std::vector<InspectorMemberOption> groupMembers_;

    bool     procAlive_ = true;
    double   liveCpuPct_ = 0.0;
    uint64_t liveMemBytes_ = 0;
    uint32_t liveThreads_ = 0;
    uint32_t liveHandles_ = 0;

    InspectorTab activeTab_ = InspectorTab::Modules;
    bool autoRefresh_ = true;
    int  sortCol_ = 0;
    bool sortDesc_ = false;

    std::wstring filterText_;
    bool filterFocused_ = false;

    // Tab data (released immediately when dialog closes!)
    std::vector<ProcessModuleItem> modules_;
    std::vector<ProcessThreadItem> threads_;
    std::vector<ProcessHandleItem> handles_;
    std::vector<NetworkConnectionItem> connections_;
    std::vector<size_t> filteredIndices_;
    bool accessDeniedModules_ = false;
    bool accessDeniedThreads_ = false;
    bool accessDeniedHandles_ = false;

    // Previous thread total times for real-time per-thread CPU% delta
    std::unordered_map<uint32_t, uint64_t> prevThreadTimes_;
    ULONGLONG prevThreadTickMs_ = 0;

    float scrollY_ = 0.0f;
    float maxScrollY_ = 0.0f;
    bool  draggingScrollbar_ = false;
    float dragStartMouseY_ = 0.0f;
    float dragStartScrollY_ = 0.0f;

    int hoveredRow_ = -1;
    int selectedRow_ = -1;
    int hoveredBtn_ = -1; // 0..3: Tabs, 4: AutoRefresh, 5: RefreshNow, 6: MemberPicker, 7: FilterClear, 8: OpenLoc, 9: Copy, 10: Close
    int hoveredCol_ = -1;

    std::array<D2D1_RECT_F, 4> rcTabs_{};
    D2D1_RECT_F rcMemberSwitch_{};
    D2D1_RECT_F rcFilterBox_{};
    D2D1_RECT_F rcFilterClear_{};
    D2D1_RECT_F rcBtnAutoRefresh_{};
    D2D1_RECT_F rcBtnRefresh_{};
    D2D1_RECT_F rcTableHeader_{};
    D2D1_RECT_F rcTableBody_{};
    D2D1_RECT_F rcScrollTrack_{};
    D2D1_RECT_F rcScrollThumb_{};
    D2D1_RECT_F rcBtnOpenLoc_{};
    D2D1_RECT_F rcBtnCopy_{};
    D2D1_RECT_F rcBtnClose_{};
    std::array<float, 7> colEdges_{};
    int colCount_ = 0;
};
