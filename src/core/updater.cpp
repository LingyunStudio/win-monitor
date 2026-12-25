#include "core/updater.h"
#include "core/version.h"
#include <winhttp.h>
#include <shellapi.h>
#include <cwchar>

namespace {

struct SrwLockGuard {
    SRWLOCK* lk;
    explicit SrwLockGuard(SRWLOCK& lock) noexcept : lk(&lock) { AcquireSRWLockExclusive(lk); }
    ~SrwLockGuard() noexcept { ReleaseSRWLockExclusive(lk); }
    SrwLockGuard(const SrwLockGuard&) = delete;
    SrwLockGuard& operator=(const SrwLockGuard&) = delete;
};

struct WinHttpHandle {
    HINTERNET h = nullptr;
    WinHttpHandle() noexcept = default;
    explicit WinHttpHandle(HINTERNET handle) noexcept : h(handle) {}
    ~WinHttpHandle() noexcept { Reset(); }
    WinHttpHandle(const WinHttpHandle&) = delete;
    WinHttpHandle& operator=(const WinHttpHandle&) = delete;
    WinHttpHandle(WinHttpHandle&& o) noexcept : h(o.h) { o.h = nullptr; }
    WinHttpHandle& operator=(WinHttpHandle&& o) noexcept {
        if (this != &o) { Reset(); h = o.h; o.h = nullptr; }
        return *this;
    }
    void Reset() noexcept {
        if (h) { WinHttpCloseHandle(h); h = nullptr; }
    }
    explicit operator bool() const noexcept { return h != nullptr; }
};

struct ParsedHttpsUrl {
    std::wstring host;
    std::wstring pathAndQuery;
    INTERNET_PORT port = INTERNET_DEFAULT_HTTPS_PORT;
    bool isHttps = false;
};

bool ParseHttpsUrl(const std::wstring& url, ParsedHttpsUrl& out) {
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t hostBuf[256]{};
    wchar_t pathBuf[2048]{};
    wchar_t extraBuf[1024]{};
    uc.lpszHostName      = hostBuf;
    uc.dwHostNameLength  = 256;
    uc.lpszUrlPath       = pathBuf;
    uc.dwUrlPathLength   = 2048;
    uc.lpszExtraInfo     = extraBuf;
    uc.dwExtraInfoLength = 1024;

    if (!WinHttpCrackUrl(url.c_str(), static_cast<DWORD>(url.size()), 0, &uc)) {
        return false;
    }
    if (uc.nScheme != INTERNET_SCHEME_HTTPS || uc.dwHostNameLength == 0) {
        return false;
    }
    out.host.assign(uc.lpszHostName, uc.dwHostNameLength);
    out.pathAndQuery.assign(uc.lpszUrlPath, uc.dwUrlPathLength);
    if (uc.dwExtraInfoLength > 0) {
        out.pathAndQuery.append(uc.lpszExtraInfo, uc.dwExtraInfoLength);
    }
    if (out.pathAndQuery.empty()) out.pathAndQuery = L"/";
    out.port = uc.nPort ? uc.nPort : INTERNET_DEFAULT_HTTPS_PORT;
    out.isHttps = true;
    return true;
}

bool IsTrustedGitHubHost(std::wstring_view host) noexcept {
    std::wstring h = ToLowerW(host);
    if (h == L"github.com" || h == L"api.github.com" || h == L"githubusercontent.com") {
        return true;
    }
    if (h.ends_with(L".github.com") || h.ends_with(L".githubusercontent.com")) {
        return true;
    }
    return false;
}

struct SystemProxyInfo {
    bool hasManualProxy = false;
    bool hasAutoProxy   = false;
    std::wstring proxyServer;
    std::wstring proxyBypass;
};

SystemProxyInfo DetectSystemProxy() {
    SystemProxyInfo info{};
    WINHTTP_CURRENT_USER_IE_PROXY_CONFIG ieCfg{};
    if (WinHttpGetIEProxyConfigForCurrentUser(&ieCfg)) {
        if (ieCfg.lpszProxy && ieCfg.lpszProxy[0] != L'\0') {
            info.hasManualProxy = true;
            info.proxyServer = ieCfg.lpszProxy;
            if (ieCfg.lpszProxyBypass && ieCfg.lpszProxyBypass[0] != L'\0') {
                info.proxyBypass = ieCfg.lpszProxyBypass;
            }
        }
        if (ieCfg.fAutoDetect || (ieCfg.lpszAutoConfigUrl && ieCfg.lpszAutoConfigUrl[0] != L'\0')) {
            info.hasAutoProxy = true;
        }
        if (ieCfg.lpszAutoConfigUrl) GlobalFree(ieCfg.lpszAutoConfigUrl);
        if (ieCfg.lpszProxy)         GlobalFree(ieCfg.lpszProxy);
        if (ieCfg.lpszProxyBypass)   GlobalFree(ieCfg.lpszProxyBypass);
    }
    return info;
}

struct HttpFetchResult {
    bool ok = false;
    DWORD statusCode = 0;
    bool usedProxy = false;
    std::string bodyUtf8;
    uint64_t bytesWritten = 0;
};

using ProgressFn = void (*)(void* ctx, uint64_t downloaded, uint64_t total);

// Perform HTTPS GET with manual trusted redirect handling, optional streaming to file, and instant cancellation
bool ExecuteHttpsGetOnce(
    const std::wstring& startUrl,
    bool useSystemProxy,
    const SystemProxyInfo& proxyInfo,
    bool isJsonApi,
    const std::wstring& saveFilePath,
    AppUpdater::SharedState* sharedState,
    ProgressFn onProgress,
    void* progressCtx,
    HttpFetchResult& out) {

    out = HttpFetchResult{};
    out.usedProxy = useSystemProxy;
    if (sharedState && sharedState->cancel.load()) return false;

    const std::wstring ua = std::wstring(L"WinMonitor/") + WINMONITOR_VERSION_STR_W;
    WinHttpHandle hSession;
    if (useSystemProxy && proxyInfo.hasManualProxy) {
        hSession = WinHttpHandle(WinHttpOpen(
            ua.c_str(),
            WINHTTP_ACCESS_TYPE_NAMED_PROXY,
            proxyInfo.proxyServer.c_str(),
            proxyInfo.proxyBypass.empty() ? WINHTTP_NO_PROXY_BYPASS : proxyInfo.proxyBypass.c_str(),
            0));
    } else if (useSystemProxy && proxyInfo.hasAutoProxy) {
        hSession = WinHttpHandle(WinHttpOpen(
            ua.c_str(),
            WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
            WINHTTP_NO_PROXY_NAME,
            WINHTTP_NO_PROXY_BYPASS,
            0));
    } else {
        out.usedProxy = false;
        hSession = WinHttpHandle(WinHttpOpen(
            ua.c_str(),
            WINHTTP_ACCESS_TYPE_NO_PROXY,
            WINHTTP_NO_PROXY_NAME,
            WINHTTP_NO_PROXY_BYPASS,
            0));
    }
    if (!hSession) return false;

    struct SessionScopeGuard {
        WinHttpHandle& handle;
        AppUpdater::SharedState* st;
        ~SessionScopeGuard() {
            if (st && handle.h) {
                if (!st->TakeActiveHttpSession(handle.h)) {
                    // Already closed by CancelAndJoin(); detach to guarantee single close!
                    handle.h = nullptr;
                }
            }
        }
    };
    if (sharedState) sharedState->SetActiveHttpSession(hSession.h);
    SessionScopeGuard sessGuard{ hSession, sharedState };

    // Enforce modern TLS 1.2 / 1.3
    DWORD tlsFlags = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;
#ifdef WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3
    tlsFlags |= WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
#endif
    WinHttpSetOption(hSession.h, WINHTTP_OPTION_SECURE_PROTOCOLS, &tlsFlags, sizeof(tlsFlags));
    WinHttpSetTimeouts(hSession.h, 7000, 8000, 10000, isJsonApi ? 15000 : 45000);

    std::wstring currentUrl = startUrl;
    for (int hop = 0; hop < 6; ++hop) {
        if (sharedState && sharedState->cancel.load()) return false;

        ParsedHttpsUrl parsed{};
        if (!ParseHttpsUrl(currentUrl, parsed) || !IsTrustedGitHubHost(parsed.host)) {
            return false;
        }

        WinHttpHandle hConn(WinHttpConnect(hSession.h, parsed.host.c_str(), parsed.port, 0));
        if (!hConn) return false;

        WinHttpHandle hReq(WinHttpOpenRequest(
            hConn.h, L"GET", parsed.pathAndQuery.c_str(), nullptr,
            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
        if (!hReq) return false;

        // Disable automatic redirects so every redirect hop is validated against HTTPS + GitHub host allowlist!
        DWORD redirPolicy = WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
        WinHttpSetOption(hReq.h, WINHTTP_OPTION_REDIRECT_POLICY, &redirPolicy, sizeof(redirPolicy));

        const wchar_t* headers = isJsonApi
            ? L"Accept: application/vnd.github+json\r\nX-GitHub-Api-Version: 2022-11-28\r\n"
            : L"Accept: application/octet-stream\r\n";

        if (!WinHttpSendRequest(hReq.h, headers, static_cast<DWORD>(-1L), WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) {
            return false;
        }
        if (!WinHttpReceiveResponse(hReq.h, nullptr)) {
            return false;
        }

        DWORD statusCode = 0;
        DWORD statusSize = sizeof(statusCode);
        if (!WinHttpQueryHeaders(hReq.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                 WINHTTP_HEADER_NAME_BY_INDEX, &statusCode, &statusSize, WINHTTP_NO_HEADER_INDEX)) {
            return false;
        }
        out.statusCode = statusCode;

        // Handle 301 / 302 / 303 / 307 / 308 redirects safely
        if (statusCode == 301 || statusCode == 302 || statusCode == 303 || statusCode == 307 || statusCode == 308) {
            DWORD locLen = 0;
            WinHttpQueryHeaders(hReq.h, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                                nullptr, &locLen, WINHTTP_NO_HEADER_INDEX);
            if (locLen == 0 || locLen > 8192) return false;
            std::wstring nextUrl((locLen + sizeof(wchar_t) - 1) / sizeof(wchar_t), L'\0');
            if (!WinHttpQueryHeaders(hReq.h, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX,
                                     nextUrl.data(), &locLen, WINHTTP_NO_HEADER_INDEX)) {
                return false;
            }
            while (!nextUrl.empty() && nextUrl.back() == L'\0') nextUrl.pop_back();
            currentUrl = std::move(nextUrl);
            continue;
        }

        if (statusCode != 200) {
            return true; // Network succeeded, HTTP returned e.g. 404 (no release yet)
        }

        uint64_t contentLen = 0;
        wchar_t clBuf[32]{};
        DWORD clBytes = sizeof(clBuf);
        if (WinHttpQueryHeaders(hReq.h, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX,
                                clBuf, &clBytes, WINHTTP_NO_HEADER_INDEX)) {
            contentLen = std::wcstoull(clBuf, nullptr, 10);
        }

        HANDLE hFile = INVALID_HANDLE_VALUE;
        if (!saveFilePath.empty()) {
            hFile = CreateFileW(saveFilePath.c_str(), GENERIC_WRITE, 0, nullptr,
                                CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (hFile == INVALID_HANDLE_VALUE) {
                return false;
            }
        }

        constexpr uint64_t kMaxApiBytes  = 2ULL * 1024 * 1024;
        constexpr uint64_t kMaxBinBytes  = 50ULL * 1024 * 1024;
        const uint64_t maxAllowed = saveFilePath.empty() ? kMaxApiBytes : kMaxBinBytes;

        std::vector<char> chunk(32768);
        uint64_t totalRead = 0;
        bool readOk = true;
        for (;;) {
            if (sharedState && sharedState->cancel.load()) {
                readOk = false;
                break;
            }
            DWORD avail = 0;
            if (!WinHttpQueryDataAvailable(hReq.h, &avail)) {
                readOk = false;
                break;
            }
            if (avail == 0) break;
            if (avail > chunk.size()) avail = static_cast<DWORD>(chunk.size());

            DWORD got = 0;
            if (!WinHttpReadData(hReq.h, chunk.data(), avail, &got)) {
                readOk = false;
                break;
            }
            if (got == 0) break;

            totalRead += got;
            if (totalRead > maxAllowed) {
                readOk = false;
                break;
            }

            if (hFile != INVALID_HANDLE_VALUE) {
                DWORD written = 0;
                if (!WriteFile(hFile, chunk.data(), got, &written, nullptr) || written != got) {
                    readOk = false;
                    break;
                }
            } else {
                out.bodyUtf8.append(chunk.data(), got);
            }

            if (onProgress) {
                onProgress(progressCtx, totalRead, contentLen);
            }
        }

        if (hFile != INVALID_HANDLE_VALUE) {
            CloseHandle(hFile);
            if (!readOk) DeleteFileW(saveFilePath.c_str());
        }

        out.bytesWritten = totalRead;
        out.ok = readOk;
        return readOk;
    }
    return false;
}

// High-level proxy-first fetch: tries system proxy first if configured, then falls back to direct connection!
bool FetchWithSystemProxyFallback(
    const std::wstring& url,
    bool isJsonApi,
    const std::wstring& saveFilePath,
    AppUpdater::SharedState* sharedState,
    ProgressFn onProgress,
    void* progressCtx,
    HttpFetchResult& out) {

    SystemProxyInfo proxyInfo = DetectSystemProxy();
    if (proxyInfo.hasManualProxy || proxyInfo.hasAutoProxy) {
        if (ExecuteHttpsGetOnce(url, true, proxyInfo, isJsonApi, saveFilePath, sharedState, onProgress, progressCtx, out)) {
            return true;
        }
        if (sharedState && sharedState->cancel.load()) return false;
    }
    // No system proxy or proxy failed -> fall back cleanly to direct connection!
    return ExecuteHttpsGetOnce(url, false, proxyInfo, isJsonApi, saveFilePath, sharedState, onProgress, progressCtx, out);
}

std::wstring Utf8ToWide(std::string_view s) {
    if (s.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

// Minimal, bounds-safe JSON string value extractor for GitHub Release API responses
bool ExtractJsonStringField(std::string_view json, std::string_view key, size_t startPos, std::string& outVal, size_t* outEndPos = nullptr) {
    std::string pattern = "\"" + std::string(key) + "\"";
    size_t searchFrom = startPos;
    size_t pos = std::string_view::npos;
    while (true) {
        pos = json.find(pattern, searchFrom);
        if (pos == std::string_view::npos) return false;
        size_t afterKey = pos + pattern.size();
        while (afterKey < json.size() && (json[afterKey] == ' ' || json[afterKey] == '\t' || json[afterKey] == '\r' || json[afterKey] == '\n')) ++afterKey;
        if (afterKey < json.size() && json[afterKey] == ':') {
            pos = afterKey + 1;
            break;
        }
        searchFrom = pos + pattern.size();
    }
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == '\r' || json[pos] == '\n')) ++pos;
    if (pos >= json.size() || json[pos] != '"') return false;
    ++pos;

    std::string res;
    while (pos < json.size()) {
        char c = json[pos++];
        if (c == '"') {
            outVal = std::move(res);
            if (outEndPos) *outEndPos = pos;
            return true;
        }
        if (c == '\\' && pos < json.size()) {
            char esc = json[pos++];
            switch (esc) {
            case '"':  res.push_back('"');  break;
            case '\\': res.push_back('\\'); break;
            case '/':  res.push_back('/');  break;
            case 'n':  res.push_back('\n'); break;
            case 'r':  res.push_back('\r'); break;
            case 't':  res.push_back('\t'); break;
            case 'b':  res.push_back('\b'); break;
            case 'f':  res.push_back('\f'); break;
            case 'u': {
                auto readHex4 = [&](size_t at, uint32_t& cp) -> bool {
                    if (at + 4 > json.size()) return false;
                    uint32_t v = 0;
                    for (size_t k = 0; k < 4; ++k) {
                        char h = json[at + k];
                        v <<= 4;
                        if (h >= '0' && h <= '9') v |= static_cast<uint32_t>(h - '0');
                        else if (h >= 'a' && h <= 'f') v |= static_cast<uint32_t>(h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F') v |= static_cast<uint32_t>(h - 'A' + 10);
                        else return false;
                    }
                    cp = v;
                    return true;
                };
                uint32_t cp = 0;
                if (!readHex4(pos, cp)) break;
                pos += 4;
                // Combine UTF-16 surrogate pairs (\uD83D\uDE80) into a single code point
                if (cp >= 0xD800 && cp <= 0xDBFF && pos + 6 <= json.size() &&
                    json[pos] == '\\' && json[pos + 1] == 'u') {
                    uint32_t lo = 0;
                    if (readHex4(pos + 2, lo) && lo >= 0xDC00 && lo <= 0xDFFF) {
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        pos += 6;
                    }
                }
                if (cp >= 0xD800 && cp <= 0xDFFF) cp = 0xFFFD; // Lone surrogate
                if (cp < 0x80) {
                    res.push_back(static_cast<char>(cp));
                } else if (cp < 0x800) {
                    res.push_back(static_cast<char>(0xC0 | (cp >> 6)));
                    res.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                } else if (cp < 0x10000) {
                    res.push_back(static_cast<char>(0xE0 | (cp >> 12)));
                    res.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                    res.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                } else {
                    res.push_back(static_cast<char>(0xF0 | (cp >> 18)));
                    res.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
                    res.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                    res.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                }
                break;
            }
            default:   res.push_back(esc);  break;
            }
        } else {
            res.push_back(c);
        }
    }
    return false;
}

bool ExtractJsonUintField(std::string_view json, std::string_view key, size_t startPos, uint64_t& outVal) {
    std::string pattern = "\"" + std::string(key) + "\"";
    size_t pos = json.find(pattern, startPos);
    if (pos == std::string_view::npos) return false;
    pos += pattern.size();
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t' || json[pos] == ':' || json[pos] == '\r' || json[pos] == '\n')) ++pos;
    if (pos >= json.size() || json[pos] < '0' || json[pos] > '9') return false;
    uint64_t val = 0;
    while (pos < json.size() && json[pos] >= '0' && json[pos] <= '9') {
        val = val * 10 + static_cast<uint64_t>(json[pos] - '0');
        ++pos;
    }
    outVal = val;
    return true;
}

// Validate that the downloaded file is a genuine x64 Windows PE executable before replacing self
bool ValidateDownloadedPeX64(const std::wstring& path) noexcept {
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) return false;

    LARGE_INTEGER fsz{};
    if (!GetFileSizeEx(hFile, &fsz) || fsz.QuadPart < 100 * 1024 || fsz.QuadPart > 50LL * 1024 * 1024) {
        CloseHandle(hFile);
        return false;
    }

    IMAGE_DOS_HEADER dos{};
    DWORD rd = 0;
    if (!ReadFile(hFile, &dos, sizeof(dos), &rd, nullptr) || rd != sizeof(dos) || dos.e_magic != IMAGE_DOS_SIGNATURE) {
        CloseHandle(hFile);
        return false;
    }
    if (dos.e_lfanew < static_cast<LONG>(sizeof(IMAGE_DOS_HEADER)) || dos.e_lfanew > 4096) {
        CloseHandle(hFile);
        return false;
    }

    LARGE_INTEGER seekPos{};
    seekPos.QuadPart = dos.e_lfanew;
    if (!SetFilePointerEx(hFile, seekPos, nullptr, FILE_BEGIN)) {
        CloseHandle(hFile);
        return false;
    }

    DWORD ntSig = 0;
    IMAGE_FILE_HEADER coff{};
    bool valid = ReadFile(hFile, &ntSig, sizeof(ntSig), &rd, nullptr) && rd == sizeof(ntSig) &&
                 ntSig == IMAGE_NT_SIGNATURE &&
                 ReadFile(hFile, &coff, sizeof(coff), &rd, nullptr) && rd == sizeof(coff) &&
                 coff.Machine == IMAGE_FILE_MACHINE_AMD64;
    CloseHandle(hFile);
    return valid;
}

bool ParseSemVerTriplet(std::wstring_view s, int& maj, int& min, int& pat) noexcept {
    maj = min = pat = 0;
    size_t i = 0;
    while (i < s.size() && (s[i] == L'v' || s[i] == L'V' || s[i] == L' ')) ++i;
    auto readNum = [&](int& dst) -> bool {
        if (i >= s.size() || s[i] < L'0' || s[i] > L'9') return false;
        int v = 0;
        while (i < s.size() && s[i] >= L'0' && s[i] <= L'9') {
            if (v < 100000) {
                v = v * 10 + static_cast<int>(s[i] - L'0');
            }
            ++i;
        }
        dst = v;
        return true;
    };
    if (!readNum(maj)) return false;
    if (i < s.size() && s[i] == L'.') { ++i; readNum(min); }
    if (i < s.size() && s[i] == L'.') { ++i; readNum(pat); }
    return true;
}

UpdateStatus ParseReleaseFetchResult(bool ok, const HttpFetchResult& res) {
    UpdateStatus st{};
    st.currentVersion = WINMONITOR_VERSION_STR_W;
    st.usedSystemProxy = res.usedProxy;
    if (!ok) {
        st.phase = UpdatePhase::Failed;
        st.error = UpdateError::NetworkFailed;
        return st;
    }
    if (res.statusCode == 404) {
        st.phase = UpdatePhase::UpToDate;
        st.error = UpdateError::NoReleaseYet;
        st.latestTag = WINMONITOR_VERSION_TAG_W;
        return st;
    }
    if (!res.ok || res.statusCode != 200 || res.bodyUtf8.empty()) {
        st.phase = UpdatePhase::Failed;
        st.error = UpdateError::NetworkFailed;
        return st;
    }

    std::string tagUtf8, htmlUtf8;
    if (!ExtractJsonStringField(res.bodyUtf8, "tag_name", 0, tagUtf8)) {
        st.phase = UpdatePhase::Failed;
        st.error = UpdateError::InvalidPayload;
        return st;
    }
    ExtractJsonStringField(res.bodyUtf8, "html_url", 0, htmlUtf8);
    st.latestTag      = Utf8ToWide(tagUtf8);
    st.releaseHtmlUrl = Utf8ToWide(htmlUtf8);

    // Release notes (Markdown). "body" is a top-level release field; assets never carry one.
    std::string bodyUtf8;
    if (ExtractJsonStringField(res.bodyUtf8, "body", 0, bodyUtf8) && !bodyUtf8.empty()) {
        constexpr size_t kMaxNotesBytes = 24 * 1024;
        if (bodyUtf8.size() > kMaxNotesBytes) {
            size_t cut = kMaxNotesBytes;
            while (cut > 0 && (static_cast<unsigned char>(bodyUtf8[cut]) & 0xC0) == 0x80) --cut; // UTF-8 boundary
            bodyUtf8.resize(cut);
            bodyUtf8 += "\n...";
        }
        st.releaseNotes = Utf8ToWide(bodyUtf8);
    }

    size_t assetsPos = res.bodyUtf8.find("\"assets\"");
    if (assetsPos != std::string::npos) {
        size_t scan = assetsPos;
        std::string bestUrl;
        uint64_t bestSize = 0;
        bool foundExact = false;

        while (scan < res.bodyUtf8.size()) {
            std::string assetName;
            size_t afterName = 0;
            if (!ExtractJsonStringField(res.bodyUtf8, "name", scan, assetName, &afterName)) break;

            std::string dlUrl;
            size_t afterUrl = 0;
            if (!ExtractJsonStringField(res.bodyUtf8, "browser_download_url", afterName, dlUrl, &afterUrl)) {
                scan = afterName;
                continue;
            }
            // Bound "size" lookup strictly inside [afterName, afterUrl] so it never bleeds into a later asset
            uint64_t assetSize = 0;
            std::string_view assetSlice(res.bodyUtf8.data() + afterName, afterUrl - afterName);
            ExtractJsonUintField(assetSlice, "size", 0, assetSize);

            std::wstring wName = ToLowerW(Utf8ToWide(assetName));
            if (wName == L"winmonitor.exe") {
                bestUrl = dlUrl;
                bestSize = assetSize;
                foundExact = true;
                break;
            }
            if (!foundExact && wName.ends_with(L".exe")) {
                bestUrl = dlUrl;
                bestSize = assetSize;
            }
            scan = afterUrl;
        }
        st.downloadUrl = Utf8ToWide(bestUrl);
        st.assetSizeBytes = bestSize;
    }

    if (AppUpdater::CompareVersions(st.latestTag, st.currentVersion) > 0 && !st.downloadUrl.empty()) {
        st.phase = UpdatePhase::Available;
    } else {
        st.phase = UpdatePhase::UpToDate;
    }
    return st;
}

} // namespace

AppUpdater::AppUpdater() : state_(new SharedState()) {
    state_->status.currentVersion = WINMONITOR_VERSION_STR_W;
}

AppUpdater::~AppUpdater() {
    CancelAndJoin();
    if (state_) {
        state_->Release();
        state_ = nullptr;
    }
}

void AppUpdater::SharedState::SetActiveHttpSession(void* hSession) noexcept {
    SrwLockGuard lk(lock);
    activeHttpSession = hSession;
    if (cancel.load() && hSession) {
        WinHttpCloseHandle(static_cast<HINTERNET>(hSession));
        activeHttpSession = nullptr;
    }
}

bool AppUpdater::SharedState::TakeActiveHttpSession(void* hSession) noexcept {
    SrwLockGuard lk(lock);
    if (activeHttpSession == hSession) {
        activeHttpSession = nullptr;
        return true; // Caller still owns and must close hSession
    }
    return false; // Already closed by CancelAndJoin()
}

void AppUpdater::SharedState::PublishStatus(const UpdateStatus& st) {
    LightCallback<void()> cb;
    {
        SrwLockGuard lk(lock);
        if (cancel.load()) return;
        status = st;
        cb = notifyCb;
    }
    if (cb) cb();
}

void AppUpdater::SharedState::NotifyOnly() const {
    LightCallback<void()> cb;
    {
        SrwLockGuard lk(lock);
        if (cancel.load()) return;
        cb = notifyCb;
    }
    if (cb) cb();
}

void AppUpdater::ReapFinishedWorker() noexcept {
    if (workerThread_ && WaitForSingleObject(workerThread_, 0) == WAIT_OBJECT_0) {
        CloseHandle(workerThread_);
        workerThread_ = nullptr;
    }
}

void AppUpdater::CancelAndJoin() {
    if (state_) {
        state_->cancel.store(true);
        {
            SrwLockGuard lk(state_->lock);
            state_->notifyCb = nullptr;
            if (state_->activeHttpSession) {
                WinHttpCloseHandle(static_cast<HINTERNET>(state_->activeHttpSession));
                state_->activeHttpSession = nullptr;
            }
        }
    }
    if (workerThread_) {
        DWORD wr = WaitForSingleObject(workerThread_, 3000);
        CloseHandle(workerThread_);
        workerThread_ = nullptr;
        if (wr == WAIT_TIMEOUT && state_) {
            // Detached thread still owns a ref on old SharedState; allocate fresh state for future calls
            auto* fresh = new SharedState();
            {
                SrwLockGuard lk(state_->lock);
                fresh->status = state_->status;
            }
            state_->Release();
            state_ = fresh;
            return;
        }
    }
    if (state_) state_->cancel.store(false);
}

void AppUpdater::SetNotifyCallback(LightCallback<void()> cb) {
    SrwLockGuard lk(state_->lock);
    state_->notifyCb = cb;
}

UpdateStatus AppUpdater::GetStatus() const {
    SrwLockGuard lk(state_->lock);
    return state_->status;
}

void AppUpdater::SetPreviewStatus(const UpdateStatus& st) {
    SrwLockGuard lk(state_->lock);
    state_->status = st;
}

int AppUpdater::CompareVersions(std::wstring_view remoteTag, std::wstring_view currentVer) noexcept {
    int rMaj = 0, rMin = 0, rPat = 0;
    int cMaj = 0, cMin = 0, cPat = 0;
    if (!ParseSemVerTriplet(remoteTag, rMaj, rMin, rPat)) return 0;
    if (!ParseSemVerTriplet(currentVer, cMaj, cMin, cPat)) return 0;
    if (rMaj != cMaj) return rMaj - cMaj;
    if (rMin != cMin) return rMin - cMin;
    return rPat - cPat;
}

void AppUpdater::CleanupPreviousUpdateArtifact() noexcept {
    wchar_t curExe[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(nullptr, curExe, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return;
    std::wstring oldExe = std::wstring(curExe, len) + L".old";
    if (GetFileAttributesW(oldExe.c_str()) != INVALID_FILE_ATTRIBUTES) {
        for (int i = 0; i < 6; ++i) {
            if (DeleteFileW(oldExe.c_str())) break;
            Sleep(120);
        }
    }
}

UpdateStatus AppUpdater::CheckForUpdatesSync() {
    const std::wstring apiUrl =
        std::wstring(L"https://api.github.com/repos/") +
        WINMONITOR_GITHUB_OWNER_W + L"/" + WINMONITOR_GITHUB_REPO_W + L"/releases/latest";

    HttpFetchResult res{};
    bool ok = FetchWithSystemProxyFallback(apiUrl, true, L"", nullptr, nullptr, nullptr, res);
    return ParseReleaseFetchResult(ok, res);
}

void AppUpdater::CheckForUpdatesAsync(bool silent) {
    LightCallback<void()> savedCb;
    {
        SrwLockGuard lk(state_->lock);
        savedCb = state_->notifyCb;
    }
    CancelAndJoin();
    {
        SrwLockGuard lk(state_->lock);
        state_->notifyCb = savedCb;
    }

    UpdateStatus initSt{};
    initSt.currentVersion = WINMONITOR_VERSION_STR_W;
    initSt.phase = UpdatePhase::Checking;
    if (!silent) {
        state_->PublishStatus(initSt);
    }

    struct CheckCtx {
        SharedState* st;
        bool silent;
    };
    state_->AddRef();
    auto* ctx = new CheckCtx{ state_, silent };
    workerThread_ = CreateThread(nullptr, 65536, [](LPVOID param) -> DWORD {
        auto* rawCtx = static_cast<CheckCtx*>(param);
        SharedState* st = rawCtx->st;
        const bool silentMode = rawCtx->silent;
        delete rawCtx;
        struct StateRefGuard {
            SharedState* p;
            ~StateRefGuard() { if (p) p->Release(); }
        } refGuard{ st };

        const std::wstring apiUrl =
            std::wstring(L"https://api.github.com/repos/") +
            WINMONITOR_GITHUB_OWNER_W + L"/" + WINMONITOR_GITHUB_REPO_W + L"/releases/latest";

        HttpFetchResult fetchRes{};
        bool ok = FetchWithSystemProxyFallback(apiUrl, true, L"", st, nullptr, nullptr, fetchRes);
        if (st->cancel.load()) return 0;

        UpdateStatus res = ParseReleaseFetchResult(ok, fetchRes);
        if (st->cancel.load()) return 0;
        if (silentMode && res.phase != UpdatePhase::Available) {
            if (res.phase == UpdatePhase::UpToDate) {
                SrwLockGuard lk(st->lock);
                st->status = res;
            }
            // Always notify UI so workerThread_ is reaped and one-time WinHTTP/TLS pages are trimmed!
            st->NotifyOnly();
            return 0;
        }
        st->PublishStatus(res);
        return 0;
    }, ctx, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    if (!workerThread_) {
        state_->Release();
        delete ctx;
    }
}

void AppUpdater::DownloadAndApplyAsync(LightCallback<void()> onReadyToExitApp) {
    UpdateStatus cur = GetStatus();
    if (cur.phase != UpdatePhase::Available || cur.downloadUrl.empty()) return;

    LightCallback<void()> savedCb;
    {
        SrwLockGuard lk(state_->lock);
        savedCb = state_->notifyCb;
    }
    CancelAndJoin();
    {
        SrwLockGuard lk(state_->lock);
        state_->notifyCb = savedCb;
    }

    struct DlCtx {
        SharedState* st;
        UpdateStatus cur;
        LightCallback<void()> onExit;
    };
    state_->AddRef();
    auto* ctx = new DlCtx{ state_, std::move(cur), onReadyToExitApp };
    workerThread_ = CreateThread(nullptr, 65536, [](LPVOID param) -> DWORD {
        auto* rawCtx = static_cast<DlCtx*>(param);
        SharedState* st = rawCtx->st;
        UpdateStatus cur = std::move(rawCtx->cur);
        LightCallback<void()> onExit = rawCtx->onExit;
        delete rawCtx;
        struct StateRefGuard {
            SharedState* p;
            ~StateRefGuard() { if (p) p->Release(); }
        } refGuard{ st };

        cur.phase = UpdatePhase::Downloading;
        cur.error = UpdateError::None;
        cur.downloadedBytes = 0;
        cur.progressPercent = 0;
        st->PublishStatus(cur);

        wchar_t exeBuf[MAX_PATH]{};
        DWORD exeLen = GetModuleFileNameW(nullptr, exeBuf, MAX_PATH);
        if (exeLen == 0 || exeLen >= MAX_PATH) {
            cur.phase = UpdatePhase::Failed;
            cur.error = UpdateError::WriteFailed;
            st->PublishStatus(cur);
            return 0;
        }
        const std::wstring curExePath(exeBuf, exeLen);
        const std::wstring stagedPath = curExePath + L".new";

        // Test if current exe directory is directly writable (portable/user folder -> zero UAC atomic swap!)
        bool directWritable = false;
        {
            HANDLE hProbe = CreateFileW(stagedPath.c_str(), GENERIC_WRITE, 0, nullptr,
                                        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (hProbe != INVALID_HANDLE_VALUE) {
                CloseHandle(hProbe);
                DeleteFileW(stagedPath.c_str());
                directWritable = true;
            }
        }

        std::wstring downloadTarget = stagedPath;
        if (!directWritable) {
            wchar_t tmpDir[MAX_PATH]{};
            DWORD tLen = GetTempPathW(MAX_PATH, tmpDir);
            if (tLen == 0 || tLen >= MAX_PATH) {
                cur.phase = UpdatePhase::Failed;
                cur.error = UpdateError::WriteFailed;
                st->PublishStatus(cur);
                return 0;
            }
            downloadTarget = std::wstring(tmpDir, tLen) + L"WinMonitor_update.exe";
        }

        struct DlProgressCtx {
            SharedState* st;
            UpdateStatus* cur;
            int lastPct;
        } progCtx{ st, &cur, -1 };

        HttpFetchResult dlRes{};
        bool ok = FetchWithSystemProxyFallback(
            cur.downloadUrl, false, downloadTarget, st,
            [](void* raw, uint64_t got, uint64_t total) {
                auto* pc = static_cast<DlProgressCtx*>(raw);
                uint64_t denom = (total > 0) ? total : pc->cur->assetSizeBytes;
                int pct = (denom > 0) ? static_cast<int>(std::min<uint64_t>(100, (got * 100ULL) / denom)) : 0;
                if (pct != pc->lastPct) {
                    pc->lastPct = pct;
                    pc->cur->downloadedBytes = got;
                    if (denom > 0) pc->cur->assetSizeBytes = denom;
                    pc->cur->progressPercent = pct;
                    pc->st->PublishStatus(*pc->cur);
                }
            },
            &progCtx,
            dlRes);

        if (st->cancel.load()) {
            DeleteFileW(downloadTarget.c_str());
            return 0;
        }
        cur.usedSystemProxy = dlRes.usedProxy;

        if (!ok || dlRes.statusCode != 200) {
            DeleteFileW(downloadTarget.c_str());
            cur.phase = UpdatePhase::Failed;
            cur.error = UpdateError::NetworkFailed;
            st->PublishStatus(cur);
            return 0;
        }

        if (!ValidateDownloadedPeX64(downloadTarget)) {
            DeleteFileW(downloadTarget.c_str());
            cur.phase = UpdatePhase::Failed;
            cur.error = UpdateError::InvalidPayload;
            st->PublishStatus(cur);
            return 0;
        }

        if (directWritable) {
            // Atomic Windows self-replace: rename running exe -> .old, move .new -> exe, relaunch!
            const std::wstring oldPath = curExePath + L".old";
            DeleteFileW(oldPath.c_str());
            if (!MoveFileExW(curExePath.c_str(), oldPath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
                DeleteFileW(downloadTarget.c_str());
                cur.phase = UpdatePhase::Failed;
                cur.error = UpdateError::WriteFailed;
                st->PublishStatus(cur);
                return 0;
            }
            if (!MoveFileExW(downloadTarget.c_str(), curExePath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
                MoveFileExW(oldPath.c_str(), curExePath.c_str(), MOVEFILE_REPLACE_EXISTING);
                DeleteFileW(downloadTarget.c_str());
                cur.phase = UpdatePhase::Failed;
                cur.error = UpdateError::WriteFailed;
                st->PublishStatus(cur);
                return 0;
            }

            STARTUPINFOW si{};
            si.cb = sizeof(si);
            PROCESS_INFORMATION pi{};
            std::wstring cmdLine = L"\"" + curExePath + L"\" --updated";
            if (CreateProcessW(curExePath.c_str(), cmdLine.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                cur.phase = UpdatePhase::ReadyToRestart;
                cur.progressPercent = 100;
                st->PublishStatus(cur);
                if (onExit && !st->cancel.load()) onExit();
                return 0;
            }
            cur.phase = UpdatePhase::Failed;
            cur.error = UpdateError::WriteFailed;
            st->PublishStatus(cur);
            return 0;
        }

        auto escPs = [](const std::wstring& s) {
            std::wstring out;
            out.reserve(s.size() + 8);
            for (wchar_t c : s) {
                if (c == L'\'') out += L"''";
                else out.push_back(c);
            }
            return out;
        };
        std::wstring psScript =
            L"-NoProfile -WindowStyle Hidden -Command \""
            L"Start-Sleep -Milliseconds 600; "
            L"Copy-Item -LiteralPath '" + escPs(downloadTarget) + L"' -Destination '" + escPs(curExePath) + L"' -Force; "
            L"Remove-Item -LiteralPath '" + escPs(downloadTarget) + L"' -Force -ErrorAction SilentlyContinue; "
            L"Start-Process -FilePath '" + escPs(curExePath) + L"' -ArgumentList '--updated'\"";
        HINSTANCE hExec = ShellExecuteW(nullptr, L"runas", L"powershell.exe", psScript.c_str(), nullptr, SW_HIDE);
        if (reinterpret_cast<intptr_t>(hExec) > 32) {
            cur.phase = UpdatePhase::ReadyToRestart;
            cur.progressPercent = 100;
            st->PublishStatus(cur);
            if (onExit && !st->cancel.load()) onExit();
        } else {
            DeleteFileW(downloadTarget.c_str());
            cur.phase = UpdatePhase::Failed;
            cur.error = UpdateError::WriteFailed;
            st->PublishStatus(cur);
        }
        return 0;
    }, ctx, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
    if (!workerThread_) {
        state_->Release();
        delete ctx;
    }
}
