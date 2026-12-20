#include "telemetry/resource_recorder.h"
#include "ui/icon_cache.h"
#include "core/i18n.h"
#include <wincodec.h>
#include <cmath>
#include <cwchar>

namespace {

std::string WideToUtf8Exp(std::wstring_view w) {
    if (w.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string s(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), len, nullptr, nullptr);
    return s;
}

std::string EscapeHtml(std::string_view raw) {
    std::string out;
    out.reserve(raw.size() + 16);
    for (char c : raw) {
        switch (c) {
        case '&':  out += "&amp;";  break;
        case '<':  out += "&lt;";   break;
        case '>':  out += "&gt;";   break;
        case '"':  out += "&quot;"; break;
        case '\'': out += "&#39;";  break;
        default:   out.push_back(c); break;
        }
    }
    return out;
}

std::string EscapeJsonString(std::string_view raw) {
    std::string out;
    out.reserve(raw.size() + 16);
    for (unsigned char c : raw) {
        switch (c) {
        case '\\': out += "\\\\"; break;
        case '"':  out += "\\\""; break;
        case '\n': out += "\\n";  break;
        case '\r': out += "\\r";  break;
        case '\t': out += "\\t";  break;
        case '<':  out += "\\u003c"; break;
        case '>':  out += "\\u003e"; break;
        default:
            if (c >= 0x20) out.push_back(static_cast<char>(c));
            break;
        }
    }
    return out;
}

std::string HexColorStr(uint32_t rgb) {
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "#%06X", rgb & 0xFFFFFFu);
    return buf;
}

bool WriteUtf8ReportFile(const std::wstring& path, std::string_view content) noexcept {
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;
    bool ok = true;
    const char* ptr = content.data();
    size_t rem = content.size();
    while (rem > 0) {
        DWORD chunk = static_cast<DWORD>(std::min<size_t>(rem, 1024 * 1024));
        DWORD written = 0;
        if (!WriteFile(hFile, ptr, chunk, &written, nullptr) || written != chunk) {
            ok = false;
            break;
        }
        ptr += chunk;
        rem -= chunk;
    }
    CloseHandle(hFile);
    return ok;
}

float ComputeNiceScaleMax(float rawPeak, float floorMin, float hardCap = 0.0f) noexcept {
    float v = std::max(rawPeak * 1.18f, floorMin);
    if (hardCap > 0.0f && v > hardCap) v = hardCap;
    if (v <= 0.0f) return floorMin;
    float exp10 = std::pow(10.0f, std::floor(std::log10(v)));
    float frac = v / exp10;
    float niceFrac = (frac <= 1.0f) ? 1.0f :
                     (frac <= 1.5f) ? 1.5f :
                     (frac <= 2.0f) ? 2.0f :
                     (frac <= 2.5f) ? 2.5f :
                     (frac <= 3.0f) ? 3.0f :
                     (frac <= 4.0f) ? 4.0f :
                     (frac <= 5.0f) ? 5.0f :
                     (frac <= 6.0f) ? 6.0f :
                     (frac <= 8.0f) ? 8.0f : 10.0f;
    float res = niceFrac * exp10;
    if (hardCap > 0.0f && res > hardCap) res = hardCap;
    return res;
}

std::wstring FormatMemMbCompact(float mb) {
    wchar_t buf[32]{};
    if (mb >= 1024.0f) {
        std::swprintf(buf, 32, L"%.2f GB", static_cast<double>(mb) / 1024.0);
    } else if (mb >= 100.0f) {
        std::swprintf(buf, 32, L"%.0f MB", static_cast<double>(mb));
    } else {
        std::swprintf(buf, 32, L"%.1f MB", static_cast<double>(mb));
    }
    return buf;
}

std::wstring FormatDiskKbCompact(float kb) {
    wchar_t buf[32]{};
    if (kb < 0.5f) return L"0 KB/s";
    if (kb >= 1024.0f) {
        float mb = kb / 1024.0f;
        if (mb >= 100.0f) std::swprintf(buf, 32, L"%.0f MB/s", static_cast<double>(mb));
        else std::swprintf(buf, 32, L"%.1f MB/s", static_cast<double>(mb));
    } else {
        if (kb >= 100.0f) std::swprintf(buf, 32, L"%.0f KB/s", static_cast<double>(kb));
        else std::swprintf(buf, 32, L"%.1f KB/s", static_cast<double>(kb));
    }
    return buf;
}

// Fritsch-Carlson monotone cubic Bezier path builder (silky smooth curves with ZERO overshoot!)
void AddMonotoneSmoothCurve(
    ID2D1GeometrySink* sink,
    const std::vector<D2D1_POINT_2F>& pts,
    float clampMinY,
    float clampMaxY) {
    const size_t n = pts.size();
    if (n < 2) return;
    if (n == 2) {
        sink->AddLine(pts[1]);
        return;
    }

    std::vector<float> d(n - 1, 0.0f);
    for (size_t i = 0; i + 1 < n; ++i) {
        float dx = pts[i + 1].x - pts[i].x;
        d[i] = (dx > 1e-4f) ? ((pts[i + 1].y - pts[i].y) / dx) : 0.0f;
    }

    std::vector<float> m(n, 0.0f);
    m[0]     = d[0];
    m[n - 1] = d[n - 2];
    for (size_t i = 1; i + 1 < n; ++i) {
        if (d[i - 1] * d[i] <= 0.0f) {
            m[i] = 0.0f;
        } else {
            m[i] = 0.5f * (d[i - 1] + d[i]);
        }
    }

    for (size_t i = 0; i + 1 < n; ++i) {
        if (std::abs(d[i]) < 1e-6f) {
            m[i] = 0.0f;
            m[i + 1] = 0.0f;
        } else {
            float a = m[i] / d[i];
            float b = m[i + 1] / d[i];
            float h2 = a * a + b * b;
            if (h2 > 9.0f) {
                float tau = 3.0f / std::sqrt(h2);
                m[i]     = tau * a * d[i];
                m[i + 1] = tau * b * d[i];
            }
        }
    }

    for (size_t i = 0; i + 1 < n; ++i) {
        float dx = pts[i + 1].x - pts[i].x;
        if (dx <= 1e-4f) {
            sink->AddLine(pts[i + 1]);
            continue;
        }
        float c1y = std::clamp(pts[i].y + m[i] * dx / 3.0f, clampMinY, clampMaxY);
        float c2y = std::clamp(pts[i + 1].y - m[i + 1] * dx / 3.0f, clampMinY, clampMaxY);
        sink->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(pts[i].x + dx / 3.0f, c1y),
            D2D1::Point2F(pts[i + 1].x - dx / 3.0f, c2y),
            pts[i + 1]));
    }
}

struct SessionKpiHighlights {
    float cpuPeak = 0.0f;
    float cpuAvgTop = 0.0f;
    std::wstring cpuPeakApp;

    float memPeakMb = 0.0f;
    float memAvgTopMb = 0.0f;
    std::wstring memPeakApp;

    float maxAbsDeltaMb = 0.0f;
    float maxSignedDeltaMb = 0.0f;
    std::wstring deltaApp;

    float diskPeakKb = 0.0f;
    float diskAvgTopKb = 0.0f;
    std::wstring diskPeakApp;
};

SessionKpiHighlights ComputeSessionHighlights(const RecordingSession& sess) {
    SessionKpiHighlights h{};
    for (size_t a = 0; a < sess.targets.size() && a < sess.stats.size(); ++a) {
        const auto& st = sess.stats[a];
        const auto& nm = sess.targets[a].displayName;
        if (a == 0 || st.cpuPeak > h.cpuPeak) {
            h.cpuPeak = st.cpuPeak;
            h.cpuAvgTop = st.cpuAvg;
            h.cpuPeakApp = nm;
        }
        if (a == 0 || st.memPeakMb > h.memPeakMb) {
            h.memPeakMb = st.memPeakMb;
            h.memAvgTopMb = st.memAvgMb;
            h.memPeakApp = nm;
        }
        if (a == 0 || std::abs(st.memDeltaMb) > h.maxAbsDeltaMb) {
            h.maxAbsDeltaMb = std::abs(st.memDeltaMb);
            h.maxSignedDeltaMb = st.memDeltaMb;
            h.deltaApp = nm;
        }
        if (a == 0 || st.diskPeakKb > h.diskPeakKb) {
            h.diskPeakKb = st.diskPeakKb;
            h.diskAvgTopKb = st.diskAvgKb;
            h.diskPeakApp = nm;
        }
    }
    return h;
}

// Inline documented WIC GUIDs so we never require linking ole32.lib or windowscodecs.lib
constexpr GUID kClsidWicImagingFactory = {
    0xcacaf262, 0x9370, 0x4615, { 0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a }
};
constexpr GUID kGuidContainerFormatPng = {
    0x1b7cfaf4, 0x713f, 0x473c, { 0xbb, 0xcd, 0x61, 0x37, 0x42, 0x5f, 0xae, 0xaf }
};
constexpr GUID kGuidPixelFormat32bppBGRA = {
    0x6fddc324, 0x4e03, 0x4bfe, { 0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x0f }
};

bool EncodeBgra32ToPngWic(const void* pixels, uint32_t w, uint32_t h, const std::wstring& outPath) noexcept {
    if (!pixels || w == 0 || h == 0 || outPath.empty()) return false;

    using FnCoInitializeEx   = HRESULT(WINAPI*)(LPVOID, DWORD);
    using FnCoCreateInstance = HRESULT(WINAPI*)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID*);
    using FnCoUninitialize   = void(WINAPI*)();

    HMODULE hOle = LoadLibraryW(L"ole32.dll");
    if (!hOle) return false;
    auto fnCoInit   = reinterpret_cast<FnCoInitializeEx>(GetProcAddress(hOle, "CoInitializeEx"));
    auto fnCoCreate = reinterpret_cast<FnCoCreateInstance>(GetProcAddress(hOle, "CoCreateInstance"));
    auto fnCoUninit = reinterpret_cast<FnCoUninitialize>(GetProcAddress(hOle, "CoUninitialize"));
    if (!fnCoInit || !fnCoCreate || !fnCoUninit) {
        FreeLibrary(hOle);
        return false;
    }

    HRESULT hrInit = fnCoInit(nullptr, COINIT_APARTMENTTHREADED);
    const bool didInit = (hrInit == S_OK || hrInit == S_FALSE);

    bool ok = false;
    {
        ComPtr<IWICImagingFactory> wicFactory;
        if (SUCCEEDED(fnCoCreate(kClsidWicImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                 __uuidof(IWICImagingFactory), reinterpret_cast<void**>(wicFactory.GetAddressOf()))) &&
            wicFactory) {
            ComPtr<IWICStream> stream;
            if (SUCCEEDED(wicFactory->CreateStream(stream.GetAddressOf())) &&
                SUCCEEDED(stream->InitializeFromFilename(outPath.c_str(), GENERIC_WRITE))) {
                ComPtr<IWICBitmapEncoder> encoder;
                if (SUCCEEDED(wicFactory->CreateEncoder(kGuidContainerFormatPng, nullptr, encoder.GetAddressOf())) &&
                    SUCCEEDED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache))) {
                    ComPtr<IWICBitmapFrameEncode> frame;
                    if (SUCCEEDED(encoder->CreateNewFrame(frame.GetAddressOf(), nullptr)) &&
                        SUCCEEDED(frame->Initialize(nullptr)) &&
                        SUCCEEDED(frame->SetSize(w, h))) {
                        WICPixelFormatGUID fmt = kGuidPixelFormat32bppBGRA;
                        if (SUCCEEDED(frame->SetPixelFormat(&fmt))) {
                            const UINT stride = w * 4u;
                            const UINT bufSz  = stride * h;
                            if (SUCCEEDED(frame->WritePixels(h, stride, bufSz, const_cast<BYTE*>(static_cast<const BYTE*>(pixels)))) &&
                                SUCCEEDED(frame->Commit()) &&
                                SUCCEEDED(encoder->Commit())) {
                                ok = true;
                            }
                        }
                    }
                }
            }
        }
    }

    if (didInit) {
        fnCoUninit();
    }
    FreeLibrary(hOle);
    return ok;
}

} // namespace

bool ResourceRecorder::ExportHtmlReport(const RecordingSession& sess, const std::wstring& outPath, bool darkTheme) {
    if (sess.samples.empty() || sess.targets.empty() || outPath.empty()) return false;

    const bool useZh = (I18n::ActiveLangIndex() <= 1);
    const std::string startTs  = WideToUtf8Exp(FormatSessionTimestamp(sess.startLocalTime));
    const std::string endTs    = WideToUtf8Exp(FormatSessionTimestamp(sess.endLocalTime));
    const std::string durStr   = WideToUtf8Exp(FormatElapsedShort(sess.actualDurationSec));
    const std::string cpuBrand = EscapeHtml(WideToUtf8Exp(sess.cpuBrand));
    const double totalRamGb    = static_cast<double>(sess.sysTotalMemBytes) / (1024.0 * 1024.0 * 1024.0);
    const SessionKpiHighlights kpi = ComputeSessionHighlights(sess);

    // Downsample gracefully if recording has > 480 ticks so smooth Bezier curves remain light & silky
    std::vector<size_t> sampleIndices;
    const size_t totalSamples = sess.samples.size();
    if (totalSamples <= 480) {
        sampleIndices.resize(totalSamples);
        for (size_t i = 0; i < totalSamples; ++i) sampleIndices[i] = i;
    } else {
        const size_t step = (totalSamples + 479) / 480;
        for (size_t i = 0; i < totalSamples; i += step) sampleIndices.push_back(i);
        if (sampleIndices.back() != totalSamples - 1) sampleIndices.push_back(totalSamples - 1);
    }

    std::string json;
    json.reserve(sampleIndices.size() * sess.targets.size() * 38 + 2048);
    json += "{\"targets\":[";
    for (size_t a = 0; a < sess.targets.size(); ++a) {
        if (a > 0) json += ",";
        const auto& t = sess.targets[a];
        json += "{\"name\":\"";
        json += EscapeJsonString(WideToUtf8Exp(t.displayName));
        json += "\",\"colorLight\":\"";
        json += HexColorStr(SeriesColorRgb(a, false));
        json += "\",\"colorDark\":\"";
        json += HexColorStr(SeriesColorRgb(a, true));
        json += "\",\"visible\":";
        json += t.visibleInChart ? "true" : "false";
        json += "}";
    }
    json += "],\"t\":[";
    char numBuf[64]{};
    for (size_t k = 0; k < sampleIndices.size(); ++k) {
        if (k > 0) json += ",";
        std::snprintf(numBuf, sizeof(numBuf), "%.1f", static_cast<double>(sess.samples[sampleIndices[k]].elapsedSec));
        json += numBuf;
    }
    json += "],\"clock\":[";
    for (size_t k = 0; k < sampleIndices.size(); ++k) {
        if (k > 0) json += ",";
        uint32_t sDay = sess.samples[sampleIndices[k]].wallClockSecOfDay % 86400u;
        std::snprintf(numBuf, sizeof(numBuf), "\"%02u:%02u:%02u\"", sDay / 3600u, (sDay % 3600u) / 60u, sDay % 60u);
        json += numBuf;
    }
    json += "],\"sysCpu\":[";
    for (size_t k = 0; k < sampleIndices.size(); ++k) {
        if (k > 0) json += ",";
        std::snprintf(numBuf, sizeof(numBuf), "%.1f", static_cast<double>(sess.samples[sampleIndices[k]].sysCpuPercent));
        json += numBuf;
    }
    json += "],\"series\":[";
    for (size_t a = 0; a < sess.targets.size(); ++a) {
        if (a > 0) json += ",";
        json += "{\"cpu\":[";
        for (size_t k = 0; k < sampleIndices.size(); ++k) {
            if (k > 0) json += ",";
            const auto& tk = sess.samples[sampleIndices[k]];
            float v = (a < tk.apps.size()) ? tk.apps[a].cpuPercent : 0.0f;
            std::snprintf(numBuf, sizeof(numBuf), "%.2f", static_cast<double>(v));
            json += numBuf;
        }
        json += "],\"mem\":[";
        for (size_t k = 0; k < sampleIndices.size(); ++k) {
            if (k > 0) json += ",";
            const auto& tk = sess.samples[sampleIndices[k]];
            float v = (a < tk.apps.size()) ? tk.apps[a].memPrivateMb : 0.0f;
            std::snprintf(numBuf, sizeof(numBuf), "%.1f", static_cast<double>(v));
            json += numBuf;
        }
        json += "],\"commit\":[";
        for (size_t k = 0; k < sampleIndices.size(); ++k) {
            if (k > 0) json += ",";
            const auto& tk = sess.samples[sampleIndices[k]];
            float v = (a < tk.apps.size()) ? tk.apps[a].memCommitMb : 0.0f;
            std::snprintf(numBuf, sizeof(numBuf), "%.1f", static_cast<double>(v));
            json += numBuf;
        }
        json += "],\"disk\":[";
        for (size_t k = 0; k < sampleIndices.size(); ++k) {
            if (k > 0) json += ",";
            const auto& tk = sess.samples[sampleIndices[k]];
            float v = (a < tk.apps.size()) ? tk.apps[a].diskIoKbPerSec : 0.0f;
            std::snprintf(numBuf, sizeof(numBuf), "%.1f", static_cast<double>(v));
            json += numBuf;
        }
        json += "],\"threads\":[";
        for (size_t k = 0; k < sampleIndices.size(); ++k) {
            if (k > 0) json += ",";
            const auto& tk = sess.samples[sampleIndices[k]];
            uint32_t v = (a < tk.apps.size()) ? tk.apps[a].threadCount : 0u;
            std::snprintf(numBuf, sizeof(numBuf), "%u", v);
            json += numBuf;
        }
        json += "],\"handles\":[";
        for (size_t k = 0; k < sampleIndices.size(); ++k) {
            if (k > 0) json += ",";
            const auto& tk = sess.samples[sampleIndices[k]];
            uint32_t v = (a < tk.apps.size()) ? tk.apps[a].handleCount : 0u;
            std::snprintf(numBuf, sizeof(numBuf), "%u", v);
            json += numBuf;
        }
        json += "]}";
    }
    json += "]}";

    std::string tableRowsHtml;
    for (size_t a = 0; a < sess.targets.size(); ++a) {
        const auto& t = sess.targets[a];
        const AppSeriesStats st = (a < sess.stats.size()) ? sess.stats[a] : AppSeriesStats{};
        std::string nameEsc = EscapeHtml(WideToUtf8Exp(t.displayName));

        char deltaCls[32] = "delta-flat";
        if (st.memDeltaMb >= 10.0f) strcpy_s(deltaCls, "delta-up");
        else if (st.memDeltaMb <= -10.0f) strcpy_s(deltaCls, "delta-down");

        char rowBuf[1024]{};
        std::snprintf(
            rowBuf, sizeof(rowBuf),
            "<tr>"
            "<td><span class=\"swatch\" style=\"background:%s\"></span><strong>%s</strong></td>"
            "<td class=\"num\">%.1f%% <span class=\"muted\">/ %.1f%%</span></td>"
            "<td class=\"num\">%s <span class=\"muted\">/ %s</span></td>"
            "<td class=\"num\"><span class=\"delta %s\">%+.1f MB</span></td>"
            "<td class=\"num\">%s <span class=\"muted\">/ %s</span></td>"
            "<td class=\"num\">%u <span class=\"muted\">/ %u / %u</span></td>"
            "</tr>\n",
            HexColorStr(SeriesColorRgb(a, false)).c_str(),
            nameEsc.c_str(),
            static_cast<double>(st.cpuAvg), static_cast<double>(st.cpuPeak),
            WideToUtf8Exp(FormatMemMbCompact(st.memAvgMb)).c_str(),
            WideToUtf8Exp(FormatMemMbCompact(st.memPeakMb)).c_str(),
            deltaCls, static_cast<double>(st.memDeltaMb),
            WideToUtf8Exp(FormatDiskKbCompact(st.diskAvgKb)).c_str(),
            WideToUtf8Exp(FormatDiskKbCompact(st.diskPeakKb)).c_str(),
            st.procPeak, st.threadPeak, st.handlePeak);
        tableRowsHtml += rowBuf;
    }

    char metaBuf[512]{};
    std::snprintf(
        metaBuf, sizeof(metaBuf),
        useZh
            ? "%s — %s &nbsp;·&nbsp; 时长 %s &nbsp;·&nbsp; %zu 次采样 (%.1fs 间隔) &nbsp;·&nbsp; %u 核 / %.1f GB RAM"
            : "%s — %s &nbsp;·&nbsp; Duration %s &nbsp;·&nbsp; %zu samples (%.1fs interval) &nbsp;·&nbsp; %u cores / %.1f GB RAM",
        startTs.c_str(), endTs.c_str(), durStr.c_str(),
        sess.samples.size(), static_cast<double>(sess.intervalMs) / 1000.0,
        sess.logicalCoreCount, totalRamGb);

    char kpiCardsHtml[2048]{};
    const char* deltaTone = (kpi.maxSignedDeltaMb >= 10.0f) ? "kpi-red" : ((kpi.maxSignedDeltaMb <= -10.0f) ? "kpi-green" : "kpi-cyan");
    std::snprintf(
        kpiCardsHtml, sizeof(kpiCardsHtml),
        "<div class=\"kpi-grid\">"
        "<div class=\"kpi kpi-blue\"><div class=\"kpi-lbl\">%s</div><div class=\"kpi-val\">%.1f%%</div><div class=\"kpi-sub\">%s %.1f%% · %s</div></div>"
        "<div class=\"kpi kpi-purple\"><div class=\"kpi-lbl\">%s</div><div class=\"kpi-val\">%s</div><div class=\"kpi-sub\">%s %s · %s</div></div>"
        "<div class=\"kpi %s\"><div class=\"kpi-lbl\">%s</div><div class=\"kpi-val\">%+.1f MB</div><div class=\"kpi-sub\">%s</div></div>"
        "<div class=\"kpi kpi-green\"><div class=\"kpi-lbl\">%s</div><div class=\"kpi-val\">%s</div><div class=\"kpi-sub\">%s %s · %s</div></div>"
        "</div>\n",
        useZh ? "CPU 峰值占用" : "Peak CPU Usage", static_cast<double>(kpi.cpuPeak),
        useZh ? "均值" : "Avg", static_cast<double>(kpi.cpuAvgTop), EscapeHtml(WideToUtf8Exp(kpi.cpuPeakApp)).c_str(),
        useZh ? "私有内存峰值" : "Peak Private Memory", WideToUtf8Exp(FormatMemMbCompact(kpi.memPeakMb)).c_str(),
        useZh ? "均值" : "Avg", WideToUtf8Exp(FormatMemMbCompact(kpi.memAvgTopMb)).c_str(), EscapeHtml(WideToUtf8Exp(kpi.memPeakApp)).c_str(),
        deltaTone, useZh ? "最大内存变化 Δ" : "Max Memory Delta", static_cast<double>(kpi.maxSignedDeltaMb),
        EscapeHtml(WideToUtf8Exp(kpi.deltaApp)).c_str(),
        useZh ? "磁盘 I/O 峰值" : "Peak Disk I/O", WideToUtf8Exp(FormatDiskKbCompact(kpi.diskPeakKb)).c_str(),
        useZh ? "均值" : "Avg", WideToUtf8Exp(FormatDiskKbCompact(kpi.diskAvgTopKb)).c_str(), EscapeHtml(WideToUtf8Exp(kpi.diskPeakApp)).c_str());

    std::string html;
    html.reserve(json.size() + 24000);
    html += "<!DOCTYPE html>\n<html lang=\"";
    html += useZh ? "zh-CN" : "en";
    html += "\" data-theme=\"";
    html += darkTheme ? "dark" : "light";
    html += "\">\n<head>\n<meta charset=\"UTF-8\">\n<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n<title>";
    html += useZh ? "WinMonitor 软件资源监测报告" : "WinMonitor Resource Monitoring Report";
    html += " — ";
    html += startTs;
    html += "</title>\n<style>\n";
    html += R"CSS(
:root {
  --bg: #F3F4F7; --surface: #FFFFFF; --elev: #F8F9FB; --border: rgba(15,23,42,0.08);
  --border-strong: rgba(15,23,42,0.16); --text: #111827; --text2: #4B5563; --muted: #6B7280;
  --accent: #1F2329; --accent-soft: rgba(24,24,27,0.06); --grid: rgba(15,23,42,0.065);
  --shadow: 0 4px 18px rgba(15,23,42,0.055), 0 1px 3px rgba(15,23,42,0.04);
  --tip-bg: rgba(17,24,39,0.96); --tip-fg: #F8FAFC;
  --up-bg: rgba(220,38,38,0.10); --up-fg: #DC2626;
  --dn-bg: rgba(5,150,105,0.10); --dn-fg: #059669;
  --blue: #2563EB; --purple: #7C3AED; --green: #059669; --cyan: #0891B2; --red: #DC2626;
}
html[data-theme="dark"] {
  --bg: #12151B; --surface: #1B1F27; --elev: #222731; --border: rgba(255,255,255,0.075);
  --border-strong: rgba(255,255,255,0.16); --text: #F3F4F6; --text2: #9CA3AF; --muted: #6B7280;
  --accent: #E5E7EB; --accent-soft: rgba(255,255,255,0.08); --grid: rgba(255,255,255,0.065);
  --shadow: 0 8px 24px rgba(0,0,0,0.34);
  --tip-bg: rgba(10,13,18,0.97); --tip-fg: #F8FAFC;
  --up-bg: rgba(248,113,113,0.16); --up-fg: #F87171;
  --dn-bg: rgba(52,211,153,0.16); --dn-fg: #34D399;
  --blue: #60A5FA; --purple: #A78BFA; --green: #34D399; --cyan: #22D3EE; --red: #F87171;
}
* { box-sizing: border-box; }
body {
  margin: 0; padding: 26px; background: var(--bg); color: var(--text);
  font-family: "Segoe UI Variable Text", "Segoe UI", "Microsoft YaHei UI", system-ui, -apple-system, sans-serif;
  line-height: 1.45;
}
.wrap { max-width: 1380px; margin: 0 auto; }
.header {
  display: flex; flex-wrap: wrap; justify-content: space-between; align-items: flex-start; gap: 14px;
  margin-bottom: 16px;
}
.title-row { display: flex; align-items: center; gap: 10px; margin-bottom: 4px; }
.brand-pill {
  font-size: 11px; font-weight: 700; letter-spacing: 0.04em; text-transform: uppercase;
  padding: 2px 8px; border-radius: 6px; background: var(--accent-soft); color: var(--text2);
  border: 1px solid var(--border);
}
.title { font-size: 22px; font-weight: 700; letter-spacing: -0.015em; margin: 0; }
.meta { font-size: 12.5px; color: var(--text2); }
.cpu-tag { font-size: 12px; color: var(--muted); margin-top: 2px; }
.toolbar { display: flex; flex-wrap: wrap; gap: 8px; align-items: center; }
.btn {
  border: 1px solid var(--border); background: var(--surface); color: var(--text);
  padding: 6px 13px; border-radius: 8px; font-size: 12.5px; font-weight: 500; cursor: pointer;
  box-shadow: 0 1px 2px rgba(0,0,0,0.03); transition: all .14s;
}
.btn:hover { background: var(--elev); border-color: var(--border-strong); }
.btn.active { background: var(--accent-soft); border-color: var(--border-strong); font-weight: 600; }
.kpi-grid { display: grid; grid-template-columns: repeat(4, minmax(0, 1fr)); gap: 12px; margin-bottom: 14px; }
@media (max-width: 900px) { .kpi-grid { grid-template-columns: repeat(2, minmax(0, 1fr)); } }
.kpi {
  background: var(--surface); border: 1px solid var(--border); border-radius: 11px;
  padding: 13px 16px; box-shadow: var(--shadow); position: relative; overflow: hidden;
}
.kpi::before { content: ""; position: absolute; left: 0; top: 12px; bottom: 12px; width: 3.5px; border-radius: 0 3px 3px 0; }
.kpi-blue::before { background: var(--blue); }
.kpi-purple::before { background: var(--purple); }
.kpi-green::before { background: var(--green); }
.kpi-cyan::before { background: var(--cyan); }
.kpi-red::before { background: var(--red); }
.kpi-lbl { font-size: 11.8px; color: var(--text2); font-weight: 500; margin-bottom: 4px; }
.kpi-val { font-size: 22px; font-weight: 700; font-variant-numeric: tabular-nums; letter-spacing: -0.02em; }
.kpi-red .kpi-val { color: var(--red); }
.kpi-green .kpi-val { color: var(--green); }
.kpi-sub { font-size: 11.5px; color: var(--muted); margin-top: 2px; white-space: nowrap; overflow: hidden; text-overflow: ellipsis; }
.legend { display: flex; flex-wrap: wrap; gap: 8px; margin-bottom: 14px; align-items: center; }
.chip {
  display: inline-flex; align-items: center; gap: 7px; padding: 5px 12px; border-radius: 999px;
  background: var(--surface); border: 1px solid var(--border); font-size: 12.5px; font-weight: 500;
  cursor: pointer; user-select: none; box-shadow: 0 1px 2px rgba(0,0,0,0.03); transition: all .14s;
}
.chip:hover { border-color: var(--border-strong); transform: translateY(-1px); }
.chip.off { opacity: 0.36; text-decoration: line-through; }
.swatch { display: inline-block; width: 9px; height: 9px; border-radius: 50%; flex-shrink: 0; }
.grid { display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); gap: 14px; margin-bottom: 16px; }
@media (max-width: 900px) { .grid { grid-template-columns: 1fr; } }
.card {
  background: var(--surface); border: 1px solid var(--border); border-radius: 12px;
  padding: 15px 18px 13px; box-shadow: var(--shadow);
}
.card-hdr { display: flex; justify-content: space-between; align-items: center; margin-bottom: 10px; gap: 8px; }
.card-title-wrap { display: inline-flex; align-items: center; gap: 8px; }
.card-accent { width: 3.5px; height: 14px; border-radius: 2px; }
.card-title { font-size: 14px; font-weight: 600; }
.card-peak {
  font-size: 11.5px; font-weight: 600; color: var(--text2); background: var(--elev);
  border: 1px solid var(--border); padding: 2px 9px; border-radius: 999px; font-variant-numeric: tabular-nums;
}
.sub-tabs { display: inline-flex; gap: 3px; background: var(--elev); padding: 2.5px; border-radius: 7px; border: 1px solid var(--border); }
.sub-tab {
  border: 0; background: transparent; color: var(--text2); font-size: 11.5px; padding: 3px 9px;
  border-radius: 5px; cursor: pointer; font-weight: 500;
}
.sub-tab.active { background: var(--surface); color: var(--text); box-shadow: 0 1px 3px rgba(0,0,0,0.08); font-weight: 600; }
.chart-box { position: relative; width: 100%; height: 245px; }
.chart-box svg { width: 100%; height: 100%; display: block; overflow: visible; }
.axis-lbl { font-size: 10.5px; fill: var(--muted); font-variant-numeric: tabular-nums; }
.grid-line { stroke: var(--grid); stroke-width: 1; stroke-dasharray: 3 3; }
.grid-v { stroke: var(--grid); stroke-width: 1; opacity: 0.65; }
.base-line { stroke: var(--border-strong); stroke-width: 1; opacity: 0.7; }
.crosshair { stroke: var(--muted); stroke-width: 1; stroke-dasharray: 3 3; pointer-events: none; }
table { width: 100%; border-collapse: collapse; font-size: 12.8px; font-variant-numeric: tabular-nums; }
th {
  text-align: left; font-size: 11.8px; font-weight: 600; color: var(--text2);
  padding: 10px 14px; border-bottom: 1px solid var(--border); background: var(--elev);
}
th.num, td.num { text-align: right; }
td { padding: 10px 14px; border-bottom: 1px solid var(--border); }
tr:last-child td { border-bottom: 0; }
.muted { color: var(--muted); font-weight: 400; }
.delta { display: inline-block; padding: 2px 8px; border-radius: 6px; font-weight: 600; font-size: 12px; }
.delta-up { background: var(--up-bg); color: var(--up-fg); }
.delta-down { background: var(--dn-bg); color: var(--dn-fg); }
.delta-flat { background: var(--accent-soft); color: var(--text2); }
#tooltip {
  position: fixed; pointer-events: none; z-index: 999; display: none;
  background: var(--tip-bg); color: var(--tip-fg); border: 1px solid rgba(255,255,255,0.14);
  border-radius: 10px; padding: 9px 12px; font-size: 12px; min-width: 200px;
  box-shadow: 0 12px 30px rgba(0,0,0,0.38); font-variant-numeric: tabular-nums; backdrop-filter: blur(8px);
}
.tip-hdr { font-weight: 600; margin-bottom: 6px; padding-bottom: 5px; border-bottom: 1px solid rgba(255,255,255,0.12); color: #CBD5E1; }
.tip-row { display: flex; justify-content: space-between; align-items: center; gap: 16px; margin: 3px 0; }
.tip-name { display: inline-flex; align-items: center; gap: 6px; }
.footer { text-align: center; font-size: 11.5px; color: var(--muted); margin-top: 14px; }
@media print {
  body { background: #FFF; padding: 10px; }
  .toolbar { display: none; }
  .card, .kpi { box-shadow: none; break-inside: avoid; }
}
)CSS";
    html += "</style>\n</head>\n<body>\n<div class=\"wrap\">\n";

    html += "<div class=\"header\"><div><div class=\"title-row\"><h1 class=\"title\">";
    html += useZh ? "软件系统资源监测报告" : "Software Resource Monitoring Report";
    html += "</h1><span class=\"brand-pill\">WinMonitor</span></div><div class=\"meta\">";
    html += metaBuf;
    html += "</div>";
    if (!cpuBrand.empty()) {
        html += "<div class=\"cpu-tag\">";
        html += cpuBrand;
        html += "</div>";
    }
    html += "</div><div class=\"toolbar\">";
    html += "<button class=\"btn\" id=\"btnSys\">";
    html += useZh ? "系统基线: 关" : "System Baseline: Off";
    html += "</button><button class=\"btn\" id=\"btnTheme\">";
    html += useZh ? "切换深/浅主题" : "Toggle Theme";
    html += "</button><button class=\"btn\" onclick=\"window.print()\">";
    html += useZh ? "打印 / 另存 PDF" : "Print / Save PDF";
    html += "</button></div></div>\n";

    html += kpiCardsHtml;
    html += "<div class=\"legend\" id=\"legend\"></div>\n";

    html += "<div class=\"grid\">\n";
    html += "<div class=\"card\"><div class=\"card-hdr\"><span class=\"card-title-wrap\"><span class=\"card-accent\" style=\"background:var(--blue)\"></span><span class=\"card-title\">";
    html += useZh ? "CPU 占用趋势 (%)" : "CPU Utilization (%)";
    html += "</span></span><span class=\"card-peak\" id=\"peak-cpu\"></span></div><div class=\"chart-box\" id=\"chart-cpu\"></div></div>\n";

    html += "<div class=\"card\"><div class=\"card-hdr\"><span class=\"card-title-wrap\"><span class=\"card-accent\" style=\"background:var(--purple)\"></span><span class=\"card-title\">";
    html += useZh ? "私有内存占用趋势 (Private Working Set)" : "Private Memory Usage (Working Set)";
    html += "</span></span><span class=\"card-peak\" id=\"peak-mem\"></span></div><div class=\"chart-box\" id=\"chart-mem\"></div></div>\n";

    html += "<div class=\"card\"><div class=\"card-hdr\"><span class=\"card-title-wrap\"><span class=\"card-accent\" style=\"background:var(--green)\"></span><span class=\"card-title\">";
    html += useZh ? "磁盘 I/O 速率趋势" : "Disk I/O Throughput";
    html += "</span></span><span class=\"card-peak\" id=\"peak-disk\"></span></div><div class=\"chart-box\" id=\"chart-disk\"></div></div>\n";

    html += "<div class=\"card\"><div class=\"card-hdr\"><span class=\"card-title-wrap\"><span class=\"card-accent\" style=\"background:var(--cyan)\"></span><span class=\"card-title\" id=\"title-extra\">";
    html += useZh ? "提交内存 / 线程 / 句柄趋势" : "Commit / Threads / Handles";
    html += "</span></span><div class=\"sub-tabs\" id=\"extraTabs\">";
    html += useZh
        ? "<button class=\"sub-tab active\" data-m=\"commit\">提交内存</button><button class=\"sub-tab\" data-m=\"threads\">线程</button><button class=\"sub-tab\" data-m=\"handles\">句柄</button>"
        : "<button class=\"sub-tab active\" data-m=\"commit\">Commit</button><button class=\"sub-tab\" data-m=\"threads\">Threads</button><button class=\"sub-tab\" data-m=\"handles\">Handles</button>";
    html += "</div></div><div class=\"chart-box\" id=\"chart-extra\"></div></div>\n";
    html += "</div>\n";

    html += "<div class=\"card\" style=\"padding:0;overflow:hidden\">\n<table>\n<thead><tr><th>";
    html += useZh ? "监测软件" : "Application";
    html += "</th><th class=\"num\">";
    html += useZh ? "CPU 平均 / 峰值" : "CPU Avg / Peak";
    html += "</th><th class=\"num\">";
    html += useZh ? "私有内存 平均 / 峰值" : "Memory Avg / Peak";
    html += "</th><th class=\"num\">";
    html += useZh ? "内存变化 Δ" : "Mem Delta";
    html += "</th><th class=\"num\">";
    html += useZh ? "磁盘 I/O 平均 / 峰值" : "Disk I/O Avg / Peak";
    html += "</th><th class=\"num\">";
    html += useZh ? "峰值 进程 / 线程 / 句柄" : "Peak Procs / Thrds / Hndls";
    html += "</th></tr></thead>\n<tbody>\n";
    html += tableRowsHtml;
    html += "</tbody>\n</table>\n</div>\n";

    html += "<div class=\"footer\">Generated by WinMonitor · ";
    html += useZh ? "点击上方图例可显示/隐藏单个软件曲线，鼠标悬停图表可同步查看精确采样点" : "Click legend chips to toggle apps; hover charts for synchronized crosshair values";
    html += "</div>\n</div>\n<div id=\"tooltip\"></div>\n<script>\nconst DATA = ";
    html += json;
    html += ";\nconst USE_ZH = ";
    html += useZh ? "true" : "false";
    html += ";\n";
    html += R"JS(
let showSys = false;
let extraMetric = 'commit';
let hoverIdx = -1;
const visible = DATA.targets.map(t => t.visible !== false);

function isDark() { return document.documentElement.getAttribute('data-theme') === 'dark'; }
function colOf(i) { return isDark() ? DATA.targets[i].colorDark : DATA.targets[i].colorLight; }
function fmtMem(mb) { return mb >= 1024 ? (mb / 1024).toFixed(2) + ' GB' : (mb >= 100 ? mb.toFixed(0) : mb.toFixed(1)) + ' MB'; }
function fmtDisk(kb) { return kb >= 1024 ? (kb / 1024).toFixed(2) + ' MB/s' : (kb >= 100 ? kb.toFixed(0) : kb.toFixed(1)) + ' KB/s'; }
function niceMax(peak, floorMin, cap) {
  let v = Math.max(peak * 1.18, floorMin);
  if (cap && v > cap) v = cap;
  const p = Math.pow(10, Math.floor(Math.log10(v)));
  const f = v / p;
  const nf = f <= 1 ? 1 : f <= 1.5 ? 1.5 : f <= 2 ? 2 : f <= 2.5 ? 2.5 : f <= 3 ? 3 : f <= 4 ? 4 : f <= 5 ? 5 : f <= 8 ? 8 : 10;
  let r = nf * p;
  if (cap && r > cap) r = cap;
  return r;
}
function fmtElapsed(sec) {
  const s = Math.max(0, Math.round(sec));
  const h = Math.floor(s / 3600), m = Math.floor((s % 3600) / 60), r = s % 60;
  const p2 = n => (n < 10 ? '0' : '') + n;
  return h > 0 ? (h + ':' + p2(m) + ':' + p2(r)) : (p2(m) + ':' + p2(r));
}
function monotonePath(pts, minY, maxY) {
  const n = pts.length;
  if (n === 0) return '';
  if (n === 1) return 'M' + pts[0][0].toFixed(1) + ',' + pts[0][1].toFixed(1);
  if (n === 2) return 'M' + pts[0][0].toFixed(1) + ',' + pts[0][1].toFixed(1) + ' L' + pts[1][0].toFixed(1) + ',' + pts[1][1].toFixed(1);
  const d = new Array(n - 1);
  for (let i = 0; i < n - 1; i++) {
    const dx = pts[i + 1][0] - pts[i][0];
    d[i] = dx > 1e-4 ? (pts[i + 1][1] - pts[i][1]) / dx : 0;
  }
  const m = new Array(n);
  m[0] = d[0]; m[n - 1] = d[n - 2];
  for (let i = 1; i < n - 1; i++) m[i] = (d[i - 1] * d[i] <= 0) ? 0 : 0.5 * (d[i - 1] + d[i]);
  for (let i = 0; i < n - 1; i++) {
    if (Math.abs(d[i]) < 1e-6) { m[i] = 0; m[i + 1] = 0; }
    else {
      const a = m[i] / d[i], b = m[i + 1] / d[i], h2 = a * a + b * b;
      if (h2 > 9) { const t = 3 / Math.sqrt(h2); m[i] = t * a * d[i]; m[i + 1] = t * b * d[i]; }
    }
  }
  const clampY = y => Math.max(minY, Math.min(maxY, y));
  let s = 'M' + pts[0][0].toFixed(1) + ',' + pts[0][1].toFixed(1);
  for (let i = 0; i < n - 1; i++) {
    const dx = pts[i + 1][0] - pts[i][0];
    const c1x = pts[i][0] + dx / 3, c1y = clampY(pts[i][1] + m[i] * dx / 3);
    const c2x = pts[i + 1][0] - dx / 3, c2y = clampY(pts[i + 1][1] - m[i + 1] * dx / 3);
    s += ' C' + c1x.toFixed(1) + ',' + c1y.toFixed(1) + ' ' + c2x.toFixed(1) + ',' + c2y.toFixed(1) + ' ' +
         pts[i + 1][0].toFixed(1) + ',' + pts[i + 1][1].toFixed(1);
  }
  return s;
}

function renderLegend() {
  const el = document.getElementById('legend');
  el.innerHTML = '';
  DATA.targets.forEach((t, i) => {
    const chip = document.createElement('div');
    chip.className = 'chip' + (visible[i] ? '' : ' off');
    chip.innerHTML = '<span class="swatch" style="background:' + colOf(i) + '"></span><span></span>';
    chip.lastChild.textContent = t.name;
    chip.onclick = () => {
      if (visible[i] && visible.filter(Boolean).length <= 1) return;
      visible[i] = !visible[i];
      renderAll();
    };
    el.appendChild(chip);
  });
}

function drawChart(containerId, metricKey, fmtVal, floorMin, hardCap, peakElId, sysArr) {
  const box = document.getElementById(containerId);
  const W = Math.max(320, box.clientWidth || 580);
  const H = Math.max(190, box.clientHeight || 245);
  const padL = 62, padR = 14, padT = 14, padB = 26;
  const cw = W - padL - padR, ch = H - padT - padB;
  const N = DATA.t.length;
  if (N === 0) return;

  let rawPeak = 0, peakSeries = -1, peakK = -1;
  DATA.series.forEach((s, i) => {
    if (!visible[i]) return;
    const arr = s[metricKey];
    for (let k = 0; k < arr.length; k++) {
      if (arr[k] > rawPeak) { rawPeak = arr[k]; peakSeries = i; peakK = k; }
    }
  });
  let sysPeak = 0;
  if (showSys && sysArr) {
    for (let k = 0; k < sysArr.length; k++) if (sysArr[k] > sysPeak) sysPeak = sysArr[k];
  }
  const yMax = niceMax(Math.max(rawPeak, sysPeak), floorMin, hardCap);
  if (peakElId) {
    document.getElementById(peakElId).textContent = (USE_ZH ? '峰值 ' : 'Peak ') + fmtVal(rawPeak);
  }

  const xOf = k => padL + (N > 1 ? (k / (N - 1)) * cw : cw * 0.5);
  const yOf = v => padT + ch - Math.min(1, Math.max(0, v / yMax)) * ch;
  const activeCount = visible.filter(Boolean).length;
  const topOp = activeCount === 1 ? '0.24' : (activeCount === 2 ? '0.16' : '0.11');

  let defs = '<defs>';
  DATA.series.forEach((_, i) => {
    if (!visible[i]) return;
    const col = colOf(i);
    defs += '<linearGradient id="g-' + containerId + '-' + i + '" x1="0" y1="0" x2="0" y2="1">' +
            '<stop offset="0%" stop-color="' + col + '" stop-opacity="' + topOp + '"/>' +
            '<stop offset="65%" stop-color="' + col + '" stop-opacity="0.03"/>' +
            '<stop offset="100%" stop-color="' + col + '" stop-opacity="0"/>' +
            '</linearGradient>';
  });
  defs += '</defs>';

  let svg = '<svg viewBox="0 0 ' + W + ' ' + H + '">' + defs;
  // Horizontal dashed grid + Y labels
  for (let g = 0; g <= 4; g++) {
    const val = (yMax * g) / 4;
    const y = yOf(val);
    svg += '<line class="' + (g === 0 ? 'base-line' : 'grid-line') + '" x1="' + padL + '" y1="' + y.toFixed(1) + '" x2="' + (W - padR) + '" y2="' + y.toFixed(1) + '"/>';
    svg += '<text class="axis-lbl" x="' + (padL - 8) + '" y="' + (y + 3.5).toFixed(1) + '" text-anchor="end">' + fmtVal(val) + '</text>';
  }
  // Vertical time guides + X labels
  const xTicks = Math.min(5, N);
  for (let i = 0; i < xTicks; i++) {
    const k = xTicks > 1 ? Math.round((i * (N - 1)) / (xTicks - 1)) : 0;
    const x = xOf(k);
    if (i > 0 && i < xTicks - 1) {
      svg += '<line class="grid-v" x1="' + x.toFixed(1) + '" y1="' + padT + '" x2="' + x.toFixed(1) + '" y2="' + (padT + ch) + '"/>';
    }
    const anchor = i === 0 ? 'start' : (i === xTicks - 1 ? 'end' : 'middle');
    svg += '<text class="axis-lbl" x="' + x.toFixed(1) + '" y="' + (H - 5) + '" text-anchor="' + anchor + '">' + DATA.clock[k] + '</text>';
  }

  // Optional System Baseline
  if (showSys && sysArr && N > 1) {
    const sPts = sysArr.map((v, k) => [xOf(k), yOf(v)]);
    svg += '<path fill="none" stroke="var(--muted)" stroke-width="1.3" stroke-dasharray="4 3" opacity="0.65" d="' + monotonePath(sPts, padT, padT + ch) + '"/>';
  }

  // App series (smooth monotone cubic Bezier + luminous vertical gradient fill)
  DATA.series.forEach((s, i) => {
    if (!visible[i]) return;
    const arr = s[metricKey];
    const col = colOf(i);
    if (N === 1) {
      svg += '<circle cx="' + xOf(0).toFixed(1) + '" cy="' + yOf(arr[0]).toFixed(1) + '" r="4" fill="' + col + '"/>';
      return;
    }
    const pts = arr.map((v, k) => [xOf(k), yOf(v)]);
    const dLine = monotonePath(pts, padT, padT + ch);
    const dArea = dLine + ' L' + xOf(N - 1).toFixed(1) + ',' + (padT + ch).toFixed(1) +
                  ' L' + xOf(0).toFixed(1) + ',' + (padT + ch).toFixed(1) + ' Z';
    svg += '<path fill="url(#g-' + containerId + '-' + i + ')" d="' + dArea + '"/>';
    svg += '<path fill="none" stroke="' + col + '" stroke-width="2.15" stroke-linejoin="round" stroke-linecap="round" d="' + dLine + '"/>';
  });

  // Highlight global peak dot when not hovering
  if (hoverIdx < 0 && peakSeries >= 0 && peakK >= 0 && rawPeak > 0) {
    const px = xOf(peakK), py = yOf(rawPeak), pc = colOf(peakSeries);
    svg += '<circle cx="' + px.toFixed(1) + '" cy="' + py.toFixed(1) + '" r="7" fill="' + pc + '" fill-opacity="0.22"/>';
    svg += '<circle cx="' + px.toFixed(1) + '" cy="' + py.toFixed(1) + '" r="3.6" fill="' + pc + '" stroke="var(--surface)" stroke-width="1.8"/>';
  }

  // Synchronized crosshair
  if (hoverIdx >= 0 && hoverIdx < N) {
    const cx = xOf(hoverIdx);
    svg += '<line class="crosshair" x1="' + cx.toFixed(1) + '" y1="' + padT + '" x2="' + cx.toFixed(1) + '" y2="' + (padT + ch) + '"/>';
    DATA.series.forEach((s, i) => {
      if (!visible[i]) return;
      const cy = yOf(s[metricKey][hoverIdx]);
      svg += '<circle cx="' + cx.toFixed(1) + '" cy="' + cy.toFixed(1) + '" r="4.2" fill="' + colOf(i) + '" stroke="var(--surface)" stroke-width="1.8"/>';
    });
  }

  svg += '<rect class="hit" x="' + padL + '" y="' + padT + '" width="' + cw + '" height="' + ch + '" fill="transparent" style="cursor:crosshair"/>';
  svg += '</svg>';
  box.innerHTML = svg;

  const hit = box.querySelector('.hit');
  hit.onmousemove = e => {
    const rect = hit.getBoundingClientRect();
    const frac = Math.min(1, Math.max(0, (e.clientX - rect.left) / Math.max(1, rect.width)));
    const idx = Math.round(frac * (N - 1));
    if (idx !== hoverIdx) { hoverIdx = idx; renderCharts(); }
    showTooltip(e.clientX, e.clientY, idx, metricKey, fmtVal, sysArr);
  };
  hit.onmouseleave = () => {
    hoverIdx = -1;
    document.getElementById('tooltip').style.display = 'none';
    renderCharts();
  };
}

function showTooltip(mx, my, idx, metricKey, fmtVal, sysArr) {
  const tip = document.getElementById('tooltip');
  let h = '<div class="tip-hdr">' + DATA.clock[idx] + ' (+' + fmtElapsed(DATA.t[idx]) + ')</div>';
  DATA.targets.forEach((t, i) => {
    if (!visible[i]) return;
    h += '<div class="tip-row"><span class="tip-name"><span class="swatch" style="background:' + colOf(i) + '"></span>' +
         t.name.replace(/&/g,'&amp;').replace(/</g,'&lt;') + '</span><strong>' + fmtVal(DATA.series[i][metricKey][idx]) + '</strong></div>';
  });
  if (showSys && sysArr) {
    h += '<div class="tip-row" style="opacity:.75;margin-top:4px;border-top:1px solid rgba(255,255,255,.1);padding-top:4px"><span>' +
         (USE_ZH ? '系统总计' : 'System Total') + '</span><span>' + fmtVal(sysArr[idx]) + '</span></div>';
  }
  tip.innerHTML = h;
  tip.style.display = 'block';
  const tw = tip.offsetWidth, th = tip.offsetHeight;
  let tx = mx + 14, ty = my + 14;
  if (tx + tw > window.innerWidth - 10) tx = mx - tw - 14;
  if (ty + th > window.innerHeight - 10) ty = my - th - 14;
  tip.style.left = Math.max(8, tx) + 'px';
  tip.style.top  = Math.max(8, ty) + 'px';
}

function renderCharts() {
  drawChart('chart-cpu', 'cpu', v => v.toFixed(1) + '%', 10, 100, 'peak-cpu', DATA.sysCpu);
  drawChart('chart-mem', 'mem', fmtMem, 32, 0, 'peak-mem', null);
  drawChart('chart-disk', 'disk', fmtDisk, 16, 0, 'peak-disk', null);
  if (extraMetric === 'commit') {
    drawChart('chart-extra', 'commit', fmtMem, 32, 0, null, null);
  } else if (extraMetric === 'threads') {
    drawChart('chart-extra', 'threads', v => Math.round(v) + '', 10, 0, null, null);
  } else {
    drawChart('chart-extra', 'handles', v => Math.round(v) + '', 50, 0, null, null);
  }
}

function renderAll() { renderLegend(); renderCharts(); }

document.getElementById('btnSys').onclick = function() {
  showSys = !showSys;
  this.classList.toggle('active', showSys);
  this.textContent = USE_ZH ? ('系统基线: ' + (showSys ? '开' : '关')) : ('System Baseline: ' + (showSys ? 'On' : 'Off'));
  renderCharts();
};
document.getElementById('btnTheme').onclick = () => {
  document.documentElement.setAttribute('data-theme', isDark() ? 'light' : 'dark');
  renderAll();
};
document.querySelectorAll('#extraTabs .sub-tab').forEach(btn => {
  btn.onclick = () => {
    extraMetric = btn.getAttribute('data-m');
    document.querySelectorAll('#extraTabs .sub-tab').forEach(b => b.classList.toggle('active', b === btn));
    renderCharts();
  };
});
window.addEventListener('resize', renderCharts);
renderAll();
</script>
</body>
</html>
)JS";

    return WriteUtf8ReportFile(outPath, html);
}

bool ResourceRecorder::ExportPngChartReport(
    ID2D1Factory* d2dFactory,
    IDWriteFactory* dwriteFactory,
    const ThemePalette& theme,
    const RecordingSession& sess,
    const std::wstring& outPath) {
    if (!d2dFactory || !dwriteFactory || sess.samples.empty() || sess.targets.empty() || outPath.empty()) {
        return false;
    }

    constexpr uint32_t kW = 1800;
    constexpr uint32_t kH = 1140;
    const float W = static_cast<float>(kW);
    const float H = static_cast<float>(kH);

    D2D1_RENDER_TARGET_PROPERTIES rtProps = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_SOFTWARE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE),
        96.0f, 96.0f);
    ComPtr<ID2D1DCRenderTarget> dcRt;
    if (FAILED(d2dFactory->CreateDCRenderTarget(&rtProps, dcRt.GetAddressOf())) || !dcRt) {
        return false;
    }
    dcRt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

    HDC scr   = GetDC(nullptr);
    HDC memDc = CreateCompatibleDC(scr);
    ReleaseDC(nullptr, scr);
    if (!memDc) return false;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = static_cast<LONG>(kW);
    bmi.bmiHeader.biHeight      = -static_cast<LONG>(kH); // Top-down BGRA32
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP hBmp = CreateDIBSection(memDc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!hBmp || !bits) {
        DeleteDC(memDc);
        return false;
    }
    HGDIOBJ oldObj = SelectObject(memDc, hBmp);

    const wchar_t* locale = I18n::GetLocaleName();
    auto mkFmt = [&](const wchar_t* face, DWRITE_FONT_WEIGHT wt, float sz, ComPtr<IDWriteTextFormat>& out) {
        dwriteFactory->CreateTextFormat(face, nullptr, wt, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, sz, locale, out.GetAddressOf());
        if (!out) {
            dwriteFactory->CreateTextFormat(L"Segoe UI", nullptr, wt, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, sz, locale, out.GetAddressOf());
        }
        if (out) {
            out->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            DWRITE_TRIMMING trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
            ComPtr<IDWriteInlineObject> ell;
            dwriteFactory->CreateEllipsisTrimmingSign(out.Get(), ell.GetAddressOf());
            out->SetTrimming(&trim, ell.Get());
        }
    };

    ComPtr<IDWriteTextFormat> fmtTitle, fmtSub, fmtKpiVal, fmtCardHdr, fmtAxis, fmtTable, fmtBold, fmtPill;
    mkFmt(L"Segoe UI Variable Display", DWRITE_FONT_WEIGHT_BOLD,      26.0f, fmtTitle);
    mkFmt(L"Segoe UI Variable Text",    DWRITE_FONT_WEIGHT_NORMAL,    13.2f, fmtSub);
    mkFmt(L"Segoe UI Variable Display", DWRITE_FONT_WEIGHT_BOLD,      23.0f, fmtKpiVal);
    mkFmt(L"Segoe UI Variable Text",    DWRITE_FONT_WEIGHT_SEMI_BOLD, 15.2f, fmtCardHdr);
    mkFmt(L"Segoe UI Variable Text",    DWRITE_FONT_WEIGHT_NORMAL,    11.5f, fmtAxis);
    mkFmt(L"Segoe UI Variable Text",    DWRITE_FONT_WEIGHT_NORMAL,    13.2f, fmtTable);
    mkFmt(L"Segoe UI Variable Text",    DWRITE_FONT_WEIGHT_SEMI_BOLD, 13.2f, fmtBold);
    mkFmt(L"Segoe UI Variable Text",    DWRITE_FONT_WEIGHT_SEMI_BOLD, 11.5f, fmtPill);

    ComPtr<ID2D1SolidColorBrush> brush;
    dcRt->CreateSolidColorBrush(theme.textPrimary, brush.GetAddressOf());

    ComPtr<ID2D1StrokeStyle> roundStroke, dashStroke;
    {
        D2D1_STROKE_STYLE_PROPERTIES rp = D2D1::StrokeStyleProperties(
            D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
            D2D1_LINE_JOIN_ROUND, 2.0f, D2D1_DASH_STYLE_SOLID, 0.0f);
        d2dFactory->CreateStrokeStyle(rp, nullptr, 0, roundStroke.GetAddressOf());
        float dashes[2] = { 3.5f, 3.5f };
        D2D1_STROKE_STYLE_PROPERTIES dp = D2D1::StrokeStyleProperties(
            D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT,
            D2D1_LINE_JOIN_MITER, 2.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f);
        d2dFactory->CreateStrokeStyle(dp, dashes, 2, dashStroke.GetAddressOf());
    }

    IconBitmapCache iconCache(16);

    RECT bindRc{ 0, 0, static_cast<LONG>(kW), static_cast<LONG>(kH) };
    dcRt->BindDC(memDc, &bindRc);
    dcRt->BeginDraw();

    // Soft ambient backdrop gradient for executive depth
    {
        D2D1_COLOR_F bgTop = theme.bgWindow;
        D2D1_COLOR_F bgBot = theme.isDark ? ColorHex(0x111318) : ColorHex(0xEAECEF);
        D2D1_GRADIENT_STOP bgStops[2] = { { 0.0f, bgTop }, { 1.0f, bgBot } };
        ComPtr<ID2D1GradientStopCollection> sc;
        ComPtr<ID2D1LinearGradientBrush> gb;
        if (SUCCEEDED(dcRt->CreateGradientStopCollection(bgStops, 2, sc.GetAddressOf())) &&
            SUCCEEDED(dcRt->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(0.0f, 0.0f), D2D1::Point2F(0.0f, H)),
                sc.Get(), gb.GetAddressOf()))) {
            dcRt->FillRectangle(D2D1::RectF(0.0f, 0.0f, W, H), gb.Get());
        } else {
            dcRt->Clear(theme.bgWindow);
        }
    }

    auto drawCardBase = [&](const D2D1_RECT_F& rc, float radius = 12.0f) {
        if (!theme.isDark) {
            brush->SetColor(ColorHex(0x0F172A, 0.045f));
            dcRt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rc.left + 1.0f, rc.top + 3.0f, rc.right - 1.0f, rc.bottom + 3.5f), radius, radius), brush.Get());
            brush->SetColor(ColorHex(0x0F172A, 0.025f));
            dcRt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rc.left, rc.top + 1.0f, rc.right, rc.bottom + 1.5f), radius, radius), brush.Get());
        } else {
            brush->SetColor(ColorHex(0x000000, 0.24f));
            dcRt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rc.left + 1.0f, rc.top + 3.0f, rc.right - 1.0f, rc.bottom + 3.5f), radius, radius), brush.Get());
        }
        brush->SetColor(theme.bgSurface);
        dcRt->FillRoundedRectangle(D2D1::RoundedRect(rc, radius, radius), brush.Get());
    };

    const float pad = 32.0f;
    const bool useZh = (I18n::ActiveLangIndex() <= 1);
    const SessionKpiHighlights kpi = ComputeSessionHighlights(sess);

    // 1. Executive Header + Brand Pill
    if (brush && fmtTitle && fmtSub) {
        const wchar_t* titleTxt = useZh ? L"软件系统资源监测报告" : L"Software Resource Monitoring Report";
        fmtTitle->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtTitle->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush->SetColor(theme.textPrimary);
        dcRt->DrawTextW(titleTxt, static_cast<UINT32>(std::wcslen(titleTxt)), fmtTitle.Get(),
                        D2D1::RectF(pad, 20.0f, W - 260.0f, 54.0f), brush.Get());

        // Top-right WinMonitor brand badge
        D2D1_RECT_F rcBrand = D2D1::RectF(W - pad - 134.0f, 24.0f, W - pad, 52.0f);
        brush->SetColor(theme.bgSurface);
        dcRt->FillRoundedRectangle(D2D1::RoundedRect(rcBrand, 14.0f, 14.0f), brush.Get());
        brush->SetColor(theme.borderSubtle);
        dcRt->DrawRoundedRectangle(D2D1::RoundedRect(rcBrand, 14.0f, 14.0f), brush.Get(), 1.0f);
        brush->SetColor(theme.chartBlue);
        dcRt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(rcBrand.left + 16.0f, 38.0f), 4.2f, 4.2f), brush.Get());
        if (fmtBold) {
            fmtBold->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtBold->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush->SetColor(theme.textPrimary);
            dcRt->DrawTextW(L"WinMonitor", 10, fmtBold.Get(),
                            D2D1::RectF(rcBrand.left + 27.0f, rcBrand.top, rcBrand.right - 10.0f, rcBrand.bottom), brush.Get());
        }

        wchar_t meta[360]{};
        const double ramGb = static_cast<double>(sess.sysTotalMemBytes) / (1024.0 * 1024.0 * 1024.0);
        std::swprintf(
            meta, 360,
            useZh ? L"%s — %s   ·   监测时长 %s   ·   %zu 次采样 (%.1fs)   ·   %s  (%.1f GB RAM)"
                  : L"%s — %s   ·   Duration %s   ·   %zu samples (%.1fs)   ·   %s  (%.1f GB RAM)",
            FormatSessionTimestamp(sess.startLocalTime).c_str(),
            FormatSessionTimestamp(sess.endLocalTime).c_str(),
            FormatElapsedShort(sess.actualDurationSec).c_str(),
            sess.samples.size(),
            static_cast<double>(sess.intervalMs) / 1000.0,
            sess.cpuBrand.c_str(),
            ramGb);
        fmtSub->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
        fmtSub->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush->SetColor(theme.textSecondary);
        dcRt->DrawTextW(meta, static_cast<UINT32>(std::wcslen(meta)), fmtSub.Get(),
                        D2D1::RectF(pad, 56.0f, W - pad, 76.0f), brush.Get());
    }

    // 2. Top 4 Executive KPI Highlight Cards
    const float kpiTop = 88.0f;
    const float kpiH   = 74.0f;
    const float kpiGap = 16.0f;
    const float kpiW   = (W - pad * 2.0f - kpiGap * 3.0f) / 4.0f;
    {
        struct KpiSpec {
            const wchar_t* label;
            std::wstring   value;
            std::wstring   sub;
            D2D1_COLOR_F   accent;
            bool           colorVal;
        };
        wchar_t b1[64]{}, s1[128]{}, s2[128]{}, b3[64]{}, s4[128]{};
        std::swprintf(b1, 64, L"%.1f%%", static_cast<double>(kpi.cpuPeak));
        std::swprintf(s1, 128, useZh ? L"均值 %.1f%%  ·  %s" : L"Avg %.1f%%  ·  %s", static_cast<double>(kpi.cpuAvgTop), kpi.cpuPeakApp.c_str());
        std::swprintf(s2, 128, useZh ? L"均值 %s  ·  %s" : L"Avg %s  ·  %s", FormatMemMbCompact(kpi.memAvgTopMb).c_str(), kpi.memPeakApp.c_str());
        std::swprintf(b3, 64, L"%+.1f MB", static_cast<double>(kpi.maxSignedDeltaMb));
        std::swprintf(s4, 128, useZh ? L"均值 %s  ·  %s" : L"Avg %s  ·  %s", FormatDiskKbCompact(kpi.diskAvgTopKb).c_str(), kpi.diskPeakApp.c_str());

        D2D1_COLOR_F deltaCol = (kpi.maxSignedDeltaMb >= 10.0f) ? theme.red :
                                ((kpi.maxSignedDeltaMb <= -10.0f) ? theme.green : theme.cyan);
        KpiSpec specs[4] = {
            { useZh ? L"CPU 峰值占用" : L"Peak CPU Usage",        b1,                                      s1,            theme.chartBlue, false },
            { useZh ? L"私有内存峰值" : L"Peak Private Memory",   FormatMemMbCompact(kpi.memPeakMb),       s2,            theme.purple,    false },
            { useZh ? L"最大内存变化 Δ" : L"Max Memory Delta",    b3,                                      kpi.deltaApp,  deltaCol,        std::abs(kpi.maxSignedDeltaMb) >= 10.0f },
            { useZh ? L"磁盘 I/O 峰值" : L"Peak Disk I/O",        FormatDiskKbCompact(kpi.diskPeakKb),     s4,            theme.green,     false }
        };

        for (int i = 0; i < 4; ++i) {
            float kx = pad + static_cast<float>(i) * (kpiW + kpiGap);
            D2D1_RECT_F rcK = D2D1::RectF(kx, kpiTop, kx + kpiW, kpiTop + kpiH);
            drawCardBase(rcK, 10.0f);

            // Crisp left vertical accent bar
            brush->SetColor(specs[i].accent);
            dcRt->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(rcK.left + 1.0f, rcK.top + 13.0f, rcK.left + 4.8f, rcK.bottom - 13.0f), 2.0f, 2.0f),
                brush.Get());

            if (fmtAxis) {
                fmtAxis->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtAxis->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush->SetColor(theme.textSecondary);
                dcRt->DrawTextW(specs[i].label, static_cast<UINT32>(std::wcslen(specs[i].label)), fmtAxis.Get(),
                                D2D1::RectF(rcK.left + 18.0f, rcK.top + 8.0f, rcK.right - 14.0f, rcK.top + 24.0f), brush.Get());
            }
            if (fmtKpiVal) {
                fmtKpiVal->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtKpiVal->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush->SetColor(specs[i].colorVal ? specs[i].accent : theme.textPrimary);
                dcRt->DrawTextW(specs[i].value.c_str(), static_cast<UINT32>(specs[i].value.size()), fmtKpiVal.Get(),
                                D2D1::RectF(rcK.left + 18.0f, rcK.top + 24.0f, rcK.right - 14.0f, rcK.top + 52.0f), brush.Get());
            }
            if (fmtAxis) {
                fmtAxis->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
                fmtAxis->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush->SetColor(theme.textMuted);
                dcRt->DrawTextW(specs[i].sub.c_str(), static_cast<UINT32>(specs[i].sub.size()), fmtAxis.Get(),
                                D2D1::RectF(rcK.left + 18.0f, rcK.bottom - 22.0f, rcK.right - 14.0f, rcK.bottom - 6.0f), brush.Get());
            }
            brush->SetColor(theme.borderSubtle);
            dcRt->DrawRoundedRectangle(D2D1::RoundedRect(rcK, 10.0f, 10.0f), brush.Get(), 1.0f);
        }
    }

    // 3. Color Legend Chips Strip (with native App Icons!)
    float legendY = kpiTop + kpiH + 14.0f;
    float lx = pad;
    for (size_t a = 0; a < sess.targets.size() && lx < W - pad - 90.0f; ++a) {
        const auto& t = sess.targets[a];
        if (!t.visibleInChart) continue;
        float textW = 90.0f;
        if (fmtBold) {
            ComPtr<IDWriteTextLayout> tl;
            if (SUCCEEDED(dwriteFactory->CreateTextLayout(t.displayName.c_str(), static_cast<UINT32>(t.displayName.size()),
                                                          fmtBold.Get(), 240.0f, 24.0f, tl.GetAddressOf())) && tl) {
                DWRITE_TEXT_METRICS tm{};
                tl->GetMetrics(&tm);
                textW = std::min(240.0f, tm.widthIncludingTrailingWhitespace);
            }
        }
        ID2D1Bitmap* iconBmp = iconCache.GetOrLoadIcon(dcRt.Get(), t.iconExePath, 20);
        float chipW = textW + (iconBmp ? 54.0f : 34.0f);
        if (lx + chipW > W - pad) break;
        D2D1_RECT_F rcChip = D2D1::RectF(lx, legendY, lx + chipW, legendY + 28.0f);
        brush->SetColor(theme.bgSurface);
        dcRt->FillRoundedRectangle(D2D1::RoundedRect(rcChip, 14.0f, 14.0f), brush.Get());
        brush->SetColor(theme.borderSubtle);
        dcRt->DrawRoundedRectangle(D2D1::RoundedRect(rcChip, 14.0f, 14.0f), brush.Get(), 1.0f);

        brush->SetColor(SeriesColorD2D(a, theme.isDark));
        dcRt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(lx + 13.0f, legendY + 14.0f), 4.4f, 4.4f), brush.Get());
        float nameX = lx + 23.0f;
        if (iconBmp) {
            dcRt->DrawBitmap(iconBmp, D2D1::RectF(nameX, legendY + 6.0f, nameX + 16.0f, legendY + 22.0f), 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            nameX += 21.0f;
        }
        if (fmtBold) {
            fmtBold->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtBold->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush->SetColor(theme.textPrimary);
            dcRt->DrawTextW(t.displayName.c_str(), static_cast<UINT32>(t.displayName.size()), fmtBold.Get(),
                            D2D1::RectF(nameX, legendY, rcChip.right - 10.0f, legendY + 28.0f), brush.Get());
        }
        lx += chipW + 10.0f;
    }

    // 4. 2x2 Studio-Grade Smooth Bezier Charts with Luminous Gradients & Peak Callouts
    const size_t shownRows = std::min<size_t>(sess.targets.size(), 6);
    const float tableH     = 38.0f + static_cast<float>(shownRows) * 34.0f + 6.0f;
    const float gridTop    = legendY + 40.0f;
    const float gridBottom = H - pad - tableH - 18.0f;
    const float gap        = 18.0f;
    const float cellW      = (W - pad * 2.0f - gap) * 0.5f;
    const float cellH      = (gridBottom - gridTop - gap) * 0.5f;

    auto drawChartPanel = [&](float px, float py, const wchar_t* title, const D2D1_COLOR_F& accentCol,
                              auto getVal, auto fmtVal, float floorMin, float hardCap) {
        D2D1_RECT_F rcCard = D2D1::RectF(px, py, px + cellW, py + cellH);
        drawCardBase(rcCard, 12.0f);

        float rawPeak = 0.0f;
        size_t peakAppIdx = 0;
        size_t peakSampleK = 0;
        bool hasPeak = false;
        size_t visibleApps = 0;
        for (size_t a = 0; a < sess.targets.size(); ++a) {
            if (!sess.targets[a].visibleInChart) continue;
            ++visibleApps;
            for (size_t k = 0; k < sess.samples.size(); ++k) {
                const auto& tk = sess.samples[k];
                if (a < tk.apps.size()) {
                    float v = getVal(tk.apps[a]);
                    if (!hasPeak || v > rawPeak) {
                        rawPeak = v;
                        peakAppIdx = a;
                        peakSampleK = k;
                        hasPeak = true;
                    }
                }
            }
        }
        const float yMax = ComputeNiceScaleMax(rawPeak, floorMin, hardCap);

        // Title + vertical accent bar
        brush->SetColor(accentCol);
        dcRt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(px + 18.0f, py + 16.0f, px + 21.8f, py + 31.0f), 2.0f, 2.0f), brush.Get());

        if (fmtCardHdr) {
            fmtCardHdr->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtCardHdr->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush->SetColor(theme.textPrimary);
            dcRt->DrawTextW(title, static_cast<UINT32>(std::wcslen(title)), fmtCardHdr.Get(),
                            D2D1::RectF(px + 29.0f, py + 10.0f, px + cellW - 180.0f, py + 38.0f), brush.Get());
        }
        if (fmtPill) {
            std::wstring peakLbl = (useZh ? L"峰值 " : L"Peak ") + fmtVal(rawPeak);
            float pW = 96.0f;
            ComPtr<IDWriteTextLayout> tl;
            if (SUCCEEDED(dwriteFactory->CreateTextLayout(peakLbl.c_str(), static_cast<UINT32>(peakLbl.size()),
                                                          fmtPill.Get(), 160.0f, 22.0f, tl.GetAddressOf())) && tl) {
                DWRITE_TEXT_METRICS tm{};
                tl->GetMetrics(&tm);
                pW = std::clamp(tm.widthIncludingTrailingWhitespace + 18.0f, 70.0f, 165.0f);
            }
            D2D1_RECT_F rcPk = D2D1::RectF(px + cellW - 18.0f - pW, py + 13.0f, px + cellW - 18.0f, py + 35.0f);
            D2D1_COLOR_F pkBg = accentCol;
            pkBg.a = theme.isDark ? 0.16f : 0.10f;
            brush->SetColor(pkBg);
            dcRt->FillRoundedRectangle(D2D1::RoundedRect(rcPk, 11.0f, 11.0f), brush.Get());
            fmtPill->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            fmtPill->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush->SetColor(accentCol);
            dcRt->DrawTextW(peakLbl.c_str(), static_cast<UINT32>(peakLbl.size()), fmtPill.Get(), rcPk, brush.Get());
        }

        D2D1_RECT_F rcPlot = D2D1::RectF(px + 84.0f, py + 48.0f, px + cellW - 22.0f, py + cellH - 32.0f);
        const float pw = rcPlot.right - rcPlot.left;
        const float ph = rcPlot.bottom - rcPlot.top;

        // Subtle clean plot backdrop (no heavy outline box!)
        D2D1_COLOR_F plotBg = theme.isDark ? ColorHex(0xFFFFFF, 0.022f) : ColorHex(0x0F172A, 0.018f);
        brush->SetColor(plotBg);
        dcRt->FillRoundedRectangle(D2D1::RoundedRect(rcPlot, 6.0f, 6.0f), brush.Get());

        // Horizontal dashed gridlines + Y-axis labels + crisp baseline
        for (int g = 0; g <= 4; ++g) {
            float ratio = static_cast<float>(g) / 4.0f;
            float val   = yMax * ratio;
            float gy    = rcPlot.bottom - ratio * ph;
            if (g == 0) {
                brush->SetColor(theme.borderStrong);
                dcRt->DrawLine(D2D1::Point2F(rcPlot.left, gy), D2D1::Point2F(rcPlot.right, gy), brush.Get(), 1.0f);
            } else {
                D2D1_COLOR_F glCol = theme.borderSubtle;
                glCol.a *= 0.9f;
                brush->SetColor(glCol);
                dcRt->DrawLine(D2D1::Point2F(rcPlot.left, gy), D2D1::Point2F(rcPlot.right, gy), brush.Get(), 1.0f, dashStroke.Get());
            }
            if (fmtAxis) {
                std::wstring lbl = fmtVal(val);
                fmtAxis->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
                fmtAxis->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush->SetColor(theme.textMuted);
                dcRt->DrawTextW(lbl.c_str(), static_cast<UINT32>(lbl.size()), fmtAxis.Get(),
                                D2D1::RectF(px + 8.0f, gy - 9.0f, rcPlot.left - 10.0f, gy + 9.0f), brush.Get());
            }
        }

        // Subtle vertical time guides + X-axis clock labels
        const size_t N = sess.samples.size();
        const int xTicks = static_cast<int>(std::min<size_t>(5, N));
        if (xTicks > 0) {
            for (int t = 0; t < xTicks; ++t) {
                size_t k = (xTicks > 1) ? (static_cast<size_t>(t) * (N - 1)) / static_cast<size_t>(xTicks - 1) : 0;
                float tx = rcPlot.left + ((N > 1) ? (static_cast<float>(k) / static_cast<float>(N - 1)) * pw : pw * 0.5f);
                if (t > 0 && t < xTicks - 1) {
                    D2D1_COLOR_F vCol = theme.borderSubtle;
                    vCol.a *= 0.65f;
                    brush->SetColor(vCol);
                    dcRt->DrawLine(D2D1::Point2F(tx, rcPlot.top), D2D1::Point2F(tx, rcPlot.bottom), brush.Get(), 1.0f);
                }
                if (fmtAxis) {
                    std::wstring clk = FormatWallClock(sess.samples[k].wallClockSecOfDay);
                    fmtAxis->SetTextAlignment(t == 0 ? DWRITE_TEXT_ALIGNMENT_LEADING :
                                              (t == xTicks - 1 ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_CENTER));
                    fmtAxis->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                    brush->SetColor(theme.textMuted);
                    float xL = (t == 0) ? tx : ((t == xTicks - 1) ? (tx - 72.0f) : (tx - 36.0f));
                    dcRt->DrawTextW(clk.c_str(), static_cast<UINT32>(clk.size()), fmtAxis.Get(),
                                    D2D1::RectF(xL, rcPlot.bottom + 5.0f, xL + 72.0f, rcPlot.bottom + 24.0f), brush.Get());
                }
            }
        }

        auto yOf = [&](float v) -> float {
            float norm = std::clamp(v / yMax, 0.0f, 1.0f);
            return rcPlot.bottom - norm * (ph - 6.0f) - 1.5f;
        };
        auto xOf = [&](size_t k) -> float {
            return rcPlot.left + ((N > 1) ? (static_cast<float>(k) / static_cast<float>(N - 1)) * pw : pw * 0.5f);
        };

        // Plot each visible series with smooth monotone cubic Bezier + vertical linear gradient fill
        dcRt->PushAxisAlignedClip(rcPlot, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
        const size_t maxSmoothPts = 260;
        const float fillTopAlpha = (visibleApps <= 1) ? 0.24f : ((visibleApps == 2) ? 0.16f : 0.10f);

        for (size_t a = 0; a < sess.targets.size(); ++a) {
            if (!sess.targets[a].visibleInChart) continue;
            D2D1_COLOR_F col = SeriesColorD2D(a, theme.isDark);

            if (N == 1) {
                float v = (a < sess.samples[0].apps.size()) ? getVal(sess.samples[0].apps[a]) : 0.0f;
                brush->SetColor(col);
                dcRt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(xOf(0), yOf(v)), 4.5f, 4.5f), brush.Get());
                continue;
            }

            std::vector<D2D1_POINT_2F> pts;
            float seriesMinY = rcPlot.bottom;
            bool useBezier = (N <= maxSmoothPts);
            if (useBezier) {
                pts.reserve(N);
                for (size_t k = 0; k < N; ++k) {
                    float v = (a < sess.samples[k].apps.size()) ? getVal(sess.samples[k].apps[a]) : 0.0f;
                    float pyVal = yOf(v);
                    if (pyVal < seriesMinY) seriesMinY = pyVal;
                    pts.push_back(D2D1::Point2F(xOf(k), pyVal));
                }
            } else {
                const size_t cols = static_cast<size_t>(std::max(160.0f, pw * 0.5f));
                pts.reserve(cols * 2);
                for (size_t c = 0; c < cols; ++c) {
                    size_t k0 = (c * N) / cols;
                    size_t k1 = std::min(N, std::max(k0 + 1, ((c + 1) * N) / cols));
                    float mn = 1e30f, mx = -1e30f;
                    for (size_t k = k0; k < k1; ++k) {
                        float v = (a < sess.samples[k].apps.size()) ? getVal(sess.samples[k].apps[a]) : 0.0f;
                        if (v < mn) mn = v;
                        if (v > mx) mx = v;
                    }
                    float cx = rcPlot.left + (static_cast<float>(c) / static_cast<float>(cols - 1)) * pw;
                    float yMn = yOf(mn), yMx = yOf(mx);
                    if (yMx < seriesMinY) seriesMinY = yMx;
                    pts.push_back(D2D1::Point2F(cx, yMn));
                    if (mx > mn) pts.push_back(D2D1::Point2F(cx, yMx));
                }
            }

            ComPtr<ID2D1PathGeometry> lineGeo, fillGeo;
            ComPtr<ID2D1GeometrySink> lineSink, fillSink;
            if (SUCCEEDED(d2dFactory->CreatePathGeometry(lineGeo.GetAddressOf())) &&
                SUCCEEDED(lineGeo->Open(lineSink.GetAddressOf()))) {
                const bool doFill = SUCCEEDED(d2dFactory->CreatePathGeometry(fillGeo.GetAddressOf())) &&
                                    SUCCEEDED(fillGeo->Open(fillSink.GetAddressOf()));
                lineSink->BeginFigure(pts[0], D2D1_FIGURE_BEGIN_HOLLOW);
                if (doFill) {
                    fillSink->BeginFigure(D2D1::Point2F(pts[0].x, rcPlot.bottom), D2D1_FIGURE_BEGIN_FILLED);
                    fillSink->AddLine(pts[0]);
                }
                if (useBezier) {
                    AddMonotoneSmoothCurve(lineSink.Get(), pts, rcPlot.top + 1.0f, rcPlot.bottom - 0.5f);
                    if (doFill) AddMonotoneSmoothCurve(fillSink.Get(), pts, rcPlot.top + 1.0f, rcPlot.bottom - 0.5f);
                } else {
                    for (size_t i = 1; i < pts.size(); ++i) {
                        lineSink->AddLine(pts[i]);
                        if (doFill) fillSink->AddLine(pts[i]);
                    }
                }
                lineSink->EndFigure(D2D1_FIGURE_END_OPEN);
                lineSink->Close();

                if (doFill) {
                    fillSink->AddLine(D2D1::Point2F(pts.back().x, rcPlot.bottom));
                    fillSink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    fillSink->Close();

                    D2D1_GRADIENT_STOP stops[3] = {
                        { 0.00f, D2D1::ColorF(col.r, col.g, col.b, fillTopAlpha) },
                        { 0.65f, D2D1::ColorF(col.r, col.g, col.b, fillTopAlpha * 0.25f) },
                        { 1.00f, D2D1::ColorF(col.r, col.g, col.b, 0.0f) }
                    };
                    ComPtr<ID2D1GradientStopCollection> sc;
                    ComPtr<ID2D1LinearGradientBrush> gb;
                    if (SUCCEEDED(dcRt->CreateGradientStopCollection(stops, 3, sc.GetAddressOf())) &&
                        SUCCEEDED(dcRt->CreateLinearGradientBrush(
                            D2D1::LinearGradientBrushProperties(D2D1::Point2F(0.0f, std::min(seriesMinY, rcPlot.bottom - 10.0f)),
                                                                D2D1::Point2F(0.0f, rcPlot.bottom)),
                            sc.Get(), gb.GetAddressOf()))) {
                        dcRt->FillGeometry(fillGeo.Get(), gb.Get());
                    }
                }
                brush->SetColor(col);
                dcRt->DrawGeometry(lineGeo.Get(), brush.Get(), 2.35f, roundStroke.Get());
            }
        }

        // Peak point highlight halo & floating pill callout
        if (hasPeak && rawPeak > 0.0f && N > 1) {
            float pkX = xOf(peakSampleK);
            float pkY = yOf(rawPeak);
            D2D1_COLOR_F pkCol = SeriesColorD2D(peakAppIdx, theme.isDark);
            D2D1_COLOR_F halo = pkCol; halo.a = 0.24f;
            brush->SetColor(halo);
            dcRt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(pkX, pkY), 8.5f, 8.5f), brush.Get());
            brush->SetColor(theme.bgSurface);
            dcRt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(pkX, pkY), 5.2f, 5.2f), brush.Get());
            brush->SetColor(pkCol);
            dcRt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(pkX, pkY), 3.4f, 3.4f), brush.Get());

            if (fmtPill) {
                std::wstring tag = fmtVal(rawPeak);
                float tw = 64.0f;
                ComPtr<IDWriteTextLayout> tl;
                if (SUCCEEDED(dwriteFactory->CreateTextLayout(tag.c_str(), static_cast<UINT32>(tag.size()),
                                                              fmtPill.Get(), 110.0f, 20.0f, tl.GetAddressOf())) && tl) {
                    DWRITE_TEXT_METRICS tm{};
                    tl->GetMetrics(&tm);
                    tw = std::clamp(tm.widthIncludingTrailingWhitespace + 14.0f, 44.0f, 108.0f);
                }
                float bx = pkX + 10.0f;
                if (bx + tw > rcPlot.right - 4.0f) bx = pkX - tw - 10.0f;
                bx = std::clamp(bx, rcPlot.left + 4.0f, std::max(rcPlot.left + 4.0f, rcPlot.right - tw - 4.0f));
                float by = std::clamp(pkY - 11.0f, rcPlot.top + 4.0f, std::max(rcPlot.top + 4.0f, rcPlot.bottom - 24.0f));
                D2D1_RECT_F rcTag = D2D1::RectF(bx, by, bx + tw, by + 20.0f);
                D2D1_COLOR_F tBg = theme.isDark ? ColorHex(0x161A22, 0.92f) : ColorHex(0xFFFFFF, 0.94f);
                brush->SetColor(tBg);
                dcRt->FillRoundedRectangle(D2D1::RoundedRect(rcTag, 5.0f, 5.0f), brush.Get());
                D2D1_COLOR_F tBd = pkCol; tBd.a = 0.45f;
                brush->SetColor(tBd);
                dcRt->DrawRoundedRectangle(D2D1::RoundedRect(rcTag, 5.0f, 5.0f), brush.Get(), 1.0f);
                fmtPill->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
                fmtPill->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
                brush->SetColor(pkCol);
                dcRt->DrawTextW(tag.c_str(), static_cast<UINT32>(tag.size()), fmtPill.Get(), rcTag, brush.Get());
            }
        }
        dcRt->PopAxisAlignedClip();

        brush->SetColor(theme.borderSubtle);
        dcRt->DrawRoundedRectangle(D2D1::RoundedRect(rcCard, 12.0f, 12.0f), brush.Get(), 1.0f);
    };

    drawChartPanel(
        pad, gridTop,
        useZh ? L"CPU 占用趋势 (%)" : L"CPU Utilization (%)",
        theme.chartBlue,
        [](const AppMetricSample& s) { return s.cpuPercent; },
        [](float v) { wchar_t b[24]; std::swprintf(b, 24, L"%.1f%%", static_cast<double>(v)); return std::wstring(b); },
        10.0f, 100.0f);

    drawChartPanel(
        pad + cellW + gap, gridTop,
        useZh ? L"私有内存占用趋势 (Private Working Set)" : L"Private Memory Usage (Working Set)",
        theme.purple,
        [](const AppMetricSample& s) { return s.memPrivateMb; },
        [](float v) { return FormatMemMbCompact(v); },
        32.0f, 0.0f);

    drawChartPanel(
        pad, gridTop + cellH + gap,
        useZh ? L"磁盘 I/O 速率趋势" : L"Disk I/O Throughput",
        theme.green,
        [](const AppMetricSample& s) { return s.diskIoKbPerSec; },
        [](float v) { return FormatDiskKbCompact(v); },
        16.0f, 0.0f);

    drawChartPanel(
        pad + cellW + gap, gridTop + cellH + gap,
        useZh ? L"提交内存趋势 (Commit)" : L"Commit Memory Usage",
        theme.cyan,
        [](const AppMetricSample& s) { return s.memCommitMb; },
        [](float v) { return FormatMemMbCompact(v); },
        32.0f, 0.0f);

    // 5. Bottom Summary Statistics Table Card (with native App Icons + Memory Delta pills!)
    D2D1_RECT_F rcTbl = D2D1::RectF(pad, gridBottom + 18.0f, W - pad, H - pad);
    drawCardBase(rcTbl, 12.0f);
    brush->SetColor(theme.bgElevated);
    dcRt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(rcTbl.left, rcTbl.top, rcTbl.right, rcTbl.top + 38.0f), 12.0f, 12.0f), brush.Get());
    brush->SetColor(theme.bgSurface);
    dcRt->FillRectangle(D2D1::RectF(rcTbl.left, rcTbl.top + 28.0f, rcTbl.right, rcTbl.top + 38.0f), brush.Get());
    brush->SetColor(theme.borderSubtle);
    dcRt->DrawLine(D2D1::Point2F(rcTbl.left, rcTbl.top + 38.0f), D2D1::Point2F(rcTbl.right, rcTbl.top + 38.0f), brush.Get(), 1.0f);

    const float colX[7] = {
        rcTbl.left + 20.0f,
        rcTbl.left + 420.0f,
        rcTbl.left + 670.0f,
        rcTbl.left + 960.0f,
        rcTbl.left + 1150.0f,
        rcTbl.left + 1430.0f,
        rcTbl.right - 20.0f
    };
    const wchar_t* hdrsZh[6] = { L"监测软件", L"CPU 平均 / 峰值", L"私有内存 平均 / 峰值", L"内存变化 Δ", L"磁盘 I/O 平均 / 峰值", L"峰值 进程 / 线程 / 句柄" };
    const wchar_t* hdrsEn[6] = { L"Application", L"CPU Avg / Peak", L"Memory Avg / Peak", L"Mem Delta", L"Disk I/O Avg / Peak", L"Peak Procs / Thrds / Hndls" };
    if (fmtBold) {
        fmtBold->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        brush->SetColor(theme.textSecondary);
        for (int c = 0; c < 6; ++c) {
            fmtBold->SetTextAlignment(c == 0 ? DWRITE_TEXT_ALIGNMENT_LEADING : DWRITE_TEXT_ALIGNMENT_TRAILING);
            const wchar_t* htxt = useZh ? hdrsZh[c] : hdrsEn[c];
            dcRt->DrawTextW(htxt, static_cast<UINT32>(std::wcslen(htxt)), fmtBold.Get(),
                            D2D1::RectF(colX[c], rcTbl.top, colX[c + 1], rcTbl.top + 38.0f), brush.Get());
        }
    }

    float ry = rcTbl.top + 40.0f;
    for (size_t a = 0; a < shownRows; ++a) {
        if (a > 0) {
            brush->SetColor(theme.borderSubtle);
            dcRt->DrawLine(D2D1::Point2F(rcTbl.left + 16.0f, ry), D2D1::Point2F(rcTbl.right - 16.0f, ry), brush.Get(), 1.0f);
        }
        const auto& t  = sess.targets[a];
        const auto& st = (a < sess.stats.size()) ? sess.stats[a] : AppSeriesStats{};
        const float midY = ry + 17.0f;

        brush->SetColor(SeriesColorD2D(a, theme.isDark));
        dcRt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(colX[0], midY - 7.0f, colX[0] + 4.0f, midY + 7.0f), 2.0f, 2.0f), brush.Get());

        float nameX = colX[0] + 14.0f;
        ID2D1Bitmap* iconBmp = iconCache.GetOrLoadIcon(dcRt.Get(), t.iconExePath, 24);
        if (iconBmp) {
            dcRt->DrawBitmap(iconBmp, D2D1::RectF(nameX, midY - 9.0f, nameX + 18.0f, midY + 9.0f), 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            nameX += 25.0f;
        }

        if (fmtBold && fmtTable) {
            fmtBold->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
            fmtBold->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            brush->SetColor(theme.textPrimary);
            dcRt->DrawTextW(t.displayName.c_str(), static_cast<UINT32>(t.displayName.size()), fmtBold.Get(),
                            D2D1::RectF(nameX, ry, colX[1] - 10.0f, ry + 34.0f), brush.Get());

            fmtTable->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
            fmtTable->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            wchar_t b[96]{};

            std::swprintf(b, 96, L"%.1f%% / %.1f%%", static_cast<double>(st.cpuAvg), static_cast<double>(st.cpuPeak));
            brush->SetColor(theme.textPrimary);
            dcRt->DrawTextW(b, static_cast<UINT32>(std::wcslen(b)), fmtTable.Get(),
                            D2D1::RectF(colX[1], ry, colX[2], ry + 34.0f), brush.Get());

            std::wstring memTxt = FormatMemMbCompact(st.memAvgMb) + L" / " + FormatMemMbCompact(st.memPeakMb);
            dcRt->DrawTextW(memTxt.c_str(), static_cast<UINT32>(memTxt.size()), fmtTable.Get(),
                            D2D1::RectF(colX[2], ry, colX[3], ry + 34.0f), brush.Get());

            std::swprintf(b, 96, L"%+.1f MB", static_cast<double>(st.memDeltaMb));
            D2D1_COLOR_F dFg = theme.textSecondary;
            D2D1_COLOR_F dBg = theme.bgInput;
            if (st.memDeltaMb >= 10.0f) { dFg = theme.red; dBg = theme.redSoft; }
            else if (st.memDeltaMb <= -10.0f) { dFg = theme.green; dBg = theme.greenSoft; }
            float pillW = 88.0f;
            D2D1_RECT_F rcDeltaPill = D2D1::RectF(colX[4] - pillW, midY - 11.0f, colX[4], midY + 11.0f);
            brush->SetColor(dBg);
            dcRt->FillRoundedRectangle(D2D1::RoundedRect(rcDeltaPill, 5.5f, 5.5f), brush.Get());
            fmtBold->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            brush->SetColor(dFg);
            dcRt->DrawTextW(b, static_cast<UINT32>(std::wcslen(b)), fmtBold.Get(), rcDeltaPill, brush.Get());

            std::wstring ioTxt = FormatDiskKbCompact(st.diskAvgKb) + L" / " + FormatDiskKbCompact(st.diskPeakKb);
            brush->SetColor(theme.textPrimary);
            dcRt->DrawTextW(ioTxt.c_str(), static_cast<UINT32>(ioTxt.size()), fmtTable.Get(),
                            D2D1::RectF(colX[4], ry, colX[5], ry + 34.0f), brush.Get());

            std::swprintf(b, 96, L"%u / %u / %u", st.procPeak, st.threadPeak, st.handlePeak);
            brush->SetColor(theme.textSecondary);
            dcRt->DrawTextW(b, static_cast<UINT32>(std::wcslen(b)), fmtTable.Get(),
                            D2D1::RectF(colX[5], ry, colX[6], ry + 34.0f), brush.Get());
        }
        ry += 34.0f;
    }

    brush->SetColor(theme.borderSubtle);
    dcRt->DrawRoundedRectangle(D2D1::RoundedRect(rcTbl, 12.0f, 12.0f), brush.Get(), 1.0f);

    HRESULT hrEnd = dcRt->EndDraw();
    iconCache.ClearRenderTargetBitmaps();

    bool ok = false;
    if (SUCCEEDED(hrEnd)) {
        auto* px = static_cast<uint32_t*>(bits);
        const size_t totalPx = static_cast<size_t>(kW) * static_cast<size_t>(kH);
        for (size_t i = 0; i < totalPx; ++i) {
            px[i] |= 0xFF000000u;
        }
        ok = EncodeBgra32ToPngWic(bits, kW, kH, outPath);
    }

    SelectObject(memDc, oldObj);
    DeleteObject(hBmp);
    DeleteDC(memDc);
    return ok;
}
