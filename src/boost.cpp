// Keeps the game ahead of background work (builds, emulators, browsers) without touching those programs:
// a slightly higher processor priority, no power throttling, and a share of memory Windows should not page out.
#include "common.h"
#include <psapi.h>

static bool g_on; static DWORD g_class; static SIZE_T g_min, g_max; static HANDLE g_main; static int g_mainPrio;
void BoostSet(bool on) {
    if (on == g_on) return;
    HANDLE me = GetCurrentProcess(); g_on = on;
    PROCESS_POWER_THROTTLING_STATE t{ PROCESS_POWER_THROTTLING_CURRENT_VERSION };
    if (on) {
        g_class = GetPriorityClass(me); GetProcessWorkingSetSize(me, &g_min, &g_max);
        if (g_class == NORMAL_PRIORITY_CLASS || g_class == BELOW_NORMAL_PRIORITY_CLASS) SetPriorityClass(me, ABOVE_NORMAL_PRIORITY_CLASS);
        g_main = OpenThread(THREAD_SET_INFORMATION | THREAD_QUERY_INFORMATION, FALSE, GetWindowThreadProcessId(g_game, nullptr));
        if (g_main) { g_mainPrio = GetThreadPriority(g_main); SetThreadPriority(g_main, THREAD_PRIORITY_ABOVE_NORMAL); }
        t.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED; SetProcessInformation(me, ProcessPowerThrottling, &t, sizeof t);
        HANDLE tok; TOKEN_PRIVILEGES p{ 1 }; p.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        if (OpenProcessToken(me, TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok)) { if (LookupPrivilegeValueW(nullptr, SE_INC_WORKING_SET_NAME, &p.Privileges[0].Luid)) AdjustTokenPrivileges(tok, FALSE, &p, 0, nullptr, nullptr); CloseHandle(tok); }
        MEMORYSTATUSEX m{ sizeof m }; GlobalMemoryStatusEx(&m); SIZE_T want = (SIZE_T)(m.ullTotalPhys / 10 * 3), cap = (SIZE_T)5 << 30, got = 0; if (want > cap) want = cap;
        for (; want >= ((SIZE_T)1 << 30); want -= want / 4) if (SetProcessWorkingSetSize(me, want, want * 2)) { got = want; break; }
        Log("game priority raised, %llu MB of memory kept", (UINT64)got >> 20);
    } else {
        SetPriorityClass(me, g_class); if (g_main) { SetThreadPriority(g_main, g_mainPrio); CloseHandle(g_main); g_main = nullptr; }
        SetProcessInformation(me, ProcessPowerThrottling, &t, sizeof t); SetProcessWorkingSetSize(me, g_min, g_max);
        Log("game priority back to normal");
    }
}
