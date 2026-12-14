// ═══════════════════════════════════════════════════════════════════════════════
// Nighthawk PDF Reader — main.cpp
// Entry point. Sets DPI awareness BEFORE any window creation, inits COM.
// ═══════════════════════════════════════════════════════════════════════════════
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <ole2.h>

#include "ui/Window.hpp"
#include "utils/Log.hpp"
#include "utils/Timer.hpp"

// Link pragmas consolidated here
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shlwapi.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "comdlg32.lib")

// ComCtl6 activation (for themed common controls)
#pragma comment(linker, \
    "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' " \
    "version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")

// ── Exception filter: dump ring log and stack trace before crash ───────────────
static LONG WINAPI NighthawkExceptionFilter(EXCEPTION_POINTERS* ep) noexcept {
    FILE* f = fopen("crash.txt", "w");
    if (f && ep && ep->ExceptionRecord) {
        fprintf(f, "Crash! ExceptionCode: 0x%08X at Address: %p\n",
                ep->ExceptionRecord->ExceptionCode,
                ep->ExceptionRecord->ExceptionAddress);
        if (ep->ExceptionRecord->ExceptionCode == EXCEPTION_ACCESS_VIOLATION &&
            ep->ExceptionRecord->NumberParameters >= 2) {
            fprintf(f, "Access violation %s address %p\n",
                    ep->ExceptionRecord->ExceptionInformation[0] == 0 ? "reading" : "writing",
                    (void*)ep->ExceptionRecord->ExceptionInformation[1]);
        }

        HANDLE process = GetCurrentProcess();
        SymInitialize(process, NULL, TRUE);

        HANDLE thread = GetCurrentThread();
        STACKFRAME64 stackFrame = {};
#if defined(_M_X64)
        DWORD machineType = IMAGE_FILE_MACHINE_AMD64;
        stackFrame.AddrPC.Offset = ep->ContextRecord->Rip;
        stackFrame.AddrPC.Mode = AddrModeFlat;
        stackFrame.AddrFrame.Offset = ep->ContextRecord->Rbp;
        stackFrame.AddrFrame.Mode = AddrModeFlat;
        stackFrame.AddrStack.Offset = ep->ContextRecord->Rsp;
        stackFrame.AddrStack.Mode = AddrModeFlat;
#endif
        CONTEXT ctx = *ep->ContextRecord;
        for (int frame = 0; frame < 32; ++frame) {
            if (!StackWalk64(machineType, process, thread, &stackFrame, &ctx, NULL, SymFunctionTableAccess64, SymGetModuleBase64, NULL))
                break;
            DWORD64 displacement = 0;
            char buffer[sizeof(SYMBOL_INFO) + MAX_SYM_NAME * sizeof(TCHAR)] = {};
            PSYMBOL_INFO pSymbol = (PSYMBOL_INFO)buffer;
            pSymbol->SizeOfStruct = sizeof(SYMBOL_INFO);
            pSymbol->MaxNameLen = MAX_SYM_NAME;

            DWORD lineDisp = 0;
            IMAGEHLP_LINE64 line = {};
            line.SizeOfStruct = sizeof(IMAGEHLP_LINE64);

            if (SymFromAddr(process, stackFrame.AddrPC.Offset, &displacement, pSymbol)) {
                if (SymGetLineFromAddr64(process, stackFrame.AddrPC.Offset, &lineDisp, &line)) {
                    fprintf(f, "  [%d] %s - %s:%d\n", frame, pSymbol->Name, line.FileName, line.LineNumber);
                } else {
                    fprintf(f, "  [%d] %s (addr: %llx)\n", frame, pSymbol->Name, stackFrame.AddrPC.Offset);
                }
            } else {
                fprintf(f, "  [%d] (addr: %llx)\n", frame, stackFrame.AddrPC.Offset);
            }
        }
        fclose(f);
    }

    HANDLE hDumpFile = CreateFileW(L"nighthawk_crash.dmp", GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hDumpFile != INVALID_HANDLE_VALUE) {
        MINIDUMP_EXCEPTION_INFORMATION mdei;
        mdei.ThreadId = GetCurrentThreadId();
        mdei.ExceptionPointers = ep;
        mdei.ClientPointers = FALSE;
        MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), hDumpFile, MiniDumpNormal, &mdei, NULL, NULL);
        CloseHandle(hDumpFile);
    }

    Nighthawk::Log::DumpRing();
    OutputDebugStringA("[Nighthawk] Unhandled exception — crash details written to crash.txt\n");
    return EXCEPTION_CONTINUE_SEARCH;
}

// ── WinMain ───────────────────────────────────────────────────────────────────
int WINAPI wWinMain(
    _In_     HINSTANCE hInstance,
    _In_opt_ HINSTANCE /*hPrevInstance*/,
    _In_     LPWSTR    lpCmdLine,
    _In_     int       /*nShowCmd*/)
{
    // ── MUST be first: PerMonitorV2 DPI awareness ─────────────────────────────
    // This call MUST happen before any HWND is created.
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    // ── Crash handler (dumps ring buffer) ─────────────────────────────────────
    SetUnhandledExceptionFilter(NighthawkExceptionFilter);

    // ── COM init (needed for file dialogs, WIC, DWrite) ──────────────────────
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    if (FAILED(hr)) {
        OutputDebugStringA("[Nighthawk] CoInitializeEx failed\n");
        return -1;
    }

    Nighthawk::Log::Info("Nighthawk PDF Reader starting (build: " __DATE__ " " __TIME__ ")");

    Nighthawk::Stopwatch startupTimer;
    startupTimer.Start();

    // ── Create main window ────────────────────────────────────────────────────
    Nighthawk::Window window;
    if (!window.Create(hInstance)) {
        Nighthawk::Log::Error("Window creation failed");
        CoUninitialize();
        return -1;
    }

    startupTimer.Stop();
    Nighthawk::Log::Info("Startup time: %.1f ms", startupTimer.ElapsedMs());

    // ── Open document passed on command line (if any) ─────────────────────────
    bool openedFromCmdline = false;
    if (lpCmdLine && wcslen(lpCmdLine) > 0) {
        std::wstring path = lpCmdLine;
        if (path.front() == L'"' && path.back() == L'"' && path.size() >= 2) {
            path = path.substr(1, path.size() - 2);
        }
        // Trim stray whitespace so it cannot leak into persisted paths
        while (!path.empty() && iswspace(static_cast<wint_t>(path.back())))  path.pop_back();
        while (!path.empty() && iswspace(static_cast<wint_t>(path.front()))) path.erase(path.begin());
        // Resolve to absolute so settings/recent entries survive CWD changes
        wchar_t abs[MAX_PATH] = {};
        if (!path.empty() &&
            GetFullPathNameW(path.c_str(), MAX_PATH, abs, nullptr) > 0) {
            path = abs;
        }
        if (!path.empty()) {
            window.OpenFile(path);
            openedFromCmdline = true;
        }
    }
    if (!openedFromCmdline) {
        window.RestoreLastSession();
    }

    // ── Message pump ──────────────────────────────────────────────────────────
    int result = window.RunMessageLoop();

    Nighthawk::Log::Info("Nighthawk PDF Reader exiting (code %d)", result);
    CoUninitialize();
    return result;
}
