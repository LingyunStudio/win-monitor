#pragma once

#include "telemetry/nt_queries.h"
#ifndef _NTDEF_
using NTSTATUS = LONG;
#endif
#include <d3dkmthk.h>

namespace NtInternal {

constexpr ULONG kSystemProcessorPerformanceInformation = 8;
constexpr ULONG kSystemProcessInformation              = 5;
constexpr ULONG kSystemExtendedHandleInformation       = 64;
constexpr ULONG kSystemProcessIdInformation            = 88;
constexpr ULONG kProcessCommandLineInformation         = 60;
constexpr ULONG kThreadQuerySetWin32StartAddress       = 9;
constexpr ULONG kObjectNameInformation                 = 1;
constexpr ULONG kObjectTypeInformation                 = 2;
constexpr NTSTATUS kStatusInfoLengthMismatch           = static_cast<NTSTATUS>(0xC0000004L);

struct NT_UNICODE_STRING {
    USHORT Length;
    USHORT MaximumLength;
    PWSTR  Buffer;
};

struct NT_SYSTEM_PROCESS_ID_INFORMATION {
    HANDLE ProcessId;
    NT_UNICODE_STRING ImageName;
};

using FnNtQuerySystemInformation = NTSTATUS(NTAPI*)(
    ULONG SystemInformationClass,
    PVOID SystemInformation,
    ULONG SystemInformationLength,
    PULONG ReturnLength);

using FnNtQueryInformationProcess = NTSTATUS(NTAPI*)(
    HANDLE ProcessHandle,
    ULONG ProcessInformationClass,
    PVOID ProcessInformation,
    ULONG ProcessInformationLength,
    PULONG ReturnLength);

using FnNtQueryInformationThread = NTSTATUS(NTAPI*)(
    HANDLE ThreadHandle,
    ULONG ThreadInformationClass,
    PVOID ThreadInformation,
    ULONG ThreadInformationLength,
    PULONG ReturnLength);

using FnNtQueryObject = NTSTATUS(NTAPI*)(
    HANDLE Handle,
    ULONG ObjectInformationClass,
    PVOID ObjectInformation,
    ULONG ObjectInformationLength,
    PULONG ReturnLength);

using FnNtPowerInformation = NTSTATUS(NTAPI*)(
    INT InformationLevel,
    PVOID InputBuffer,
    ULONG InputBufferLength,
    PVOID OutputBuffer,
    ULONG OutputBufferLength);

using FnNtSuspendProcess          = NTSTATUS(NTAPI*)(HANDLE ProcessHandle);
using FnNtResumeProcess           = NTSTATUS(NTAPI*)(HANDLE ProcessHandle);
using FnGetPackageFamilyName      = LONG(WINAPI*)(HANDLE hProcess, UINT32* len, PWSTR buf);
using FnGetApplicationUserModelId = LONG(WINAPI*)(HANDLE hProcess, UINT32* len, PWSTR buf);
using FnD3DKMTQueryStatistics     = NTSTATUS(APIENTRY*)(const D3DKMT_QUERYSTATISTICS*);

extern FnNtQuerySystemInformation  g_NtQuerySystemInformation;
extern FnNtQueryInformationProcess g_NtQueryInformationProcess;
extern FnNtQueryInformationThread  g_NtQueryInformationThread;
extern FnNtQueryObject             g_NtQueryObject;
extern FnNtPowerInformation        g_NtPowerInformation;
extern FnNtSuspendProcess          g_NtSuspendProcess;
extern FnNtResumeProcess           g_NtResumeProcess;
extern FnGetPackageFamilyName      g_GetPackageFamilyName;
extern FnGetApplicationUserModelId g_GetApplicationUserModelId;
extern FnD3DKMTQueryStatistics     g_D3DKMTQueryStatistics;

std::wstring ExtractExePathFromCommand(std::wstring_view cmd);

} // namespace NtInternal
