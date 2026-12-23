#pragma once

#include "core/common.h"
#include <vector>

enum class MenuIcon : uint8_t {
    None = 0,
    KillCircle,
    Pause,
    Play,
    EcoLeaf,
    Gauge,
    Restart,
    Pin,
    RecordDot,
    StopSquare,
    Expand,
    Collapse,
    Folder,
    Copy,
    Info,
    OverlayPip,
    Lock,
    Unlock,
    Settings,
    Style,
    Layout,
    Power,
    Ban
};

struct UiMenuItem {
    UINT id = 0;
    std::wstring label;
    std::wstring shortcut;
    MenuIcon icon = MenuIcon::None;
    bool isSeparator = false;
    bool enabled = true;
    bool checked = false;
    bool destructive = false;
    bool accentActive = false;
    std::vector<UiMenuItem> children;

    static UiMenuItem Separator() {
        UiMenuItem m{};
        m.isSeparator = true;
        return m;
    }

    static UiMenuItem Action(
        UINT cmdId,
        std::wstring text,
        MenuIcon ic = MenuIcon::None,
        std::wstring shortcutHint = {},
        bool isEnabled = true,
        bool isChecked = false,
        bool isDestructive = false,
        bool isAccentActive = false) {
        UiMenuItem m{};
        m.id = cmdId;
        m.label = std::move(text);
        m.shortcut = std::move(shortcutHint);
        m.icon = ic;
        m.enabled = isEnabled;
        m.checked = isChecked;
        m.destructive = isDestructive;
        m.accentActive = isAccentActive;
        return m;
    }

    static UiMenuItem Submenu(
        std::wstring text,
        MenuIcon ic,
        std::vector<UiMenuItem> subItems,
        bool isEnabled = true) {
        UiMenuItem m{};
        m.label = std::move(text);
        m.icon = ic;
        m.enabled = isEnabled;
        m.children = std::move(subItems);
        return m;
    }

    bool IsSubmenu() const noexcept { return !isSeparator && !children.empty(); }
};

class UiContextMenu {
public:
    // Show a themed Direct2D popup menu synchronously at screen coordinates (px).
    // Returns the chosen item's id, or 0 if dismissed. Zero idle RAM after return.
    static UINT Show(
        HINSTANCE hInst,
        HWND ownerHwnd,
        ID2D1Factory* d2dFactory,
        IDWriteFactory* dwriteFactory,
        const ThemePalette& theme,
        const std::vector<UiMenuItem>& items,
        int screenX,
        int screenY);

    // Offline preview renderer for --preview verification (renders card + shadow at origin).
    static void MeasureCardDip(
        IDWriteFactory* dwriteFactory,
        const std::vector<UiMenuItem>& items,
        float& outCardW,
        float& outCardH);

    static void RenderPreview(
        ID2D1RenderTarget* rt,
        ID2D1Factory* d2dFactory,
        IDWriteFactory* dwriteFactory,
        const ThemePalette& theme,
        const std::vector<UiMenuItem>& items,
        float originX,
        float originY,
        int hoveredIdx = -1);
};
