#include "main_window_internal.h"

using namespace MwInternal;


D2D1_RECT_F MainWindow::GetSearchTextRect() const noexcept {
    float rightPad = searchText_.empty() ? 10.0f : 26.0f;
    return D2D1::RectF(
        rcSearchBox_.left + 27.0f,
        rcSearchBox_.top,
        std::max(rcSearchBox_.left + 32.0f, rcSearchBox_.right - rightPad),
        rcSearchBox_.bottom);
}

ComPtr<IDWriteTextLayout> MainWindow::CreateSearchTextLayout() const {
    ComPtr<IDWriteTextLayout> layout;
    IDWriteTextFormat* fmt = fmtChildName_ ? fmtChildName_.Get() : fmtNav_.Get();
    if (!dwriteFactory_ || !fmt) return layout;
    fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    if (SUCCEEDED(dwriteFactory_->CreateTextLayout(
            searchText_.c_str(), static_cast<UINT32>(searchText_.size()),
            fmt, 4096.0f, 32.0f, layout.GetAddressOf())) && layout) {
        DWRITE_TRIMMING noTrim{ DWRITE_TRIMMING_GRANULARITY_NONE, 0, 0 };
        layout->SetTrimming(&noTrim, nullptr);
    }
    return layout;
}

size_t MainWindow::HitTestSearchTextIndex(float dipX) const {
    if (searchText_.empty()) return 0;
    ComPtr<IDWriteTextLayout> layout = CreateSearchTextLayout();
    if (!layout) return searchText_.size();
    D2D1_RECT_F rcText = GetSearchTextRect();
    float relX = (dipX - rcText.left) + searchScrollX_;
    if (relX <= 0.0f) return 0;
    BOOL isTrailing = FALSE;
    BOOL isInside = FALSE;
    DWRITE_HIT_TEST_METRICS htm{};
    if (SUCCEEDED(layout->HitTestPoint(relX, 4.0f, &isTrailing, &isInside, &htm))) {
        size_t idx = static_cast<size_t>(htm.textPosition) + (isTrailing ? 1u : 0u);
        return std::min(idx, searchText_.size());
    }
    return searchText_.size();
}

void MainWindow::EnsureSearchCaretVisible() {
    searchCaret_ = std::min(searchCaret_, searchText_.size());
    searchSelAnchor_ = std::min(searchSelAnchor_, searchText_.size());
    D2D1_RECT_F rcText = GetSearchTextRect();
    float visW = std::max(10.0f, rcText.right - rcText.left);
    if (searchText_.empty()) {
        searchScrollX_ = 0.0f;
        return;
    }
    ComPtr<IDWriteTextLayout> layout = CreateSearchTextLayout();
    if (!layout) return;
    DWRITE_TEXT_METRICS tm{};
    layout->GetMetrics(&tm);
    if (tm.widthIncludingTrailingWhitespace <= visW - 4.0f) {
        searchScrollX_ = 0.0f;
        return;
    }
    FLOAT ptX = 0.0f, ptY = 0.0f;
    DWRITE_HIT_TEST_METRICS htm{};
    if (SUCCEEDED(layout->HitTestTextPosition(static_cast<UINT32>(searchCaret_), FALSE, &ptX, &ptY, &htm))) {
        if (ptX - searchScrollX_ > visW - 4.0f) {
            searchScrollX_ = ptX - (visW - 4.0f);
        } else if (ptX - searchScrollX_ < 2.0f) {
            searchScrollX_ = std::max(0.0f, ptX - 2.0f);
        }
    }
    float maxScroll = std::max(0.0f, tm.widthIncludingTrailingWhitespace - (visW - 4.0f));
    searchScrollX_ = std::clamp(searchScrollX_, 0.0f, maxScroll);
}

void MainWindow::DeleteSearchSelection() {
    if (!HasSearchSelection()) return;
    size_t a = std::min(searchSelAnchor_, searchCaret_);
    size_t b = std::max(searchSelAnchor_, searchCaret_);
    a = std::min(a, searchText_.size());
    b = std::min(b, searchText_.size());
    searchText_.erase(a, b - a);
    searchCaret_ = a;
    searchSelAnchor_ = a;
    EnsureSearchCaretVisible();
}

void MainWindow::ReplaceSearchSelection(std::wstring_view insertText) {
    DeleteSearchSelection();
    size_t room = (searchText_.size() < 128) ? (128 - searchText_.size()) : 0;
    if (room == 0 || insertText.empty()) return;
    std::wstring clean;
    clean.reserve(std::min(insertText.size(), room));
    for (wchar_t ch : insertText) {
        if (clean.size() >= room) break;
        if (ch >= 32 && ch != 127) clean.push_back(ch);
    }
    if (!clean.empty()) {
        searchCaret_ = std::min(searchCaret_, searchText_.size());
        searchText_.insert(searchCaret_, clean);
        searchCaret_ += clean.size();
        searchSelAnchor_ = searchCaret_;
        EnsureSearchCaretVisible();
    }
}

void MainWindow::SelectSearchWordAt(size_t idx) {
    if (searchText_.empty()) return;
    if (idx >= searchText_.size()) idx = searchText_.size() - 1;
    auto isWordChar = [](wchar_t c) {
        return std::iswalnum(c) != 0 || c == L'_' || c == L'.' || c == L'-' || c >= 0x4E00;
    };
    if (!isWordChar(searchText_[idx])) {
        searchSelAnchor_ = idx;
        searchCaret_ = idx + 1;
    } else {
        size_t s = idx;
        while (s > 0 && isWordChar(searchText_[s - 1])) --s;
        size_t e = idx + 1;
        while (e < searchText_.size() && isWordChar(searchText_[e])) ++e;
        searchSelAnchor_ = s;
        searchCaret_ = e;
    }
    EnsureSearchCaretVisible();
}

void MainWindow::CopySearchSelectionToClipboard() {
    if (!HasSearchSelection()) return;
    size_t a = std::min(searchSelAnchor_, searchCaret_);
    size_t b = std::max(searchSelAnchor_, searchCaret_);
    b = std::min(b, searchText_.size());
    if (a < b) {
        std::wstring sub = searchText_.substr(a, b - a);
        CopyTextToClipboard(hwnd_, sub.c_str());
    }
}

void MainWindow::ResetCaretBlink() {
    caretVisible_ = true;
    if (hwnd_ && searchFocused_) {
        UINT blinkMs = GetCaretBlinkTime();
        if (blinkMs == 0 || blinkMs == INFINITE) blinkMs = 530;
        SetTimer(hwnd_, kTimerCaret, std::clamp<UINT>(blinkMs, 250u, 800u), nullptr);
    }
}

