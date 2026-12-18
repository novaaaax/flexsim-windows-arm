// Experimental local host, FlexSim 27.1.0.185 only. No external threads or process handles.
#define WIN32_LEAN_AND_MEAN
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <windows.h>

#include <bcrypt.h>
#include <string.h>
#include <wchar.h>
#if !defined(__x86_64__) || defined(__arm64ec__)
#error Build for Windows x64 with LLVM-MinGW.
#endif

// This adapter is deliberately limited to a single known build.
// Hold a read-only handle while checking and loading the same local file.
#define ENGINE_SHA256 "A94ABA046820C25A4D45A425C19EE1EC8F971D96C6C7EF79525914F80AB280DC"
#define STATUS_PROC_RVA 0xa4edc0
static BOOL matchBuild(HANDLE file) {
    BYTE digest[32], chunk[65536];
    char hex[65];
    BCRYPT_ALG_HANDLE alg = NULL;
    BCRYPT_HASH_HANDLE hash = NULL;
    DWORD n = 0;
    BOOL match = FALSE;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, NULL, 0) < 0)
        goto done;
    if (BCryptCreateHash(alg, &hash, NULL, 0, NULL, 0, 0) < 0)
        goto done;
    for (;;) {
        if (!ReadFile(file, chunk, sizeof chunk, &n, NULL))
            goto done;
        if (n == 0)
            break;
        if (BCryptHashData(hash, chunk, n, 0) < 0)
            goto done;
    }
    if (BCryptFinishHash(hash, digest, sizeof digest, 0) < 0)
        goto done;
    for (unsigned i = 0; i < sizeof digest; ++i)
        snprintf(hex + 2 * i, 3, "%02X", (unsigned)digest[i]);
    match = strcmp(hex, ENGINE_SHA256) == 0;
done:
    if (hash)
        BCryptDestroyHash(hash);
    if (alg)
        BCryptCloseAlgorithmProvider(alg, 0);
    return match;
}

static int fail(const wchar_t *reason) {
    MessageBoxW(NULL, reason, L"FlexSim on Windows Arm | Community launcher", MB_OK | MB_ICONERROR);
    return 2;
}

__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) DWORD AmdPowerXpressRequestHighPerformance = 1;
static HMODULE engine;
static DWORD owner;
static HHOOK observer;
static FILE *trace;
static WNDPROC paint;
static unsigned messages, changes;
static int checking;
static void record(const char *fmt, ...) {
    if (!trace)
        return;
    va_list args;
    va_start(args, fmt);
    vfprintf(trace, fmt, args);
    va_end(args);
    fputc('\n', trace);
    fflush(trace);
}
__declspec(dllexport) FARPROC getexportedfunction(const char *name) {
    return GetProcAddress(engine ? engine : GetModuleHandleW(L"flexsim.dll"), name);
}
// Keep the fifth argument space alive across the entire original window procedure.
// Windows x64 uses the same first four arguments for both functions.
static LRESULT CALLBACK statusBridge(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    typedef LRESULT(CALLBACK * Frame)(HWND, UINT, WPARAM, LPARAM, ULONG_PTR, ULONG_PTR);
    if (messages++ < 10)
        record("status message %04x", msg);
    volatile LRESULT result = ((Frame)paint)(hwnd, msg, w, l, 0, 0);
    return result;
}
static BOOL CALLBACK inspectWindow(HWND hwnd, LPARAM unused) {
    if (GetWindowThreadProcessId(hwnd, NULL) != owner)
        return TRUE;
    WNDPROC p = (WNDPROC)GetWindowLongPtrA(hwnd, GWLP_WNDPROC);
    if (p == paint) {
        char cls[100] = {0};
        GetClassNameA(hwnd, cls, 99);
        if (lstrcmpiA(cls, "msctls_statusbar32") != 0)
            return TRUE;
        if ((WNDPROC)SetWindowLongPtrA(hwnd, GWLP_WNDPROC, (LONG_PTR)statusBridge) == paint) {
            ++changes;
            record("registered %s", cls);
        }
    }
    return TRUE;
}
// Observe only this host's own UI thread and only the matched status control.
static LRESULT CALLBACK onMessage(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && !checking) {
        checking = 1;
        const CWPSTRUCT *c = (const CWPSTRUCT *)lp;
        inspectWindow(c->hwnd, 0);
        if (!changes && (c->message == WM_SHOWWINDOW || c->message == WM_WINDOWPOSCHANGING ||
                         c->message == WM_SETTEXT || c->message == WM_CHANGEUISTATE ||
                         c->message == WM_UPDATEUISTATE || c->message == WM_PAINT)) {
            HWND root = GetAncestor(c->hwnd, GA_ROOT);
            if (root)
                EnumChildWindows(root, inspectWindow, 0);
        }
        checking = 0;
    }
    return CallNextHookEx(observer, code, wp, lp);
}
typedef void *(*App)(void);
typedef int (*Start)(void *, const wchar_t *, int, int);
typedef int (*Finish)(void *);
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE previous, PWSTR args, int show) {
    wchar_t home[MAX_PATH];
    DWORD len = GetModuleFileNameW(NULL, home, MAX_PATH);
    if (!len || len >= MAX_PATH)
        return 2;
    wchar_t *end = wcsrchr(home, L'\\');
    if (!end)
        return 2;
    *end = 0;
    if (!SetCurrentDirectoryW(home))
        return 2;
    wchar_t dll[MAX_PATH];
    if (swprintf(dll, MAX_PATH, L"%ls\\flexsim.dll", home) < 0 || wcslen(home) + 14 >= MAX_PATH)
        return 2;
    HANDLE pin = CreateFileW(dll, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                             FILE_ATTRIBUTE_NORMAL, NULL);
    BOOL matched = pin != INVALID_HANDLE_VALUE && matchBuild(pin);
    BOOL check = wcscmp(args, L"--check") == 0;
    if (!matched || check) {
        if (pin != INVALID_HANDLE_VALUE)
            CloseHandle(pin);
        if (check)
            return matched ? 0 : 2;
        return fail(L"Missing or unsupported flexsim.dll. Use your own matching Autodesk FlexSim "
                    L"2027 Update 1 installation.");
    }
    if (!wcsstr(args, L"--type=")) {
        trace = fopen("ArmEditor.log", "a");
        if (trace) {
            fseek(trace, 0, SEEK_END);
            if (ftell(trace) > 131072) {
                fclose(trace);
                trace = fopen("ArmEditor.log", "w");
            }
        }
    }
    owner = GetCurrentThreadId();
    engine = LoadLibraryExW(dll, NULL,
                            LOAD_LIBRARY_SEARCH_APPLICATION_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    CloseHandle(pin);
    if (!engine)
        return fail(
            L"The verified engine could not be loaded. Check the installation and dependencies.");
    App app = (App)GetProcAddress(engine, "?getInstance@FlexSimApplication@@SAAEAV1@XZ");
    Start start = (Start)GetProcAddress(engine, "?initialize@FlexSimApplication@@QEAAHPEB_WHH@Z");
    Finish finish = (Finish)GetProcAddress(engine, "?cleanup@FlexSimApplication@@QEAAHXZ");
    if (!app || !start || !finish)
        return fail(L"Missing FlexSim desktop entry points.");
    paint = (WNDPROC)((uintptr_t)engine + STATUS_PROC_RVA);
    void *self = app();
    observer = SetWindowsHookExA(WH_CALLWNDPROC, onMessage, NULL, owner);
    record("pid %lu starting UI on own thread %lu observer %d", GetCurrentProcessId(), owner,
           observer != NULL);
    if (!observer)
        return fail(L"Could not observe the launcher's own UI thread.");
    int rc = start(self, args, show, 1);
    record("startup returned %d status windows %u calls %u", rc, changes, messages);
    int immediate = finish(app());
    record("cleanup returned %d", immediate);
    UnhookWindowsHookEx(observer);
    if (trace) {
        fclose(trace);
        trace = NULL;
    }
    // Match the normal desktop host once the engine has finished its own cleanup.
    if (immediate)
        TerminateProcess(GetCurrentProcess(), (UINT)rc);
    return rc;
}
