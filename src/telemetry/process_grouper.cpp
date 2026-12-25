#include "telemetry/process_grouper.h"
#include <numeric>

bool ProcessGroupingEngine::IsCutoffProcess(std::wstring_view imageName, uint32_t pid) noexcept {
    if (pid == 0 || pid == 4) return true;
    return EqualsIgnoreCase(imageName, L"explorer.exe") ||
           EqualsIgnoreCase(imageName, L"services.exe") ||
           EqualsIgnoreCase(imageName, L"svchost.exe")  ||
           EqualsIgnoreCase(imageName, L"wininit.exe")  ||
           EqualsIgnoreCase(imageName, L"System");
}

bool ProcessGroupingEngine::IsBlacklistedPublicHost(std::wstring_view imageName) noexcept {
    return EqualsIgnoreCase(imageName, L"msedgewebview2.exe")     ||
           EqualsIgnoreCase(imageName, L"svchost.exe")            ||
           EqualsIgnoreCase(imageName, L"RuntimeBroker.exe")      ||
           EqualsIgnoreCase(imageName, L"conhost.exe")            ||
           EqualsIgnoreCase(imageName, L"dllhost.exe")            ||
           EqualsIgnoreCase(imageName, L"rundll32.exe")           ||
           EqualsIgnoreCase(imageName, L"taskhostw.exe")          ||
           EqualsIgnoreCase(imageName, L"backgroundTaskHost.exe") ||
           EqualsIgnoreCase(imageName, L"WmiPrvSE.exe")           ||
           EqualsIgnoreCase(imageName, L"ApplicationFrameHost.exe");
}

bool ProcessGroupingEngine::IsWebViewProcess(std::wstring_view imageName) noexcept {
    return EqualsIgnoreCase(imageName, L"msedgewebview2.exe") ||
           EqualsIgnoreCase(imageName, L"WWAHost.exe")        ||
           EqualsIgnoreCase(imageName, L"WebViewHost.exe")    ||
           EqualsIgnoreCase(imageName, L"CefSharp.BrowserSubprocess.exe") ||
           EqualsIgnoreCase(imageName, L"QtWebEngineProcess.exe");
}

static std::wstring StripExeExtension(std::wstring_view name) {
    if (name.size() > 4 && EqualsIgnoreCase(name.substr(name.size() - 4), L".exe")) {
        return std::wstring(name.substr(0, name.size() - 4));
    }
    return std::wstring(name);
}

std::wstring ProcessGroupingEngine::PrettifyPackageName(std::wstring_view pfn) {
    size_t under = pfn.find_last_of(L'_');
    std::wstring_view core = (under != std::wstring_view::npos && under > 0) ? pfn.substr(0, under) : pfn;
    if (core.starts_with(L"Microsoft.Windows.")) core.remove_prefix(18);
    else if (core.starts_with(L"MicrosoftWindows.")) core.remove_prefix(17);
    else if (core.starts_with(L"Microsoft.")) core.remove_prefix(10);
    return std::wstring(core);
}

void ProcessGroupingEngine::TrimTransientMemory() {
    std::unordered_map<uint32_t, size_t>().swap(pidToIdxScratch_);
    std::vector<const ProcessStaticMeta*>().swap(metasScratch_);
    std::unordered_map<std::wstring, HostExeCandidate>().swap(exeCandScratch_);
    std::vector<ProcAssignment>().swap(assignsScratch_);
    std::vector<std::vector<size_t>>().swap(bucketsScratch_);
    if (watchedOrder_.empty()) {
        std::vector<ProcessGroupNode>().swap(fullGroups_);
        std::unordered_map<std::wstring, size_t>().swap(groupKeyToIndex_);
    }
}

void ProcessGroupingEngine::UpdateFullTree(
    const std::vector<RawProcessSample>& rawProcs,
    const NtTelemetryCollector& collector) {

    const size_t n = rawProcs.size();
    fullGroups_.clear();
    groupKeyToIndex_.clear();
    if (n == 0) return;

    pidToIdxScratch_.clear();
    pidToIdxScratch_.reserve(n * 2);
    metasScratch_.assign(n, nullptr);

    for (size_t i = 0; i < n; ++i) {
        pidToIdxScratch_.emplace(rawProcs[i].pid, i);
        metasScratch_[i] = collector.GetStaticMeta(rawProcs[i].pid, rawProcs[i].createTime);
    }

    exeCandScratch_.clear();

    for (size_t i = 0; i < n; ++i) {
        const auto& p = rawProcs[i];
        if (IsBlacklistedPublicHost(p.imageName)) continue;
        const ProcessStaticMeta* m = metasScratch_[i];
        if (m && !m->cachedGroupKey.empty()) {
            const std::wstring& lowerExe = !m->lowerImageName.empty() ? m->lowerImageName : p.imageName;
            auto it = exeCandScratch_.find(lowerExe);
            if (it == exeCandScratch_.end()) {
                std::wstring dName = !m->friendlyAppName.empty() ? m->friendlyAppName : StripExeExtension(p.imageName);
                exeCandScratch_.emplace(lowerExe,
                    HostExeCandidate{ m->cachedGroupKey, m->fullPath, std::move(dName), false, false });
            } else {
                if (it->second.groupKey != m->cachedGroupKey) it->second.ambiguous = true;
                if (!m->fullPath.empty() && !it->second.fullPath.empty() && !EqualsIgnoreCase(it->second.fullPath, m->fullPath)) {
                    it->second.pathAmbiguous = true;
                } else if (it->second.fullPath.empty() && !m->fullPath.empty()) {
                    it->second.fullPath = m->fullPath;
                }
            }
        }
    }

    assignsScratch_.resize(n);

    for (size_t i = 0; i < n; ++i) {
        const auto& proc = rawProcs[i];
        const ProcessStaticMeta* meta = metasScratch_[i];
        ProcAssignment& asg = assignsScratch_[i];
        asg.groupKey.clear();
        asg.origin = GroupLayerOrigin::SameExePath;
        asg.rootProcIdx = i;
        asg.validParentIdx = -1;
        asg.attributedHostIdx = -1;

        if (proc.parentPid != 0 && proc.parentPid != proc.pid) {
            auto pIt = pidToIdxScratch_.find(proc.parentPid);
            if (pIt != pidToIdxScratch_.end()) {
                const auto& par = rawProcs[pIt->second];
                if (par.createTime < proc.createTime) {
                    asg.validParentIdx = static_cast<int32_t>(pIt->second);
                }
            }
        }

        // Layer 1: Same Application Package Identity (PackageFamilyName / AUMID)
        if (meta && meta->cachedGroupOrigin == 1) {
            asg.groupKey.assign(meta->cachedGroupKey);
            asg.origin = GroupLayerOrigin::Package;
            continue;
        }

        // Layer 2: Upward Parent-Child Process Tree Trace with Creation-Time Verification
        size_t curIdx = i;
        bool tracedUp = false;

        if (!IsCutoffProcess(proc.imageName, proc.pid)) {
            uint32_t hops = 0;
            while (hops < 64) {
                const auto& curProc = rawProcs[curIdx];
                if (curProc.parentPid == 0 || curProc.parentPid == curProc.pid) break;

                auto parIt = pidToIdxScratch_.find(curProc.parentPid);
                if (parIt == pidToIdxScratch_.end()) break;

                const size_t parIdx = parIt->second;
                const auto& parProc = rawProcs[parIdx];

                if (!(parProc.createTime < curProc.createTime)) {
                    break;
                }
                if (IsCutoffProcess(parProc.imageName, parProc.pid)) {
                    break;
                }

                curIdx = parIdx;
                tracedUp = true;
                ++hops;

                const ProcessStaticMeta* parMeta = metasScratch_[curIdx];
                if (parMeta && !parMeta->PackageFamilyName().empty()) {
                    break;
                }
            }
        }

        asg.rootProcIdx = curIdx;
        const auto& rootProc = rawProcs[curIdx];
        const ProcessStaticMeta* rootMeta = metasScratch_[curIdx];

        if (rootMeta && rootMeta->cachedGroupOrigin == 1) {
            asg.groupKey.assign(rootMeta->cachedGroupKey);
            asg.origin = GroupLayerOrigin::Package;
            continue;
        }

        // Layer 3: Public Host Blacklist Isolation + Cmdline Attribution
        if (IsBlacklistedPublicHost(rootProc.imageName)) {
            if (rootMeta && rootMeta->ext) {
                const auto& rExt = *rootMeta->ext;
                // 3a. Exact live host PID from --mojo-named-platform-channel-pipe=<HostPid>.<...>
                if (rExt.attributedHostPid != 0 && rExt.attributedHostPid != rootProc.pid) {
                    auto hIt = pidToIdxScratch_.find(rExt.attributedHostPid);
                    if (hIt != pidToIdxScratch_.end()) {
                        const size_t hIdx = hIt->second;
                        const auto& hProc = rawProcs[hIdx];
                        if (!IsCutoffProcess(hProc.imageName, hProc.pid) &&
                            !IsBlacklistedPublicHost(hProc.imageName) &&
                            hProc.createTime <= rootProc.createTime) {
                            asg.attributedHostIdx = static_cast<int32_t>(hIdx);
                            const ProcessStaticMeta* hMeta = metasScratch_[hIdx];
                            if (hMeta && !hMeta->cachedGroupKey.empty()) {
                                asg.groupKey.assign(hMeta->cachedGroupKey);
                                asg.origin = (hMeta->cachedGroupOrigin == 1)
                                    ? GroupLayerOrigin::Package
                                    : GroupLayerOrigin::ProcessTree;
                                continue;
                            }
                        }
                    }
                }
                if (!rExt.attributedPfnGroupKey.empty()) {
                    asg.groupKey.assign(rExt.attributedPfnGroupKey);
                    asg.origin = GroupLayerOrigin::Package;
                    continue;
                }
                if (!rExt.attributedHostLower.empty()) {
                    auto candIt = exeCandScratch_.find(rExt.attributedHostLower);
                    if (candIt != exeCandScratch_.end() && !candIt->second.ambiguous) {
                        asg.groupKey.assign(candIt->second.groupKey);
                        asg.origin = GroupLayerOrigin::HostIsolated;
                        continue;
                    }
                    asg.groupKey.assign(L"WV2:");
                    asg.groupKey.append(rExt.attributedHostLower);
                    asg.groupKey.push_back(L'|');
                    asg.groupKey.append(rExt.webviewUserDataTag);
                    asg.origin = GroupLayerOrigin::HostIsolated;
                    continue;
                }
                if (IsWebViewProcess(rootProc.imageName) && !rExt.webviewUserDataTag.empty()) {
                    asg.groupKey.assign(L"WV2:|");
                    asg.groupKey.append(rExt.webviewUserDataTag);
                    asg.origin = GroupLayerOrigin::HostIsolated;
                    continue;
                }
            }

            wchar_t keyBuf[96];
            int kLen = std::swprintf(keyBuf, 96, L"HOST:%u:%lld",
                                     rootProc.pid, static_cast<long long>(rootProc.createTime));
            asg.groupKey.assign(keyBuf, kLen > 0 ? static_cast<size_t>(kLen) : 0);
            asg.origin = GroupLayerOrigin::HostIsolated;
            continue;
        }

        // Layer 4: Non-Blacklisted Processes Fallback-Merged by Executable Path
        if (rootMeta && !rootMeta->cachedGroupKey.empty()) {
            asg.groupKey.assign(rootMeta->cachedGroupKey);
            asg.origin = tracedUp ? GroupLayerOrigin::ProcessTree : GroupLayerOrigin::SameExePath;
        } else {
            wchar_t keyBuf[96];
            int kLen = std::swprintf(keyBuf, 96, L"KERNEL:%u:%lld",
                                     rootProc.pid, static_cast<long long>(rootProc.createTime));
            asg.groupKey.assign(keyBuf, kLen > 0 ? static_cast<size_t>(kLen) : 0);
            asg.origin = tracedUp ? GroupLayerOrigin::ProcessTree : GroupLayerOrigin::SameExePath;
        }
    }

    for (auto& b : bucketsScratch_) b.clear();
    size_t bucketCount = 0;

    for (size_t i = 0; i < n; ++i) {
        const ProcAssignment& asg = assignsScratch_[i];
        auto it = groupKeyToIndex_.find(asg.groupKey);
        size_t gIdx = 0;
        if (it == groupKeyToIndex_.end()) {
            gIdx = fullGroups_.size();
            groupKeyToIndex_.emplace(asg.groupKey, gIdx);
            ProcessGroupNode grp{};
            grp.groupKey = asg.groupKey;
            grp.origin = asg.origin;
            fullGroups_.push_back(std::move(grp));
            if (bucketCount >= bucketsScratch_.size()) {
                bucketsScratch_.emplace_back();
            }
            ++bucketCount;
        } else {
            gIdx = it->second;
            if (asg.origin == GroupLayerOrigin::Package) {
                fullGroups_[gIdx].origin = GroupLayerOrigin::Package;
            } else if (asg.origin == GroupLayerOrigin::ProcessTree &&
                       fullGroups_[gIdx].origin == GroupLayerOrigin::SameExePath) {
                fullGroups_[gIdx].origin = GroupLayerOrigin::ProcessTree;
            }
        }
        bucketsScratch_[gIdx].push_back(i);
    }

    for (size_t gIdx = 0; gIdx < fullGroups_.size(); ++gIdx) {
        ProcessGroupNode& grp = fullGroups_[gIdx];
        const auto& indices = bucketsScratch_[gIdx];

        // Resolve the calling host app name & executable icon path for any WebView/WebView2 process
        auto resolveWebViewHost = [&](size_t procIdx, std::wstring& outName, std::wstring& outIconPath) {
            outName.clear();
            outIconPath.clear();

            auto fillFromLiveHost = [&](size_t hIdx) {
                const auto& hp = rawProcs[hIdx];
                const ProcessStaticMeta* hm = metasScratch_[hIdx];
                if (hm && !hm->friendlyAppName.empty()) outName = hm->friendlyAppName;
                else outName = StripExeExtension(hp.imageName);
                if (hm && !hm->fullPath.empty()) outIconPath = hm->fullPath;
            };

            // Walk upward through validParentIdx to find both:
            //   (a) the nearest live non-WebView, non-cutoff caller process, and
            //   (b) the topmost WebView browser root (which carries --webview-exe-name / --mojo-pipe / --user-data-dir).
            size_t cur = procIdx;
            size_t wvRoot = procIdx;
            for (int hop = 0; hop < 16; ++hop) {
                if (IsWebViewProcess(rawProcs[cur].imageName)) {
                    wvRoot = cur;
                } else if (!IsCutoffProcess(rawProcs[cur].imageName, rawProcs[cur].pid) &&
                           !IsBlacklistedPublicHost(rawProcs[cur].imageName)) {
                    fillFromLiveHost(cur);
                    return;
                }
                int32_t par = assignsScratch_[cur].validParentIdx;
                if (par < 0 || static_cast<size_t>(par) == cur) break;
                cur = static_cast<size_t>(par);
            }

            // Tier 2: Live host PID captured from --mojo-named-platform-channel-pipe=<HostPid>
            int32_t attrIdx = assignsScratch_[procIdx].attributedHostIdx;
            if (attrIdx < 0) attrIdx = assignsScratch_[wvRoot].attributedHostIdx;
            if (attrIdx >= 0 && static_cast<size_t>(attrIdx) < n) {
                fillFromLiveHost(static_cast<size_t>(attrIdx));
                return;
            }

            const ProcessStaticMeta* rm = metasScratch_[wvRoot];
            const ProcessStaticMeta* pm = metasScratch_[procIdx];
            auto pickMeta = [&](std::wstring_view (ProcessStaticMeta::*getter)() const noexcept) -> std::wstring_view {
                if (rm) {
                    std::wstring_view v = (rm->*getter)();
                    if (!v.empty()) return v;
                }
                if (pm) {
                    std::wstring_view v = (pm->*getter)();
                    if (!v.empty()) return v;
                }
                return {};
            };

            // Also check live mojo PID directly in case WebView2 merged via Layer 1 PFN
            uint32_t mojoPid = (rm && rm->AttributedHostPid()) ? rm->AttributedHostPid()
                             : ((pm && pm->AttributedHostPid()) ? pm->AttributedHostPid() : 0);
            if (mojoPid != 0 && mojoPid != rawProcs[wvRoot].pid) {
                auto hIt = pidToIdxScratch_.find(mojoPid);
                if (hIt != pidToIdxScratch_.end() &&
                    !IsCutoffProcess(rawProcs[hIt->second].imageName, rawProcs[hIt->second].pid) &&
                    !IsBlacklistedPublicHost(rawProcs[hIt->second].imageName)) {
                    fillFromLiveHost(hIt->second);
                    return;
                }
            }

            // Tier 3: Match --webview-exe-name against running non-blacklisted processes
            std::wstring_view hostExe   = pickMeta(&ProcessStaticMeta::AttributedHostExe);
            std::wstring_view hostLower = pickMeta(&ProcessStaticMeta::AttributedHostLower);
            if (!hostLower.empty()) {
                auto candIt = exeCandScratch_.find(std::wstring(hostLower));
                if (candIt != exeCandScratch_.end()) {
                    if (!candIt->second.displayName.empty()) outName = candIt->second.displayName;
                    if (!candIt->second.pathAmbiguous && !candIt->second.fullPath.empty()) {
                        outIconPath = candIt->second.fullPath;
                    }
                }
            }

            // Tier 4: Disk-resolved host exe path & PE friendly name (works even after host app exited!)
            std::wstring_view diskPath = pickMeta(&ProcessStaticMeta::AttributedHostPath);
            std::wstring_view diskName = pickMeta(&ProcessStaticMeta::AttributedHostName);
            if (outIconPath.empty() && !diskPath.empty()) outIconPath.assign(diskPath);
            if (outName.empty() && !diskName.empty()) outName.assign(diskName);

            // Tier 5: Packaged app (PFN) fallback
            if (outName.empty()) {
                std::wstring_view pfn = pickMeta(&ProcessStaticMeta::AttributedPfn);
                if (!pfn.empty()) {
                    outName = PrettifyPackageName(pfn);
                } else if (pm && !pm->PackageFamilyName().empty()) {
                    outName = PrettifyPackageName(pm->PackageFamilyName());
                }
            }

            // Tier 6: Clean executable stem from --webview-exe-name
            if (outName.empty() && !hostExe.empty()) {
                outName = StripExeExtension(hostExe);
            }
        };

        auto assignGroupDisplayMeta = [&](size_t primaryGlobalIdx) {
            const auto& repProc = rawProcs[primaryGlobalIdx];
            const ProcessStaticMeta* repMeta = metasScratch_[primaryGlobalIdx];

            grp.representativePid = repProc.pid;
            grp.isBlacklistedHost = IsBlacklistedPublicHost(repProc.imageName);
            if (repMeta) {
                grp.iconExePath = repMeta->fullPath;
                grp.packageFamilyName.assign(repMeta->PackageFamilyName());
            }

            if (grp.groupKey.starts_with(L"WV2:") || IsWebViewProcess(repProc.imageName)) {
                grp.isWebViewGroup = true;
                if (repMeta) grp.webViewExePath = repMeta->fullPath;
                std::wstring hostName, hostIcon;
                resolveWebViewHost(primaryGlobalIdx, hostName, hostIcon);
                if (!hostIcon.empty()) {
                    grp.iconExePath = std::move(hostIcon);
                }
                if (!hostName.empty()) {
                    grp.displayName = std::move(hostName);
                    grp.subtitle = repProc.imageName;
                } else {
                    grp.displayName = L"WebView2";
                    std::wstring_view attrExe = repMeta ? repMeta->AttributedHostExe() : std::wstring_view{};
                    grp.subtitle = !attrExe.empty() ? std::wstring(attrExe) : repProc.imageName;
                }
            } else if (grp.isBlacklistedHost) {
                if (EqualsIgnoreCase(repProc.imageName, L"svchost.exe")) {
                    grp.displayName = L"系统服务宿主";
                    std::wstring_view svcNames = repMeta ? repMeta->ServiceNames() : std::wstring_view{};
                    if (!svcNames.empty()) {
                        grp.subtitle.assign(svcNames);
                    } else if (repMeta && !repMeta->roleLabel.empty()) {
                        grp.subtitle = repMeta->roleLabel;
                    } else {
                        grp.subtitle = L"svchost.exe";
                    }
                } else {
                    grp.displayName = (repMeta && !repMeta->friendlyAppName.empty())
                        ? repMeta->friendlyAppName : repProc.imageName;
                    if (repMeta && !repMeta->roleLabel.empty()) {
                        grp.subtitle = repMeta->roleLabel;
                    } else if (!EqualsIgnoreCase(grp.displayName, repProc.imageName)) {
                        grp.subtitle = repProc.imageName;
                    }
                }
            } else if (repMeta && !repMeta->friendlyAppName.empty()) {
                grp.displayName = repMeta->friendlyAppName;
                if (!EqualsIgnoreCase(grp.displayName, repProc.imageName)) {
                    grp.subtitle = repProc.imageName;
                }
            } else if (repMeta && !repMeta->PackageFamilyName().empty()) {
                grp.displayName = PrettifyPackageName(repMeta->PackageFamilyName());
                grp.subtitle = repProc.imageName;
            } else {
                grp.displayName = repProc.imageName;
            }
        };

        auto emitMember = [&](size_t gi, uint32_t depth, bool isLast, bool multiGroup) {
            const auto& rp = rawProcs[gi];
            const ProcessStaticMeta* m = metasScratch_[gi];

            ProcessMemberNode node{};
            node.pid               = rp.pid;
            node.parentPid         = rp.parentPid;
            node.createTime        = rp.createTime;
            node.treeDepth         = depth;
            node.isLastSibling     = isLast;
            node.imageName         = rp.imageName;
            node.meta              = m;
            node.isWebView         = IsWebViewProcess(rp.imageName);
            if (node.isWebView) {
                resolveWebViewHost(gi, node.hostAppName, node.hostIconPath);
            }
            node.cpuPercent        = rp.cpuPercent;
            node.privateWorkingSet = rp.privateWorkingSet;
            node.workingSet        = rp.workingSet;
            node.commitBytes       = rp.commitBytes;
            node.ioBytesPerSec     = rp.ioBytesPerSec;
            node.threadCount       = rp.threadCount;
            node.handleCount       = rp.handleCount;

            if ((!m || m->roleLabel.empty()) && depth == 0 && multiGroup && !IsBlacklistedPublicHost(rp.imageName)) {
                node.isGroupMain = true;
            }

            grp.totalProcessCount      += 1;
            grp.totalCpuPercent        += rp.cpuPercent;
            grp.totalPrivateWorkingSet += rp.privateWorkingSet;
            grp.totalWorkingSet        += rp.workingSet;
            grp.totalCommitBytes       += rp.commitBytes;
            grp.totalIoBytesPerSec     += rp.ioBytesPerSec;
            grp.totalThreads           += rp.threadCount;
            grp.totalHandles           += rp.handleCount;

            if (grp.iconExePath.empty() && m && !m->fullPath.empty() && !IsBlacklistedPublicHost(rp.imageName)) {
                grp.iconExePath = m->fullPath;
            }
            grp.members.push_back(std::move(node));
        };

        // Fast-path for single-process groups (~80% of groups): ZERO temporary maps/vectors/sorts!
        if (indices.size() == 1) {
            assignGroupDisplayMeta(indices[0]);
            grp.members.reserve(1);
            emitMember(indices[0], 0, true, false);
        } else {
            std::unordered_map<size_t, size_t> globalToLocal;
            globalToLocal.reserve(indices.size() * 2);
            for (size_t localIdx = 0; localIdx < indices.size(); ++localIdx) {
                globalToLocal.emplace(indices[localIdx], localIdx);
            }

            std::vector<std::vector<size_t>> childrenOf(indices.size());
            std::vector<size_t> localRoots;
            for (size_t localIdx = 0; localIdx < indices.size(); ++localIdx) {
                size_t globalIdx = indices[localIdx];
                int32_t parGlobal = assignsScratch_[globalIdx].validParentIdx;
                if (parGlobal >= 0) {
                    auto pLocalIt = globalToLocal.find(static_cast<size_t>(parGlobal));
                    if (pLocalIt != globalToLocal.end() && pLocalIt->second != localIdx) {
                        childrenOf[pLocalIt->second].push_back(localIdx);
                        continue;
                    }
                }
                localRoots.push_back(localIdx);
            }

            auto sortLocalByCreate = [&](std::vector<size_t>& vec) {
                if (vec.size() <= 1) return;
                std::sort(vec.begin(), vec.end(), [&](size_t a, size_t b) {
                    const auto& pa = rawProcs[indices[a]];
                    const auto& pb = rawProcs[indices[b]];
                    if (pa.createTime != pb.createTime) return pa.createTime < pb.createTime;
                    return pa.pid < pb.pid;
                });
            };
            sortLocalByCreate(localRoots);
            for (auto& ch : childrenOf) sortLocalByCreate(ch);

            size_t primaryGlobalIdx = indices[localRoots.empty() ? 0 : localRoots[0]];
            for (size_t lr : localRoots) {
                size_t gi = indices[lr];
                if (!IsBlacklistedPublicHost(rawProcs[gi].imageName)) {
                    primaryGlobalIdx = gi;
                    break;
                }
            }
            assignGroupDisplayMeta(primaryGlobalIdx);

            grp.members.reserve(indices.size());
            auto dfsEmit = [&](auto& self, size_t localIdx, uint32_t depth, bool isLast) -> void {
                emitMember(indices[localIdx], depth, isLast, true);
                const auto& kids = childrenOf[localIdx];
                for (size_t k = 0; k < kids.size(); ++k) {
                    self(self, kids[k], std::min<uint32_t>(depth + 1, 8), k + 1 == kids.size());
                }
            };

            for (size_t r = 0; r < localRoots.size(); ++r) {
                dfsEmit(dfsEmit, localRoots[r], 0, r + 1 == localRoots.size());
            }
        }

        if (watchedSet_.find(grp.groupKey) != watchedSet_.end()) {
            for (auto& w : watchedOrder_) {
                if (w.groupKey == grp.groupKey) {
                    w.lastDisplayName = grp.displayName;
                    if (!grp.iconExePath.empty()) w.lastIconPath = grp.iconExePath;
                    break;
                }
            }
        }
    }
}

std::vector<std::wstring> ProcessGroupingEngine::SplitSearchKeywords(std::wstring_view query) {
    std::vector<std::wstring> out;
    size_t i = 0;
    while (i < query.size()) {
        while (i < query.size() &&
               (query[i] == L' ' || query[i] == L'\t' || query[i] == L',' ||
                query[i] == L';' || query[i] == L'|' || query[i] == L'，' || query[i] == L'；')) {
            ++i;
        }
        if (i >= query.size()) break;
        size_t start = i;
        while (i < query.size() &&
               query[i] != L',' && query[i] != L';' && query[i] != L'|' &&
               query[i] != L'，' && query[i] != L'；') {
            ++i;
        }
        size_t end = i;
        while (end > start && (query[end - 1] == L' ' || query[end - 1] == L'\t')) {
            --end;
        }
        if (end > start) {
            // Pre-lowercase keyword once so per-process matching skips redundant needle lowercasing!
            out.push_back(ToLowerW(query.substr(start, end - start)));
        }
    }
    return out;
}

static bool ContainsPreLowered(std::wstring_view haystack, std::wstring_view needleLower) noexcept {
    if (needleLower.empty()) return true;
    if (haystack.size() < needleLower.size()) return false;
    const wchar_t firstN = needleLower[0];
    const size_t limit = haystack.size() - needleLower.size();
    for (size_t i = 0; i <= limit; ++i) {
        if (FastLowerW(haystack[i]) != firstN) continue;
        bool match = true;
        for (size_t j = 1; j < needleLower.size(); ++j) {
            if (FastLowerW(haystack[i + j]) != needleLower[j]) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

bool ProcessGroupingEngine::MatchesAnyKeyword(
    const ProcessMemberNode& m,
    const std::vector<std::wstring>& keywords) {
    if (keywords.empty()) return true;

    // Fast integer-to-wchar PID formatting without swprintf varargs overhead
    wchar_t pidRev[16];
    size_t pidLen = 0;
    uint32_t tmpPid = m.pid;
    do {
        pidRev[pidLen++] = static_cast<wchar_t>(L'0' + (tmpPid % 10u));
        tmpPid /= 10u;
    } while (tmpPid != 0);
    wchar_t pidBuf[16];
    for (size_t k = 0; k < pidLen; ++k) {
        pidBuf[k] = pidRev[pidLen - 1 - k];
    }
    const std::wstring_view pidView(pidBuf, pidLen);

    for (const auto& kw : keywords) {
        if (ContainsPreLowered(m.imageName, kw) ||
            ContainsPreLowered(m.FriendlyName(), kw) ||
            ContainsPreLowered(m.RoleLabel(), kw) ||
            ContainsPreLowered(m.hostAppName, kw) ||
            ContainsPreLowered(m.FullPath(), kw) ||
            ContainsPreLowered(m.CommandLine(), kw) ||
            (pidView.find(kw) != std::wstring_view::npos)) {
            return true;
        }
    }
    return false;
}

bool ProcessGroupingEngine::GroupHeaderMatchesAnyKeyword(
    const ProcessGroupNode& g,
    const std::vector<std::wstring>& keywords) {
    if (keywords.empty()) return true;
    for (const auto& kw : keywords) {
        if (ContainsPreLowered(g.displayName, kw) ||
            ContainsPreLowered(g.subtitle, kw) ||
            ContainsPreLowered(g.packageFamilyName, kw) ||
            ContainsPreLowered(g.iconExePath, kw)) {
            return true;
        }
    }
    return false;
}

void ProcessGroupingEngine::BuildPresentationRows(
    std::wstring_view searchQuery,
    bool onlyWatched,
    SortColumn sortCol,
    bool sortDescending,
    std::vector<FlatTableRow>& outRows,
    bool flatDetailsMode) const {

    outRows.clear();
    const auto keywords = SplitSearchKeywords(searchQuery);
    const bool hasTextFilter = !keywords.empty();

    // Task Manager Flat Details Mode: emit every individual process sorted directly
    if (flatDetailsMode) {
        for (size_t gIdx = 0; gIdx < fullGroups_.size(); ++gIdx) {
            const ProcessGroupNode& g = fullGroups_[gIdx];
            const bool watched = IsGroupWatched(g.groupKey);
            if (onlyWatched && !watched) continue;

            for (size_t mIdx = 0; mIdx < g.members.size(); ++mIdx) {
                if (hasTextFilter && !MatchesAnyKeyword(g.members[mIdx], keywords) &&
                    !GroupHeaderMatchesAnyKeyword(g, keywords)) {
                    continue;
                }
                FlatTableRow row{};
                row.isGroupHeader = false;
                row.isFlatDetail  = true;
                row.groupIndex    = gIdx;
                row.memberIndex   = mIdx;
                row.isWatched     = watched;
                outRows.push_back(row);
            }
        }

        std::sort(outRows.begin(), outRows.end(), [&](const FlatTableRow& a, const FlatTableRow& b) {
            const auto& ma = fullGroups_[a.groupIndex].members[a.memberIndex];
            const auto& mb = fullGroups_[b.groupIndex].members[b.memberIndex];
            int cmp = 0;
            switch (sortCol) {
            case SortColumn::Name:
                cmp = _wcsicmp(ma.imageName.c_str(), mb.imageName.c_str());
                break;
            case SortColumn::Pid:
                cmp = (ma.pid < mb.pid) ? -1 : (ma.pid > mb.pid ? 1 : 0);
                break;
            case SortColumn::Cpu:
                cmp = (ma.cpuPercent < mb.cpuPercent) ? -1 : (ma.cpuPercent > mb.cpuPercent ? 1 : 0);
                if (cmp == 0) cmp = (ma.privateWorkingSet < mb.privateWorkingSet) ? -1 : (ma.privateWorkingSet > mb.privateWorkingSet ? 1 : 0);
                break;
            case SortColumn::Memory:
                cmp = (ma.privateWorkingSet < mb.privateWorkingSet) ? -1 : (ma.privateWorkingSet > mb.privateWorkingSet ? 1 : 0);
                break;
            case SortColumn::DiskIo:
                cmp = (ma.ioBytesPerSec < mb.ioBytesPerSec) ? -1 : (ma.ioBytesPerSec > mb.ioBytesPerSec ? 1 : 0);
                break;
            case SortColumn::Threads:
                cmp = (ma.threadCount < mb.threadCount) ? -1 : (ma.threadCount > mb.threadCount ? 1 : 0);
                break;
            case SortColumn::Handles:
                cmp = (ma.handleCount < mb.handleCount) ? -1 : (ma.handleCount > mb.handleCount ? 1 : 0);
                break;
            case SortColumn::Commit:
                cmp = (ma.commitBytes < mb.commitBytes) ? -1 : (ma.commitBytes > mb.commitBytes ? 1 : 0);
                break;
            }
            if (cmp == 0) return ma.pid < mb.pid;
            return sortDescending ? (cmp > 0) : (cmp < 0);
        });
        return;
    }

    // Smart 4-Layer Grouped Tree Mode
    struct FilteredGroupRef {
        size_t groupIdx;
        uint32_t matchedCount;
        std::vector<size_t> visibleMemberIndices;
    };
    std::vector<FilteredGroupRef> visibleGroups;
    visibleGroups.reserve(fullGroups_.size());

    for (size_t gIdx = 0; gIdx < fullGroups_.size(); ++gIdx) {
        const ProcessGroupNode& g = fullGroups_[gIdx];
        if (onlyWatched && !IsGroupWatched(g.groupKey)) {
            continue;
        }

        if (!hasTextFilter) {
            FilteredGroupRef ref{};
            ref.groupIdx = gIdx;
            ref.matchedCount = g.totalProcessCount;
            visibleGroups.push_back(std::move(ref));
        } else {
            std::vector<size_t> matchedMembers;
            for (size_t mIdx = 0; mIdx < g.members.size(); ++mIdx) {
                if (MatchesAnyKeyword(g.members[mIdx], keywords)) {
                    matchedMembers.push_back(mIdx);
                }
            }
            const bool headerMatches = GroupHeaderMatchesAnyKeyword(g, keywords);
            if (matchedMembers.empty() && !headerMatches) {
                continue;
            }

            FilteredGroupRef ref{};
            ref.groupIdx = gIdx;
            if (!matchedMembers.empty()) {
                ref.matchedCount = static_cast<uint32_t>(matchedMembers.size());
                ref.visibleMemberIndices = std::move(matchedMembers);
            } else {
                ref.matchedCount = g.totalProcessCount;
                ref.visibleMemberIndices.resize(g.members.size());
                std::iota(ref.visibleMemberIndices.begin(), ref.visibleMemberIndices.end(), 0);
            }
            visibleGroups.push_back(std::move(ref));
        }
    }

    std::sort(visibleGroups.begin(), visibleGroups.end(), [&](const FilteredGroupRef& a, const FilteredGroupRef& b) {
        const auto& ga = fullGroups_[a.groupIdx];
        const auto& gb = fullGroups_[b.groupIdx];
        int cmp = 0;
        switch (sortCol) {
        case SortColumn::Name:
            cmp = _wcsicmp(ga.displayName.c_str(), gb.displayName.c_str());
            break;
        case SortColumn::Pid:
            cmp = (ga.representativePid < gb.representativePid) ? -1 :
                  (ga.representativePid > gb.representativePid ? 1 : 0);
            break;
        case SortColumn::Cpu:
            cmp = (ga.totalCpuPercent < gb.totalCpuPercent) ? -1 :
                  (ga.totalCpuPercent > gb.totalCpuPercent ? 1 : 0);
            if (cmp == 0) {
                cmp = (ga.totalPrivateWorkingSet < gb.totalPrivateWorkingSet) ? -1 :
                      (ga.totalPrivateWorkingSet > gb.totalPrivateWorkingSet ? 1 : 0);
            }
            break;
        case SortColumn::Memory:
            cmp = (ga.totalPrivateWorkingSet < gb.totalPrivateWorkingSet) ? -1 :
                  (ga.totalPrivateWorkingSet > gb.totalPrivateWorkingSet ? 1 : 0);
            break;
        case SortColumn::DiskIo:
            cmp = (ga.totalIoBytesPerSec < gb.totalIoBytesPerSec) ? -1 :
                  (ga.totalIoBytesPerSec > gb.totalIoBytesPerSec ? 1 : 0);
            break;
        case SortColumn::Threads:
            cmp = (ga.totalThreads < gb.totalThreads) ? -1 :
                  (ga.totalThreads > gb.totalThreads ? 1 : 0);
            break;
        case SortColumn::Handles:
            cmp = (ga.totalHandles < gb.totalHandles) ? -1 :
                  (ga.totalHandles > gb.totalHandles ? 1 : 0);
            break;
        case SortColumn::Commit:
            cmp = (ga.totalCommitBytes < gb.totalCommitBytes) ? -1 :
                  (ga.totalCommitBytes > gb.totalCommitBytes ? 1 : 0);
            break;
        }
        if (cmp == 0) {
            cmp = _wcsicmp(ga.displayName.c_str(), gb.displayName.c_str());
            return cmp < 0;
        }
        return sortDescending ? (cmp > 0) : (cmp < 0);
    });

    for (const auto& vg : visibleGroups) {
        const ProcessGroupNode& g = fullGroups_[vg.groupIdx];
        const bool expanded = IsGroupExpanded(g.groupKey);
        const bool watched  = IsGroupWatched(g.groupKey);

        FlatTableRow hdr{};
        hdr.isGroupHeader     = true;
        hdr.isFlatDetail      = false;
        hdr.groupIndex        = vg.groupIdx;
        hdr.isExpanded        = expanded;
        hdr.isWatched         = watched;
        hdr.hasFilterBadge    = hasTextFilter;
        hdr.visibleMatchCount = vg.matchedCount;
        hdr.totalMemberCount  = g.totalProcessCount;
        outRows.push_back(hdr);

        if (expanded && g.members.size() >= 1) {
            if (!hasTextFilter) {
                for (size_t mIdx = 0; mIdx < g.members.size(); ++mIdx) {
                    FlatTableRow child{};
                    child.isGroupHeader = false;
                    child.isFlatDetail  = false;
                    child.groupIndex    = vg.groupIdx;
                    child.memberIndex   = mIdx;
                    child.isWatched     = watched;
                    outRows.push_back(child);
                }
            } else {
                for (size_t mIdx : vg.visibleMemberIndices) {
                    FlatTableRow child{};
                    child.isGroupHeader = false;
                    child.isFlatDetail  = false;
                    child.groupIndex    = vg.groupIdx;
                    child.memberIndex   = mIdx;
                    child.isWatched     = watched;
                    outRows.push_back(child);
                }
            }
        }
    }
}

bool ProcessGroupingEngine::IsGroupWatched(const std::wstring& groupKey) const {
    return watchedSet_.find(groupKey) != watchedSet_.end();
}

void ProcessGroupingEngine::AddWatchGroup(const std::wstring& groupKey) {
    if (groupKey.empty() || IsGroupWatched(groupKey)) return;
    watchedSet_.insert(groupKey);
    SavedWatchEntry entry{};
    entry.groupKey = groupKey;
    if (const auto* g = FindGroupByKey(groupKey)) {
        entry.lastDisplayName = g->displayName;
        entry.lastIconPath = g->iconExePath;
    } else {
        entry.lastDisplayName = groupKey;
    }
    watchedOrder_.push_back(std::move(entry));
}

void ProcessGroupingEngine::RemoveWatchGroup(const std::wstring& groupKey) {
    if (!IsGroupWatched(groupKey)) return;
    watchedSet_.erase(groupKey);
    watchedOrder_.erase(
        std::remove_if(watchedOrder_.begin(), watchedOrder_.end(),
                       [&](const SavedWatchEntry& e) { return e.groupKey == groupKey; }),
        watchedOrder_.end());
}

void ProcessGroupingEngine::ToggleWatchGroup(const std::wstring& groupKey) {
    if (IsGroupWatched(groupKey)) RemoveWatchGroup(groupKey);
    else AddWatchGroup(groupKey);
}

void ProcessGroupingEngine::ClearWatchedGroups() {
    watchedSet_.clear();
    watchedOrder_.clear();
}

void ProcessGroupingEngine::CollectWatchedSnapshots(std::vector<WatchedAppItem>& outItems) const {
    outItems.clear();
    outItems.reserve(watchedOrder_.size());
    for (const auto& saved : watchedOrder_) {
        WatchedAppItem item{};
        item.groupKey = saved.groupKey;
        if (const auto* g = FindGroupByKey(saved.groupKey)) {
            item.displayName       = g->displayName;
            item.iconExePath       = g->iconExePath;
            item.isRunning         = true;
            item.processCount      = g->totalProcessCount;
            item.representativePid = g->representativePid;
            item.cpuPercent        = g->totalCpuPercent;
            item.privateWorkingSet = g->totalPrivateWorkingSet;
            item.ioBytesPerSec     = g->totalIoBytesPerSec;
        } else {
            item.displayName = saved.lastDisplayName;
            item.iconExePath = saved.lastIconPath;
            item.isRunning   = false;
        }
        outItems.push_back(std::move(item));
    }
}

bool ProcessGroupingEngine::IsGroupExpanded(const std::wstring& groupKey) const {
    return expandedGroups_.find(groupKey) != expandedGroups_.end();
}

void ProcessGroupingEngine::ToggleExpandGroup(const std::wstring& groupKey) {
    auto it = expandedGroups_.find(groupKey);
    if (it != expandedGroups_.end()) expandedGroups_.erase(it);
    else expandedGroups_.insert(groupKey);
}

void ProcessGroupingEngine::ExpandAll() {
    for (const auto& g : fullGroups_) {
        if (g.totalProcessCount > 1) {
            expandedGroups_.insert(g.groupKey);
        }
    }
}

void ProcessGroupingEngine::CollapseAll() {
    expandedGroups_.clear();
}

const ProcessGroupNode* ProcessGroupingEngine::FindGroupByKey(const std::wstring& groupKey) const noexcept {
    auto it = groupKeyToIndex_.find(groupKey);
    if (it == groupKeyToIndex_.end() || it->second >= fullGroups_.size()) return nullptr;
    return &fullGroups_[it->second];
}
