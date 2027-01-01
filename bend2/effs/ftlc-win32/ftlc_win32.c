// ftlc_win32.c: Dynamic Win32 / Winsock2 / BCrypt / UCRT shim for FTLC 0.5.8+ (x64 Windows).
//
// FTLC on Windows x64 compiles C with System V AMD64 ABI, 8-byte long, 4-byte UTF-32 wchar_t,
// and ships POSIX headers rather than the Windows SDK. Since FTLC 0.5.8, <dlfcn.h> (dlopen/dlsym)
// and __builtin_ftl_callback bridge SysV <-> MS x64 calls and callbacks natively.
// This shim:
//   1. Lazily loads kernel32, user32/gdi32/imm32, ws2_32, bcrypt, and ucrtbase (or msvcrt) via dlopen/dlsym.
//   2. Wraps Win32 callbacks (WNDPROC, LPTHREAD_START_ROUTINE, PVECTORED_EXCEPTION_HANDLER) with __builtin_ftl_callback.
//   3. Translates UTF-32 wchar_t <-> UTF-16 at W-variant Win32 boundaries.
//   4. Translates Linux-numbered O_* flags and UCRT errno <-> FTLC errno.

#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>

#include "winsock2.h"
#include "ws2tcpip.h"
#include "windows.h"
#include "bcrypt.h"
#include "direct.h"
#include "io.h"
#include "process.h"
#include "sys/stat.h"

// Win64 WNDCLASSW layout with UTF-16 string pointers and raw callback pointer.
typedef struct {
    UINT style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    HINSTANCE hInstance;
    HICON hIcon;
    HCURSOR hCursor;
    HBRUSH hbrBackground;
    const uint16_t *lpszMenuName;
    const uint16_t *lpszClassName;
} REAL_WNDCLASSW;

// ---------------------------------------------------------------------------
// 1. Resolved Win32 / Winsock / BCrypt / UCRT function pointers (lazy per-DLL)
// ---------------------------------------------------------------------------
static int g_k32 = 0, g_ui = 0, g_ws2 = 0, g_bcr = 0, g_crt = 0;
static void *h_k32, *h_u32, *h_g32, *h_ws2, *h_bcr, *h_imm, *h_crt;

// Kernel32
static void (*pInitializeCriticalSection)(LPCRITICAL_SECTION);
static void (*pDeleteCriticalSection)(LPCRITICAL_SECTION);
static void (*pEnterCriticalSection)(LPCRITICAL_SECTION);
static void (*pLeaveCriticalSection)(LPCRITICAL_SECTION);
static void (*pAcquireSRWLockExclusive)(PSRWLOCK);
static void (*pReleaseSRWLockExclusive)(PSRWLOCK);
static BOOL (*pSleepConditionVariableSRW)(PCONDITION_VARIABLE, PSRWLOCK, DWORD, ULONG);
static void (*pWakeConditionVariable)(PCONDITION_VARIABLE);
static void (*pWakeAllConditionVariable)(PCONDITION_VARIABLE);
static DWORD (*pGetLastError)(void);
static void (*pSetLastError)(DWORD);
static BOOL (*pCloseHandle)(HANDLE);
static HANDLE (*pGetStdHandle)(DWORD);
static DWORD (*pGetFileType)(HANDLE);
static BOOL (*pReadFile)(HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED);
static BOOL (*pWriteFile)(HANDLE, LPCVOID, DWORD, LPDWORD, LPOVERLAPPED);
static BOOL (*pGetOverlappedResult)(HANDLE, LPOVERLAPPED, LPDWORD, BOOL);
static BOOL (*pCancelIoEx)(HANDLE, LPOVERLAPPED);
static BOOL (*pDeviceIoControl)(HANDLE, DWORD, LPVOID, DWORD, LPVOID, DWORD, LPDWORD, LPOVERLAPPED);
static HANDLE (*pCreateEventA)(LPSECURITY_ATTRIBUTES, BOOL, BOOL, LPCSTR);
static HANDLE (*pCreateEventW)(LPSECURITY_ATTRIBUTES, BOOL, BOOL, const uint16_t *);
static BOOL (*pSetEvent)(HANDLE);
static BOOL (*pResetEvent)(HANDLE);
static DWORD (*pWaitForSingleObject)(HANDLE, DWORD);
static DWORD (*pWaitForMultipleObjects)(DWORD, const HANDLE *, BOOL, DWORD);
static HANDLE (*pCreateThread)(LPSECURITY_ATTRIBUTES, SIZE_T, void *, LPVOID, DWORD, LPDWORD);
static DWORD (*pGetCurrentThreadId)(void);
static void (*pSleep)(DWORD);
static BOOL (*pSwitchToThread)(void);
static void (*pExitProcess)(UINT);
static DWORD (*pGetTickCount)(void);
static ULONGLONG (*pGetTickCount64)(void);
static BOOL (*pQueryPerformanceCounter)(LARGE_INTEGER *);
static BOOL (*pQueryPerformanceFrequency)(LARGE_INTEGER *);
static void (*pGetSystemInfo)(LPSYSTEM_INFO);
static LPVOID (*pVirtualAlloc)(LPVOID, SIZE_T, DWORD, DWORD);
static BOOL (*pVirtualFree)(LPVOID, SIZE_T, DWORD);
static BOOL (*pVirtualProtect)(LPVOID, SIZE_T, DWORD, LPDWORD);
static HANDLE (*pCreateFileA)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
static DWORD (*pGetFileAttributesA)(LPCSTR);
static HANDLE (*pFindFirstFileA)(LPCSTR, LPWIN32_FIND_DATAA);
static BOOL (*pFindNextFileA)(HANDLE, LPWIN32_FIND_DATAA);
static BOOL (*pFindClose)(HANDLE);
static HANDLE (*pCreateFileMappingW)(HANDLE, LPSECURITY_ATTRIBUTES, DWORD, DWORD, DWORD, const uint16_t *);
static LPVOID (*pMapViewOfFile)(HANDLE, DWORD, DWORD, DWORD, SIZE_T);
static BOOL (*pUnmapViewOfFile)(LPCVOID);
static BOOL (*pCreatePipe)(HANDLE *, HANDLE *, LPSECURITY_ATTRIBUTES, DWORD);
static HANDLE (*pCreateNamedPipeA)(LPCSTR, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, LPSECURITY_ATTRIBUTES);
static BOOL (*pConnectNamedPipe)(HANDLE, LPOVERLAPPED);
static BOOL (*pPeekNamedPipe)(HANDLE, LPVOID, DWORD, LPDWORD, LPDWORD, LPDWORD);
static BOOL (*pSetNamedPipeHandleState)(HANDLE, LPDWORD, LPDWORD, LPDWORD);
static BOOL (*pSetHandleInformation)(HANDLE, DWORD, DWORD);
static BOOL (*pCreateProcessA)(LPCSTR, LPSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCSTR, LPSTARTUPINFOA, LPPROCESS_INFORMATION);
static BOOL (*pTerminateProcess)(HANDLE, UINT);
static BOOL (*pGetExitCodeProcess)(HANDLE, LPDWORD);
static DWORD (*pGetModuleFileNameA)(HMODULE, LPSTR, DWORD);
static HMODULE (*pGetModuleHandleW)(const uint16_t *);
static HMODULE (*pLoadLibraryA)(LPCSTR);
static PVOID (*pAddVectoredExceptionHandler)(ULONG, void *);

// User32 / Gdi32 / Imm32
static ATOM (*pRegisterClassW)(const REAL_WNDCLASSW *);
static HWND (*pCreateWindowExW)(DWORD, const uint16_t *, const uint16_t *, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
static BOOL (*pDestroyWindow)(HWND);
static BOOL (*pShowWindow)(HWND, int);
static BOOL (*pUpdateWindow)(HWND);
static BOOL (*pIsWindow)(HWND);
static BOOL (*pIsWindowVisible)(HWND);
static BOOL (*pSetWindowTextW)(HWND, const uint16_t *);
static int (*pGetWindowTextW)(HWND, uint16_t *, int);
static LRESULT (*pDefWindowProcW)(HWND, UINT, WPARAM, LPARAM);
static LRESULT (*pSendMessageW)(HWND, UINT, WPARAM, LPARAM);
static BOOL (*pPeekMessageW)(LPMSG, HWND, UINT, UINT, UINT);
static BOOL (*pTranslateMessage)(const MSG *);
static LRESULT (*pDispatchMessageW)(const MSG *);
static LONG (*pGetWindowLongW)(HWND, int);
static LONG (*pSetWindowLongW)(HWND, int, LONG);
static LONG_PTR (*pGetWindowLongPtrW)(HWND, int);
static LONG_PTR (*pSetWindowLongPtrW)(HWND, int, LONG_PTR);
static BOOL (*pGetClientRect)(HWND, LPRECT);
static BOOL (*pAdjustWindowRect)(LPRECT, DWORD, BOOL);
static BOOL (*pClientToScreen)(HWND, LPPOINT);
static BOOL (*pScreenToClient)(HWND, LPPOINT);
static BOOL (*pSetWindowPos)(HWND, HWND, int, int, int, int, UINT);
static BOOL (*pGetWindowPlacement)(HWND, WINDOWPLACEMENT *);
static BOOL (*pSetWindowPlacement)(HWND, const WINDOWPLACEMENT *);
static HMONITOR (*pMonitorFromWindow)(HWND, DWORD);
static BOOL (*pGetMonitorInfoW)(HMONITOR, LPMONITORINFO);
static BOOL (*pEnumDisplaySettingsW)(const uint16_t *, DWORD, DEVMODEW *);
static BOOL (*pClipCursor)(const RECT *);
static int (*pShowCursor)(BOOL);
static BOOL (*pSetCursorPos)(int, int);
static HCURSOR (*pLoadCursorW)(HINSTANCE, const uint16_t *);
static BOOL (*pTrackMouseEvent)(LPTRACKMOUSEEVENT);
static HDC (*pBeginPaint)(HWND, LPPAINTSTRUCT);
static BOOL (*pEndPaint)(HWND, const PAINTSTRUCT *);
static HDC (*pGetDC)(HWND);
static int (*pReleaseDC)(HWND, HDC);
static int (*pFillRect)(HDC, const RECT *, HBRUSH);
static BOOL (*pGetPointerInfo)(UINT32, POINTER_INFO *);
static BOOL (*pGetPointerTouchInfo)(UINT32, POINTER_TOUCH_INFO *);
static BOOL (*pGetPointerPenInfo)(UINT32, POINTER_PEN_INFO *);

static HGDIOBJ (*pGetStockObject)(int);
static int (*pStretchDIBits)(HDC, int, int, int, int, int, int, int, int, const void *, const BITMAPINFO *, UINT, DWORD);
static HIMC (*pImmGetContext)(HWND);
static BOOL (*pImmReleaseContext)(HWND, HIMC);
static LONG (*pImmGetCompositionStringW)(HIMC, DWORD, LPVOID, DWORD);

// BCrypt
static NTSTATUS (*pBCryptGenRandom)(void *, PUCHAR, ULONG, ULONG);

// Winsock2
static int (*pWSAStartup)(uint16_t, WSADATA *);
static int (*pWSAGetLastError)(void);
static void (*pWSASetLastError)(int);
static SOCKET (*pWSASocketW)(int, int, int, void *, uint32_t, uint32_t);
static int (*pWSAPoll)(WSAPOLLFD *, uint32_t, int);
static int (*pclosesocket)(SOCKET);
static int (*pioctlsocket)(SOCKET, uint32_t, uint32_t *);
static int (*pbind)(SOCKET, const struct sockaddr *, int);
static int (*plisten)(SOCKET, int);
static SOCKET (*paccept)(SOCKET, struct sockaddr *, int *);
static int (*pconnect)(SOCKET, const struct sockaddr *, int);
static int (*psend)(SOCKET, const char *, int, int);
static int (*precv)(SOCKET, char *, int, int);
static int (*psendto)(SOCKET, const char *, int, int, const struct sockaddr *, int);
static int (*precvfrom)(SOCKET, char *, int, int, struct sockaddr *, int *);
static int (*pgetsockname)(SOCKET, struct sockaddr *, int *);
static int (*pgetpeername)(SOCKET, struct sockaddr *, int *);
static int (*psetsockopt)(SOCKET, int, int, const char *, int);
static int (*pgetsockopt)(SOCKET, int, int, char *, int *);
static int (*pshutdown)(SOCKET, int);
static int (*pgetaddrinfo)(const char *, const char *, const struct addrinfo *, struct addrinfo **);
static void (*pfreeaddrinfo)(struct addrinfo *);
static const char *(*pinet_ntop)(int, const void *, char *, size_t);
static int (*pinet_pton)(int, const char *, void *);

// UCRT
static int (*p_open)(const char *, int, int);
static int (*p_close)(int);
static int (*p_read)(int, void *, unsigned int);
static int (*p_write)(int, const void *, unsigned int);
static int64_t (*p_lseeki64)(int, int64_t, int);
static int64_t (*p_telli64)(int);
static intptr_t (*p_get_osfhandle)(int);
static int (*p_open_osfhandle)(intptr_t, int);
static int (*p_pipe)(int *, unsigned int, int);
static int (*p_dup)(int);
static int (*p_dup2)(int, int);
static int (*p_isatty)(int);
static int (*p_setmode)(int, int);
static int (*p_setmaxstdio)(int);
static int (*p_access)(const char *, int);
static int (*p_unlink)(const char *);
static int (*p_putenv_s)(const char *, const char *);
static int (*p_mkdir)(const char *);
static int (*p_chdir)(const char *);
static char *(*p_getcwd)(char *, int);
static int (*p_getpid)(void);
static int (*p_fstat64)(int, struct _stat64 *);
static int (*p_stat64)(const char *, struct _stat64 *);
static int *(*p_errno)(void);

typedef struct { void **slot; const char *name; } W32Sym;

static __attribute__((noinline)) void w32_resolve(void *mod, const W32Sym *syms, size_t n) {
    if (!mod) return;
    for (size_t i = 0; i < n; i++) {
        *syms[i].slot = dlsym(mod, syms[i].name);
    }
}

#define S(n) { (void **)&p##n, #n }

static __attribute__((noinline)) void w32_init_k32_slow(void) {
    if (g_k32) return;
    h_k32 = dlopen("kernel32.dll", RTLD_NOW);
    static const W32Sym k32_syms[] = {
        S(InitializeCriticalSection), S(DeleteCriticalSection), S(EnterCriticalSection), S(LeaveCriticalSection),
        S(AcquireSRWLockExclusive), S(ReleaseSRWLockExclusive),
        S(SleepConditionVariableSRW), S(WakeConditionVariable), S(WakeAllConditionVariable),
        S(GetLastError), S(SetLastError), S(CloseHandle), S(GetStdHandle), S(GetFileType),
        S(ReadFile), S(WriteFile), S(GetOverlappedResult), S(CancelIoEx), S(DeviceIoControl),
        S(CreateEventA), S(CreateEventW), S(SetEvent), S(ResetEvent),
        S(WaitForSingleObject), S(WaitForMultipleObjects),
        S(CreateThread), S(GetCurrentThreadId), S(Sleep), S(SwitchToThread), S(ExitProcess),
        S(GetTickCount), S(GetTickCount64), S(QueryPerformanceCounter), S(QueryPerformanceFrequency), S(GetSystemInfo),
        S(VirtualAlloc), S(VirtualFree), S(VirtualProtect),
        S(CreateFileA), S(GetFileAttributesA), S(FindFirstFileA), S(FindNextFileA), S(FindClose),
        S(CreateFileMappingW), S(MapViewOfFile), S(UnmapViewOfFile),
        S(CreatePipe), S(CreateNamedPipeA), S(ConnectNamedPipe), S(PeekNamedPipe), S(SetNamedPipeHandleState), S(SetHandleInformation),
        S(CreateProcessA), S(TerminateProcess), S(GetExitCodeProcess), S(GetModuleFileNameA), S(GetModuleHandleW), S(LoadLibraryA),
        S(AddVectoredExceptionHandler),
    };
    w32_resolve(h_k32, k32_syms, sizeof(k32_syms) / sizeof(k32_syms[0]));
    __atomic_store_n(&g_k32, 1, __ATOMIC_RELEASE);
}

static inline void w32_k32(void) {
    if (__builtin_expect(!g_k32, 0)) w32_init_k32_slow();
}

static __attribute__((noinline)) void w32_init_ui_slow(void) {
    if (g_ui) return;
    h_u32 = dlopen("user32.dll", RTLD_NOW);
    h_g32 = dlopen("gdi32.dll", RTLD_NOW);
    h_imm = dlopen("imm32.dll", RTLD_NOW);
    static const W32Sym u32_syms[] = {
        S(RegisterClassW), S(CreateWindowExW), S(DestroyWindow), S(ShowWindow), S(UpdateWindow),
        S(IsWindow), S(IsWindowVisible), S(SetWindowTextW), S(GetWindowTextW), S(DefWindowProcW), S(SendMessageW),
        S(PeekMessageW), S(TranslateMessage), S(DispatchMessageW),
        S(GetWindowLongW), S(SetWindowLongW), S(GetWindowLongPtrW), S(SetWindowLongPtrW),
        S(GetClientRect), S(AdjustWindowRect), S(ClientToScreen), S(ScreenToClient),
        S(SetWindowPos), S(GetWindowPlacement), S(SetWindowPlacement),
        S(MonitorFromWindow), S(GetMonitorInfoW), S(EnumDisplaySettingsW),
        S(ClipCursor), S(ShowCursor), S(SetCursorPos), S(LoadCursorW), S(TrackMouseEvent),
        S(BeginPaint), S(EndPaint), S(GetDC), S(ReleaseDC), S(FillRect),
        S(GetPointerInfo), S(GetPointerTouchInfo), S(GetPointerPenInfo),
    };
    static const W32Sym g32_syms[] = { S(GetStockObject), S(StretchDIBits) };
    static const W32Sym imm_syms[] = { S(ImmGetContext), S(ImmReleaseContext), S(ImmGetCompositionStringW) };
    w32_resolve(h_u32, u32_syms, sizeof(u32_syms) / sizeof(u32_syms[0]));
    w32_resolve(h_g32, g32_syms, sizeof(g32_syms) / sizeof(g32_syms[0]));
    w32_resolve(h_imm, imm_syms, sizeof(imm_syms) / sizeof(imm_syms[0]));
    __atomic_store_n(&g_ui, 1, __ATOMIC_RELEASE);
}

static inline void w32_ui(void) {
    if (__builtin_expect(!g_ui, 0)) w32_init_ui_slow();
}

static __attribute__((noinline)) void w32_init_ws2_slow(void) {
    if (g_ws2) return;
    h_ws2 = dlopen("ws2_32.dll", RTLD_NOW);
    static const W32Sym ws2_syms[] = {
        S(WSAStartup), S(WSAGetLastError), S(WSASetLastError), S(WSASocketW), S(WSAPoll),
        S(closesocket), S(ioctlsocket), S(bind), S(listen), S(accept), S(connect),
        S(send), S(recv), S(sendto), S(recvfrom), S(getsockname), S(getpeername),
        S(setsockopt), S(getsockopt), S(shutdown),
        S(getaddrinfo), S(freeaddrinfo), S(inet_ntop), S(inet_pton),
    };
    w32_resolve(h_ws2, ws2_syms, sizeof(ws2_syms) / sizeof(ws2_syms[0]));
    __atomic_store_n(&g_ws2, 1, __ATOMIC_RELEASE);
}

static inline void w32_ws2(void) {
    if (__builtin_expect(!g_ws2, 0)) w32_init_ws2_slow();
}

static __attribute__((noinline)) void w32_init_bcr_slow(void) {
    if (g_bcr) return;
    h_bcr = dlopen("bcrypt.dll", RTLD_NOW);
    static const W32Sym bcr_syms[] = { S(BCryptGenRandom) };
    w32_resolve(h_bcr, bcr_syms, 1);
    __atomic_store_n(&g_bcr, 1, __ATOMIC_RELEASE);
}

static inline void w32_bcr(void) {
    if (__builtin_expect(!g_bcr, 0)) w32_init_bcr_slow();
}

static __attribute__((noinline)) void w32_init_crt_slow(void) {
    if (g_crt) return;
    h_crt = dlopen("ucrtbase.dll", RTLD_NOW);
    if (!h_crt) h_crt = dlopen("msvcrt.dll", RTLD_NOW);
    static const W32Sym crt_syms[] = {
        S(_open), S(_close), S(_read), S(_write), S(_lseeki64), S(_telli64),
        S(_get_osfhandle), S(_open_osfhandle), S(_pipe), S(_dup), S(_dup2),
        S(_isatty), S(_setmode), S(_setmaxstdio), S(_access), S(_unlink), S(_putenv_s),
        S(_mkdir), S(_chdir), S(_getcwd), S(_getpid), S(_fstat64), S(_stat64),
        S(_errno),
    };
    w32_resolve(h_crt, crt_syms, sizeof(crt_syms) / sizeof(crt_syms[0]));
    __atomic_store_n(&g_crt, 1, __ATOMIC_RELEASE);
}

static inline void w32_crt(void) {
    if (__builtin_expect(!g_crt, 0)) w32_init_crt_slow();
}

#undef S

// ---------------------------------------------------------------------------
// 2. UTF-32 (FTLC wchar_t) <-> UTF-16 (Win32) & UTF-8 helpers
// ---------------------------------------------------------------------------
static uint16_t *w32_to_u16_alloc(const wchar_t *s) {
    if (!s) return 0;
    if ((uintptr_t)s < 0x10000u) return (uint16_t *)(uintptr_t)s; // MAKEINTRESOURCE / ATOM
    size_t len = 0;
    while (s[len]) len++;
    uint16_t *out = (uint16_t *)malloc((len * 2 + 1) * sizeof(uint16_t));
    if (!out) return 0;
    size_t j = 0;
    for (size_t i = 0; i < len; i++) {
        uint32_t cp = (uint32_t)s[i];
        if (cp <= 0xFFFFu) {
            out[j++] = (uint16_t)cp;
        } else if (cp <= 0x10FFFFu) {
            cp -= 0x10000u;
            out[j++] = (uint16_t)(0xD800u | (cp >> 10));
            out[j++] = (uint16_t)(0xDC00u | (cp & 0x3FFu));
        } else {
            out[j++] = 0xFFFDu;
        }
    }
    out[j] = 0;
    return out;
}

static void w32_free_u16(const wchar_t *orig, uint16_t *u16) {
    if (u16 && (uintptr_t)orig >= 0x10000u) free(u16);
}

int ftlc_MultiByteToWideChar(UINT cp, DWORD flags, LPCSTR src, int cbSrc, LPWSTR dst, int cchDst) {
    (void)cp; (void)flags;
    if (!src) return 0;
    size_t slen = (cbSrc < 0) ? (strlen(src) + 1) : (size_t)cbSrc;
    const uint8_t *p = (const uint8_t *)src;
    size_t i = 0;
    int out_n = 0;
    while (i < slen) {
        uint32_t code = 0;
        uint8_t c = p[i];
        if (c < 0x80) {
            code = c; i += 1;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < slen) {
            code = ((uint32_t)(c & 0x1F) << 6) | (p[i+1] & 0x3F); i += 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < slen) {
            code = ((uint32_t)(c & 0x0F) << 12) | ((uint32_t)(p[i+1] & 0x3F) << 6) | (p[i+2] & 0x3F); i += 3;
        } else if ((c & 0xF8) == 0xF0 && i + 3 < slen) {
            code = ((uint32_t)(c & 0x07) << 18) | ((uint32_t)(p[i+1] & 0x3F) << 12) | ((uint32_t)(p[i+2] & 0x3F) << 6) | (p[i+3] & 0x3F); i += 4;
        } else {
            code = 0xFFFDu; i += 1;
        }
        if (dst && cchDst > 0) {
            if (out_n >= cchDst) break;
            dst[out_n] = (wchar_t)code;
        }
        out_n++;
    }
    return out_n;
}

int ftlc_WideCharToMultiByte(UINT cp, DWORD flags, LPCWSTR src, int cchSrc, LPSTR dst, int cbDst, LPCSTR defCh, LPBOOL usedDef) {
    (void)cp; (void)flags; (void)defCh; (void)usedDef;
    if (!src) return 0;
    size_t slen = 0;
    if (cchSrc < 0) { while (src[slen]) slen++; slen++; }
    else slen = (size_t)cchSrc;
    int out_n = 0;
    for (size_t i = 0; i < slen; i++) {
        uint32_t code = (uint32_t)src[i];
        // Handle UTF-16 surrogate pair passed in wchar_t[2] by Bend's window_char
        if (code >= 0xD800u && code <= 0xDBFFu && i + 1 < slen) {
            uint32_t lo = (uint32_t)src[i + 1];
            if (lo >= 0xDC00u && lo <= 0xDFFFu) {
                code = 0x10000u + (((code - 0xD800u) << 10) | (lo - 0xDC00u));
                i++;
            }
        }
        uint8_t tmp[4];
        int k = 0;
        if (code < 0x80) { tmp[0] = (uint8_t)code; k = 1; }
        else if (code < 0x800) { tmp[0] = (uint8_t)(0xC0 | (code >> 6)); tmp[1] = (uint8_t)(0x80 | (code & 0x3F)); k = 2; }
        else if (code < 0x10000) { tmp[0] = (uint8_t)(0xE0 | (code >> 12)); tmp[1] = (uint8_t)(0x80 | ((code >> 6) & 0x3F)); tmp[2] = (uint8_t)(0x80 | (code & 0x3F)); k = 3; }
        else { tmp[0] = (uint8_t)(0xF0 | (code >> 18)); tmp[1] = (uint8_t)(0x80 | ((code >> 12) & 0x3F)); tmp[2] = (uint8_t)(0x80 | ((code >> 6) & 0x3F)); tmp[3] = (uint8_t)(0x80 | (code & 0x3F)); k = 4; }
        if (dst && cbDst > 0) {
            if (out_n + k > cbDst) break;
            memcpy(dst + out_n, tmp, (size_t)k);
        }
        out_n += k;
    }
    return out_n;
}

// ---------------------------------------------------------------------------
// 3. Dynamic lookup & Kernel32 wrappers
// ---------------------------------------------------------------------------
void *ftlc_GetProcAddress(HMODULE h, LPCSTR name) {
    if (!h || !name || (uintptr_t)name < 0x10000u) return 0;
    return dlsym(h, name);
}

void ftlc_InitializeCriticalSection(LPCRITICAL_SECTION cs) { w32_k32(); if (pInitializeCriticalSection) pInitializeCriticalSection(cs); }
void ftlc_DeleteCriticalSection(LPCRITICAL_SECTION cs) { w32_k32(); if (pDeleteCriticalSection) pDeleteCriticalSection(cs); }
void ftlc_EnterCriticalSection(LPCRITICAL_SECTION cs) { w32_k32(); if (pEnterCriticalSection) pEnterCriticalSection(cs); }
void ftlc_LeaveCriticalSection(LPCRITICAL_SECTION cs) { w32_k32(); if (pLeaveCriticalSection) pLeaveCriticalSection(cs); }
void ftlc_AcquireSRWLockExclusive(PSRWLOCK l) { w32_k32(); if (pAcquireSRWLockExclusive) pAcquireSRWLockExclusive(l); }
void ftlc_ReleaseSRWLockExclusive(PSRWLOCK l) { w32_k32(); if (pReleaseSRWLockExclusive) pReleaseSRWLockExclusive(l); }
BOOL ftlc_SleepConditionVariableSRW(PCONDITION_VARIABLE cv, PSRWLOCK l, DWORD ms, ULONG fl) { w32_k32(); return pSleepConditionVariableSRW ? pSleepConditionVariableSRW(cv, l, ms, fl) : 0; }
void ftlc_WakeConditionVariable(PCONDITION_VARIABLE cv) { w32_k32(); if (pWakeConditionVariable) pWakeConditionVariable(cv); }
void ftlc_WakeAllConditionVariable(PCONDITION_VARIABLE cv) { w32_k32(); if (pWakeAllConditionVariable) pWakeAllConditionVariable(cv); }
DWORD ftlc_GetLastError(void) { w32_k32(); return pGetLastError ? pGetLastError() : 0; }
void ftlc_SetLastError(DWORD err) { w32_k32(); if (pSetLastError) pSetLastError(err); }
BOOL ftlc_CloseHandle(HANDLE h) { w32_k32(); return pCloseHandle ? pCloseHandle(h) : 0; }
HANDLE ftlc_GetStdHandle(DWORD n) { w32_k32(); return pGetStdHandle ? pGetStdHandle(n) : 0; }
DWORD ftlc_GetFileType(HANDLE h) { w32_k32(); return pGetFileType ? pGetFileType(h) : 0; }
BOOL ftlc_ReadFile(HANDLE h, LPVOID b, DWORD n, LPDWORD r, LPOVERLAPPED ov) { w32_k32(); return pReadFile ? pReadFile(h, b, n, r, ov) : 0; }
BOOL ftlc_WriteFile(HANDLE h, LPCVOID b, DWORD n, LPDWORD w, LPOVERLAPPED ov) { w32_k32(); return pWriteFile ? pWriteFile(h, b, n, w, ov) : 0; }
BOOL ftlc_GetOverlappedResult(HANDLE h, LPOVERLAPPED ov, LPDWORD x, BOOL wt) { w32_k32(); return pGetOverlappedResult ? pGetOverlappedResult(h, ov, x, wt) : 0; }
BOOL ftlc_CancelIoEx(HANDLE h, LPOVERLAPPED ov) { w32_k32(); return pCancelIoEx ? pCancelIoEx(h, ov) : 0; }
BOOL ftlc_DeviceIoControl(HANDLE h, DWORD c, LPVOID ib, DWORD is, LPVOID ob, DWORD os, LPDWORD r, LPOVERLAPPED ov) { w32_k32(); return pDeviceIoControl ? pDeviceIoControl(h, c, ib, is, ob, os, r, ov) : 0; }
HANDLE ftlc_CreateEventA(LPSECURITY_ATTRIBUTES sa, BOOL m, BOOL i, LPCSTR n) { w32_k32(); return pCreateEventA ? pCreateEventA(sa, m, i, n) : 0; }
HANDLE ftlc_CreateEventW(LPSECURITY_ATTRIBUTES sa, BOOL m, BOOL i, LPCWSTR n) {
    w32_k32();
    uint16_t *u = w32_to_u16_alloc(n);
    HANDLE h = pCreateEventW ? pCreateEventW(sa, m, i, u) : 0;
    w32_free_u16(n, u);
    return h;
}
BOOL ftlc_SetEvent(HANDLE h) { w32_k32(); return pSetEvent ? pSetEvent(h) : 0; }
BOOL ftlc_ResetEvent(HANDLE h) { w32_k32(); return pResetEvent ? pResetEvent(h) : 0; }
DWORD ftlc_WaitForSingleObject(HANDLE h, DWORD ms) { w32_k32(); return pWaitForSingleObject ? pWaitForSingleObject(h, ms) : 0; }
DWORD ftlc_WaitForMultipleObjects(DWORD n, const HANDLE *hs, BOOL all, DWORD ms) { w32_k32(); return pWaitForMultipleObjects ? pWaitForMultipleObjects(n, hs, all, ms) : 0; }
HANDLE ftlc_CreateThread(LPSECURITY_ATTRIBUTES sa, SIZE_T st, LPTHREAD_START_ROUTINE fn, LPVOID arg, DWORD fl, LPDWORD tid) {
    w32_k32();
    void *cb = fn ? (void *)__builtin_ftl_callback(fn) : 0;
    return pCreateThread ? pCreateThread(sa, st, cb, arg, fl, tid) : 0;
}
DWORD ftlc_GetCurrentThreadId(void) { w32_k32(); return pGetCurrentThreadId ? pGetCurrentThreadId() : 0; }
void ftlc_Sleep(DWORD ms) { w32_k32(); if (pSleep) pSleep(ms); }
BOOL ftlc_SwitchToThread(void) { w32_k32(); return pSwitchToThread ? pSwitchToThread() : 0; }
void ftlc_ExitProcess(UINT code) { w32_k32(); if (pExitProcess) pExitProcess(code); }
DWORD ftlc_GetTickCount(void) { w32_k32(); return pGetTickCount ? pGetTickCount() : 0; }
ULONGLONG ftlc_GetTickCount64(void) { w32_k32(); return pGetTickCount64 ? pGetTickCount64() : 0; }
BOOL ftlc_QueryPerformanceCounter(LARGE_INTEGER *o) { w32_k32(); return pQueryPerformanceCounter ? pQueryPerformanceCounter(o) : 0; }
BOOL ftlc_QueryPerformanceFrequency(LARGE_INTEGER *o) { w32_k32(); return pQueryPerformanceFrequency ? pQueryPerformanceFrequency(o) : 0; }
void ftlc_GetSystemInfo(LPSYSTEM_INFO o) { w32_k32(); if (pGetSystemInfo) pGetSystemInfo(o); }
LPVOID ftlc_VirtualAlloc(LPVOID a, SIZE_T s, DWORD t, DWORD p) { w32_k32(); return pVirtualAlloc ? pVirtualAlloc(a, s, t, p) : 0; }
BOOL ftlc_VirtualFree(LPVOID a, SIZE_T s, DWORD t) { w32_k32(); return pVirtualFree ? pVirtualFree(a, s, t) : 0; }
BOOL ftlc_VirtualProtect(LPVOID a, SIZE_T s, DWORD p, LPDWORD op) { w32_k32(); return pVirtualProtect ? pVirtualProtect(a, s, p, op) : 0; }
HANDLE ftlc_CreateFileA(LPCSTR n, DWORD a, DWORD sh, LPSECURITY_ATTRIBUTES sa, DWORD d, DWORD fl, HANDLE t) { w32_k32(); return pCreateFileA ? pCreateFileA(n, a, sh, sa, d, fl, t) : INVALID_HANDLE_VALUE; }
DWORD ftlc_GetFileAttributesA(LPCSTR n) { w32_k32(); return pGetFileAttributesA ? pGetFileAttributesA(n) : INVALID_FILE_ATTRIBUTES; }
HANDLE ftlc_FindFirstFileA(LPCSTR n, LPWIN32_FIND_DATAA fd) { w32_k32(); return pFindFirstFileA ? pFindFirstFileA(n, fd) : INVALID_HANDLE_VALUE; }
BOOL ftlc_FindNextFileA(HANDLE h, LPWIN32_FIND_DATAA fd) { w32_k32(); return pFindNextFileA ? pFindNextFileA(h, fd) : 0; }
BOOL ftlc_FindClose(HANDLE h) { w32_k32(); return pFindClose ? pFindClose(h) : 0; }
HANDLE ftlc_CreateFileMappingW(HANDLE hf, LPSECURITY_ATTRIBUTES sa, DWORD pr, DWORD hi, DWORD lo, LPCWSTR n) {
    w32_k32();
    uint16_t *u = w32_to_u16_alloc(n);
    HANDLE h = pCreateFileMappingW ? pCreateFileMappingW(hf, sa, pr, hi, lo, u) : 0;
    w32_free_u16(n, u);
    return h;
}
LPVOID ftlc_MapViewOfFile(HANDLE hm, DWORD a, DWORD hi, DWORD lo, SIZE_T b) { w32_k32(); return pMapViewOfFile ? pMapViewOfFile(hm, a, hi, lo, b) : 0; }
BOOL ftlc_UnmapViewOfFile(LPCVOID a) { w32_k32(); return pUnmapViewOfFile ? pUnmapViewOfFile(a) : 0; }
BOOL ftlc_CreatePipe(HANDLE *r, HANDLE *w, LPSECURITY_ATTRIBUTES sa, DWORD sz) { w32_k32(); return pCreatePipe ? pCreatePipe(r, w, sa, sz) : 0; }
HANDLE ftlc_CreateNamedPipeA(LPCSTR n, DWORD om, DWORD pm, DWORD mi, DWORD ob, DWORD ib, DWORD to, LPSECURITY_ATTRIBUTES sa) { w32_k32(); return pCreateNamedPipeA ? pCreateNamedPipeA(n, om, pm, mi, ob, ib, to, sa) : INVALID_HANDLE_VALUE; }
BOOL ftlc_ConnectNamedPipe(HANDLE h, LPOVERLAPPED ov) { w32_k32(); return pConnectNamedPipe ? pConnectNamedPipe(h, ov) : 0; }
BOOL ftlc_PeekNamedPipe(HANDLE h, LPVOID b, DWORD sz, LPDWORD r, LPDWORD av, LPDWORD l) { w32_k32(); return pPeekNamedPipe ? pPeekNamedPipe(h, b, sz, r, av, l) : 0; }
BOOL ftlc_SetNamedPipeHandleState(HANDLE h, LPDWORD m, LPDWORD mc, LPDWORD ct) { w32_k32(); return pSetNamedPipeHandleState ? pSetNamedPipeHandleState(h, m, mc, ct) : 0; }
BOOL ftlc_SetHandleInformation(HANDLE h, DWORD m, DWORD f) { w32_k32(); return pSetHandleInformation ? pSetHandleInformation(h, m, f) : 0; }
BOOL ftlc_CreateProcessA(LPCSTR app, LPSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD fl, LPVOID env, LPCSTR dir, LPSTARTUPINFOA si, LPPROCESS_INFORMATION pi) {
    w32_k32();
    return pCreateProcessA ? pCreateProcessA(app, cmd, pa, ta, inh, fl, env, dir, si, pi) : 0;
}
BOOL ftlc_GetExitCodeProcess(HANDLE h, LPDWORD c) { w32_k32(); return pGetExitCodeProcess ? pGetExitCodeProcess(h, c) : 0; }
BOOL ftlc_TerminateProcess(HANDLE h, UINT c) { w32_k32(); return pTerminateProcess ? pTerminateProcess(h, c) : 0; }
DWORD ftlc_GetModuleFileNameA(HMODULE h, LPSTR b, DWORD sz) { w32_k32(); return pGetModuleFileNameA ? pGetModuleFileNameA(h, b, sz) : 0; }
HMODULE ftlc_GetModuleHandleW(LPCWSTR n) {
    w32_k32();
    uint16_t *u = w32_to_u16_alloc(n);
    HMODULE h = pGetModuleHandleW ? pGetModuleHandleW(u) : 0;
    w32_free_u16(n, u);
    return h;
}
HMODULE ftlc_LoadLibraryA(LPCSTR n) { w32_k32(); return pLoadLibraryA ? pLoadLibraryA(n) : 0; }
PVOID ftlc_AddVectoredExceptionHandler(ULONG first, PVECTORED_EXCEPTION_HANDLER h) {
    w32_k32();
    void *cb = h ? (void *)__builtin_ftl_callback(h) : 0;
    return pAddVectoredExceptionHandler ? pAddVectoredExceptionHandler(first, cb) : 0;
}

// ---------------------------------------------------------------------------
// 4. User32 / Gdi32 / Imm32 / BCrypt wrappers
// ---------------------------------------------------------------------------
ATOM ftlc_RegisterClassW(const WNDCLASSW *wc) {
    w32_ui();
    REAL_WNDCLASSW r;
    r.style = wc->style;
    r.lpfnWndProc = wc->lpfnWndProc ? (void *)__builtin_ftl_callback(wc->lpfnWndProc) : 0;
    r.cbClsExtra = wc->cbClsExtra;
    r.cbWndExtra = wc->cbWndExtra;
    r.hInstance = wc->hInstance;
    r.hIcon = wc->hIcon;
    r.hCursor = wc->hCursor;
    r.hbrBackground = wc->hbrBackground;
    uint16_t *menu = w32_to_u16_alloc(wc->lpszMenuName);
    uint16_t *cls  = w32_to_u16_alloc(wc->lpszClassName);
    r.lpszMenuName = menu;
    r.lpszClassName = cls;
    ATOM a = pRegisterClassW ? pRegisterClassW(&r) : 0;
    w32_free_u16(wc->lpszMenuName, menu);
    w32_free_u16(wc->lpszClassName, cls);
    return a;
}

HWND ftlc_CreateWindowExW(DWORD ex, LPCWSTR cls, LPCWSTR title, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu, HINSTANCE inst, LPVOID param) {
    w32_ui();
    uint16_t *ucls = w32_to_u16_alloc(cls);
    uint16_t *utit = w32_to_u16_alloc(title);
    HWND hw = pCreateWindowExW ? pCreateWindowExW(ex, ucls, utit, style, x, y, w, h, parent, menu, inst, param) : 0;
    w32_free_u16(cls, ucls);
    w32_free_u16(title, utit);
    return hw;
}

BOOL ftlc_DestroyWindow(HWND hw) { w32_ui(); return pDestroyWindow ? pDestroyWindow(hw) : 0; }
BOOL ftlc_ShowWindow(HWND hw, int cmd) { w32_ui(); return pShowWindow ? pShowWindow(hw, cmd) : 0; }
BOOL ftlc_UpdateWindow(HWND hw) { w32_ui(); return pUpdateWindow ? pUpdateWindow(hw) : 0; }
BOOL ftlc_IsWindow(HWND hw) { w32_ui(); return pIsWindow ? pIsWindow(hw) : 0; }
BOOL ftlc_IsWindowVisible(HWND hw) { w32_ui(); return pIsWindowVisible ? pIsWindowVisible(hw) : 0; }
BOOL ftlc_SetWindowTextW(HWND hw, LPCWSTR t) {
    w32_ui();
    uint16_t *ut = w32_to_u16_alloc(t);
    BOOL r = pSetWindowTextW ? pSetWindowTextW(hw, ut) : 0;
    w32_free_u16(t, ut);
    return r;
}
// GetWindowTextW returns UTF-16; the caller's buffer holds FTLC's 4-byte
// wchar_t, so decode surrogate pairs into code points. Returns the number of
// wchar_t written, not counting the terminating NUL.
int ftlc_GetWindowTextW(HWND hw, LPWSTR buf, int max) {
    w32_ui();
    if (!buf || max <= 0 || !pGetWindowTextW) return 0;
    uint16_t *tmp = (uint16_t *)malloc((size_t)max * sizeof(uint16_t));
    if (!tmp) { buf[0] = 0; return 0; }
    tmp[0] = 0;
    int n = pGetWindowTextW(hw, tmp, max);
    if (n < 0) n = 0;
    if (n > max - 1) n = max - 1;
    int j = 0;
    for (int i = 0; i < n; i++) {
        uint32_t c = tmp[i];
        if (c >= 0xD800u && c <= 0xDBFFu && i + 1 < n) {
            uint32_t lo = tmp[i + 1];
            if (lo >= 0xDC00u && lo <= 0xDFFFu) {
                c = 0x10000u + (((c - 0xD800u) << 10) | (lo - 0xDC00u));
                i++;
            }
        }
        buf[j++] = (wchar_t)c;
    }
    buf[j] = 0;
    free(tmp);
    return j;
}
LRESULT ftlc_DefWindowProcW(HWND hw, UINT m, WPARAM w, LPARAM l) { w32_ui(); return pDefWindowProcW ? pDefWindowProcW(hw, m, w, l) : 0; }
LRESULT ftlc_SendMessageW(HWND hw, UINT m, WPARAM w, LPARAM l) { w32_ui(); return pSendMessageW ? pSendMessageW(hw, m, w, l) : 0; }
BOOL ftlc_PeekMessageW(LPMSG m, HWND hw, UINT mn, UINT mx, UINT rm) { w32_ui(); return pPeekMessageW ? pPeekMessageW(m, hw, mn, mx, rm) : 0; }
BOOL ftlc_TranslateMessage(const MSG *m) { w32_ui(); return pTranslateMessage ? pTranslateMessage(m) : 0; }
LRESULT ftlc_DispatchMessageW(const MSG *m) { w32_ui(); return pDispatchMessageW ? pDispatchMessageW(m) : 0; }
LONG ftlc_GetWindowLongW(HWND hw, int idx) { w32_ui(); return pGetWindowLongW ? pGetWindowLongW(hw, idx) : 0; }
LONG ftlc_SetWindowLongW(HWND hw, int idx, LONG v) { w32_ui(); return pSetWindowLongW ? pSetWindowLongW(hw, idx, v) : 0; }
LONG_PTR ftlc_GetWindowLongPtrW(HWND hw, int idx) { w32_ui(); return pGetWindowLongPtrW ? pGetWindowLongPtrW(hw, idx) : 0; }
LONG_PTR ftlc_SetWindowLongPtrW(HWND hw, int idx, LONG_PTR v) { w32_ui(); return pSetWindowLongPtrW ? pSetWindowLongPtrW(hw, idx, v) : 0; }
BOOL ftlc_GetClientRect(HWND hw, LPRECT r) { w32_ui(); return pGetClientRect ? pGetClientRect(hw, r) : 0; }
BOOL ftlc_AdjustWindowRect(LPRECT r, DWORD st, BOOL m) { w32_ui(); return pAdjustWindowRect ? pAdjustWindowRect(r, st, m) : 0; }
BOOL ftlc_ClientToScreen(HWND hw, LPPOINT p) { w32_ui(); return pClientToScreen ? pClientToScreen(hw, p) : 0; }
BOOL ftlc_ScreenToClient(HWND hw, LPPOINT p) { w32_ui(); return pScreenToClient ? pScreenToClient(hw, p) : 0; }
BOOL ftlc_SetWindowPos(HWND hw, HWND a, int x, int y, int cx, int cy, UINT fl) { w32_ui(); return pSetWindowPos ? pSetWindowPos(hw, a, x, y, cx, cy, fl) : 0; }
BOOL ftlc_GetWindowPlacement(HWND hw, WINDOWPLACEMENT *wp) { w32_ui(); return pGetWindowPlacement ? pGetWindowPlacement(hw, wp) : 0; }
BOOL ftlc_SetWindowPlacement(HWND hw, const WINDOWPLACEMENT *wp) { w32_ui(); return pSetWindowPlacement ? pSetWindowPlacement(hw, wp) : 0; }
HMONITOR ftlc_MonitorFromWindow(HWND hw, DWORD fl) { w32_ui(); return pMonitorFromWindow ? pMonitorFromWindow(hw, fl) : 0; }
BOOL ftlc_GetMonitorInfoW(HMONITOR m, LPMONITORINFO mi) { w32_ui(); return pGetMonitorInfoW ? pGetMonitorInfoW(m, mi) : 0; }
BOOL ftlc_EnumDisplaySettingsW(LPCWSTR dev, DWORD mode, DEVMODEW *dm) {
    w32_ui();
    uint16_t *ud = w32_to_u16_alloc(dev);
    BOOL r = pEnumDisplaySettingsW ? pEnumDisplaySettingsW(ud, mode, dm) : 0;
    w32_free_u16(dev, ud);
    return r;
}
BOOL ftlc_ClipCursor(const RECT *r) { w32_ui(); return pClipCursor ? pClipCursor(r) : 0; }
int ftlc_ShowCursor(BOOL s) { w32_ui(); return pShowCursor ? pShowCursor(s) : 0; }
BOOL ftlc_SetCursorPos(int x, int y) { w32_ui(); return pSetCursorPos ? pSetCursorPos(x, y) : 0; }
HCURSOR ftlc_LoadCursorW(HINSTANCE inst, LPCWSTR n) {
    w32_ui();
    uint16_t *un = w32_to_u16_alloc(n);
    HCURSOR c = pLoadCursorW ? pLoadCursorW(inst, un) : 0;
    w32_free_u16(n, un);
    return c;
}
BOOL ftlc_TrackMouseEvent(LPTRACKMOUSEEVENT t) { w32_ui(); return pTrackMouseEvent ? pTrackMouseEvent(t) : 0; }
HDC ftlc_BeginPaint(HWND hw, LPPAINTSTRUCT ps) { w32_ui(); return pBeginPaint ? pBeginPaint(hw, ps) : 0; }
BOOL ftlc_EndPaint(HWND hw, const PAINTSTRUCT *ps) { w32_ui(); return pEndPaint ? pEndPaint(hw, ps) : 0; }
HDC ftlc_GetDC(HWND hw) { w32_ui(); return pGetDC ? pGetDC(hw) : 0; }
int ftlc_ReleaseDC(HWND hw, HDC dc) { w32_ui(); return pReleaseDC ? pReleaseDC(hw, dc) : 0; }
int ftlc_FillRect(HDC dc, const RECT *r, HBRUSH br) { w32_ui(); return pFillRect ? pFillRect(dc, r, br) : 0; }
HGDIOBJ ftlc_GetStockObject(int i) { w32_ui(); return pGetStockObject ? pGetStockObject(i) : 0; }
int ftlc_StretchDIBits(HDC dc, int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, const void *bits, const BITMAPINFO *bmi, UINT u, DWORD rop) {
    w32_ui();
    return pStretchDIBits ? pStretchDIBits(dc, dx, dy, dw, dh, sx, sy, sw, sh, bits, bmi, u, rop) : 0;
}
BOOL ftlc_GetPointerInfo(UINT32 id, POINTER_INFO *info) { w32_ui(); return pGetPointerInfo ? pGetPointerInfo(id, info) : 0; }
BOOL ftlc_GetPointerTouchInfo(UINT32 id, POINTER_TOUCH_INFO *info) { w32_ui(); return pGetPointerTouchInfo ? pGetPointerTouchInfo(id, info) : 0; }
BOOL ftlc_GetPointerPenInfo(UINT32 id, POINTER_PEN_INFO *info) { w32_ui(); return pGetPointerPenInfo ? pGetPointerPenInfo(id, info) : 0; }
HIMC ftlc_ImmGetContext(HWND hw) { w32_ui(); return pImmGetContext ? pImmGetContext(hw) : 0; }
BOOL ftlc_ImmReleaseContext(HWND hw, HIMC hc) { w32_ui(); return pImmReleaseContext ? pImmReleaseContext(hw, hc) : 0; }
LONG ftlc_ImmGetCompositionStringW(HIMC hc, DWORD idx, LPVOID buf, DWORD len) {
    w32_ui();
    if (!pImmGetCompositionStringW) return 0;
    LONG u16_bytes = pImmGetCompositionStringW(hc, idx, 0, 0);
    if (u16_bytes <= 0) return u16_bytes;
    LONG w32_bytes = (u16_bytes / 2) * (LONG)sizeof(wchar_t);
    if (!buf || len == 0) return w32_bytes;
    uint16_t *tmp = (uint16_t *)malloc((size_t)u16_bytes);
    if (!tmp) return 0;
    LONG got = pImmGetCompositionStringW(hc, idx, tmp, (DWORD)u16_bytes);
    if (got <= 0) { free(tmp); return 0; }
    LONG chars = got / 2;
    LONG max_chars = (LONG)(len / sizeof(wchar_t));
    if (chars > max_chars) chars = max_chars;
    wchar_t *out = (wchar_t *)buf;
    for (LONG i = 0; i < chars; i++) out[i] = (wchar_t)tmp[i];
    free(tmp);
    return chars * (LONG)sizeof(wchar_t);
}
NTSTATUS ftlc_BCryptGenRandom(void *alg, PUCHAR buf, ULONG cb, ULONG fl) { w32_bcr(); return pBCryptGenRandom ? pBCryptGenRandom(alg, buf, cb, fl) : -1; }

// ---------------------------------------------------------------------------
// 5. Winsock2 wrappers
// ---------------------------------------------------------------------------
int ftlc_WSAStartup(uint16_t v, WSADATA *d) { w32_ws2(); return pWSAStartup ? pWSAStartup(v, d) : -1; }
int ftlc_WSAGetLastError(void) { w32_ws2(); return pWSAGetLastError ? pWSAGetLastError() : 0; }
void ftlc_WSASetLastError(int e) { w32_ws2(); if (pWSASetLastError) pWSASetLastError(e); }
SOCKET ftlc_WSASocketW(int af, int ty, int pr, void *pi, uint32_t g, uint32_t fl) { w32_ws2(); return pWSASocketW ? pWSASocketW(af, ty, pr, pi, g, fl) : INVALID_SOCKET; }
int ftlc_WSAPoll(WSAPOLLFD *fa, uint32_t fds, int to) { w32_ws2(); return pWSAPoll ? pWSAPoll(fa, fds, to) : SOCKET_ERROR; }
int ftlc_closesocket(SOCKET s) { w32_ws2(); return pclosesocket ? pclosesocket(s) : SOCKET_ERROR; }
int ftlc_ioctlsocket(SOCKET s, long cmd, unsigned long *argp) {
    w32_ws2();
    uint32_t v = argp ? (uint32_t)*argp : 0;
    int r = pioctlsocket ? pioctlsocket(s, (uint32_t)cmd, &v) : SOCKET_ERROR;
    if (argp) *argp = v;
    return r;
}
int ftlc_bind(SOCKET s, const struct sockaddr *n, int l) { w32_ws2(); return pbind ? pbind(s, n, l) : SOCKET_ERROR; }
int ftlc_listen(SOCKET s, int b) { w32_ws2(); return plisten ? plisten(s, b) : SOCKET_ERROR; }
SOCKET ftlc_accept(SOCKET s, struct sockaddr *a, int *l) { w32_ws2(); return paccept ? paccept(s, a, l) : INVALID_SOCKET; }
int ftlc_connect(SOCKET s, const struct sockaddr *n, int l) { w32_ws2(); return pconnect ? pconnect(s, n, l) : SOCKET_ERROR; }
int ftlc_send(SOCKET s, const char *b, int l, int f) { w32_ws2(); return psend ? psend(s, b, l, f) : SOCKET_ERROR; }
int ftlc_recv(SOCKET s, char *b, int l, int f) { w32_ws2(); return precv ? precv(s, b, l, f) : SOCKET_ERROR; }
int ftlc_sendto(SOCKET s, const char *b, int l, int f, const struct sockaddr *to, int tl) { w32_ws2(); return psendto ? psendto(s, b, l, f, to, tl) : SOCKET_ERROR; }
int ftlc_recvfrom(SOCKET s, char *b, int l, int f, struct sockaddr *fr, int *fl) { w32_ws2(); return precvfrom ? precvfrom(s, b, l, f, fr, fl) : SOCKET_ERROR; }
int getsockname(SOCKET s, struct sockaddr *n, int *l) { w32_ws2(); return pgetsockname ? pgetsockname(s, n, l) : SOCKET_ERROR; }
int ftlc_getpeername(SOCKET s, struct sockaddr *n, int *l) { w32_ws2(); return pgetpeername ? pgetpeername(s, n, l) : SOCKET_ERROR; }
int ftlc_setsockopt(SOCKET s, int lv, int on, const char *ov, int ol) { w32_ws2(); return psetsockopt ? psetsockopt(s, lv, on, ov, ol) : SOCKET_ERROR; }
int ftlc_getsockopt(SOCKET s, int lv, int on, char *ov, int *ol) { w32_ws2(); return pgetsockopt ? pgetsockopt(s, lv, on, ov, ol) : SOCKET_ERROR; }
int ftlc_shutdown(SOCKET s, int h) { w32_ws2(); return pshutdown ? pshutdown(s, h) : SOCKET_ERROR; }
int ftlc_getaddrinfo(const char *n, const char *s, const struct addrinfo *h, struct addrinfo **r) { w32_ws2(); return pgetaddrinfo ? pgetaddrinfo(n, s, h, r) : -1; }
void ftlc_freeaddrinfo(struct addrinfo *r) { w32_ws2(); if (pfreeaddrinfo) pfreeaddrinfo(r); }
const char *ftlc_inet_ntop(int af, const void *src, char *dst, size_t sz) { w32_ws2(); return pinet_ntop ? pinet_ntop(af, src, dst, sz) : 0; }
int ftlc_inet_pton(int af, const char *src, void *dst) { w32_ws2(); return pinet_pton ? pinet_pton(af, src, dst) : -1; }
uint32_t ftlc_htonl(uint32_t x) { return ((x & 0xFFu) << 24) | ((x & 0xFF00u) << 8) | ((x & 0xFF0000u) >> 8) | ((x >> 24) & 0xFFu); }
uint16_t ftlc_htons(uint16_t x) { return (uint16_t)(((x & 0xFFu) << 8) | ((x >> 8) & 0xFFu)); }
uint32_t ftlc_ntohl(uint32_t x) { return ftlc_htonl(x); }
uint16_t ftlc_ntohs(uint16_t x) { return ftlc_htons(x); }

// ---------------------------------------------------------------------------
// 6. UCRT errno / O_* flag translation and CRT wrappers
// ---------------------------------------------------------------------------
static int ftlc_errno_from_ucrt(int e) {
    switch (e) {
    case 36: return 35;   // EDEADLK
    case 38: return 36;   // ENAMETOOLONG
    case 39: return 37;   // ENOLCK
    case 40: return 38;   // ENOSYS
    case 41: return 39;   // ENOTEMPTY
    case 42: return 84;   // EILSEQ
    case 100: return 98;  // EADDRINUSE
    case 101: return 99;  // EADDRNOTAVAIL
    case 102: return 97;  // EAFNOSUPPORT
    case 103: return 114; // EALREADY
    case 105: return 125; // ECANCELED
    case 106: return 103; // ECONNABORTED
    case 107: return 111; // ECONNREFUSED
    case 108: return 104; // ECONNRESET
    case 110: return 113; // EHOSTUNREACH
    case 112: return 115; // EINPROGRESS
    case 113: return 106; // EISCONN
    case 114: return 40;  // ELOOP
    case 116: return 100; // ENETDOWN
    case 117: return 102; // ENETRESET
    case 118: return 101; // ENETUNREACH
    case 119: return 105; // ENOBUFS
    case 126: return 107; // ENOTCONN
    case 128: return 88;  // ENOTSOCK
    case 129: return 95;  // ENOTSUP
    case 130: return 95;  // EOPNOTSUPP
    case 132: return 75;  // EOVERFLOW
    case 134: return 71;  // EPROTO
    case 138: return 110; // ETIMEDOUT
    case 139: return 26;  // ETXTBSY
    case 140: return 11;  // EWOULDBLOCK
    default: return e;
    }
}
static void ftlc_sync_errno(void) {
    if (p_errno) errno = ftlc_errno_from_ucrt(*p_errno());
}
// FTLC's <fcntl.h> is the Linux one (O_CREAT 0100, O_EXCL 0200, O_APPEND
// 02000, O_NONBLOCK 04000); the UCRT _open wants its own values.
static int ftlc_ucrt_oflags(int f) {
    int o = f & 0x3;                       // O_RDONLY / O_WRONLY / O_RDWR
    o |= f & (0x8000 | 0x4000);            // _O_BINARY, _O_TEXT
    if (f & 0x0040) o |= 0x0100;           // O_CREAT
    if (f & 0x0080) o |= 0x0400;           // O_EXCL
    if (f & 0x0200) o |= 0x0200;           // O_TRUNC
    if (f & 0x0400) o |= 0x0008;           // O_APPEND
    return o;
}

char *ftlc_strdup(const char *s) {
    if (!s) return 0;
    size_t n = strlen(s) + 1;
    char *p = (char *)malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}
int64_t ftlc_atoi64(const char *s) {
    if (!s) return 0;
    return (int64_t)strtoll(s, 0, 10);
}
int ftlc_fileno(FILE *stream) {
    if (stream == stdin) return 0;
    if (stream == stdout) return 1;
    if (stream == stderr) return 2;
    return -1;
}
int ftlc_open(const char *path, int oflag, ...) {
    w32_crt();
    int pmode = 0;
    // Linux O_CREAT is 0100; _O_CREAT is accepted too for callers using MSVC names.
    if (oflag & (0x0040 | _O_CREAT)) {
        va_list ap; va_start(ap, oflag); pmode = va_arg(ap, int); va_end(ap);
    }
    int fd = p_open ? p_open(path, ftlc_ucrt_oflags(oflag), pmode) : -1;
    if (fd < 0) ftlc_sync_errno();
    return fd;
}
int ftlc_close(int fd) { w32_crt(); int r = p_close ? p_close(fd) : -1; if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_read(int fd, void *buf, unsigned int c) { w32_crt(); int r = p_read ? p_read(fd, buf, c) : -1; if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_write(int fd, const void *buf, unsigned int c) { w32_crt(); int r = p_write ? p_write(fd, buf, c) : -1; if (r < 0) ftlc_sync_errno(); return r; }
int64_t ftlc_lseeki64(int fd, int64_t off, int orig) { w32_crt(); int64_t r = p_lseeki64 ? p_lseeki64(fd, off, orig) : -1; if (r < 0) ftlc_sync_errno(); return r; }
int64_t ftlc_telli64(int fd) { w32_crt(); int64_t r = p_telli64 ? p_telli64(fd) : -1; if (r < 0) ftlc_sync_errno(); return r; }
intptr_t ftlc_get_osfhandle(int fd) { w32_crt(); return p_get_osfhandle ? p_get_osfhandle(fd) : -1; }
int ftlc_open_osfhandle(intptr_t h, int fl) { w32_crt(); return p_open_osfhandle ? p_open_osfhandle(h, fl) : -1; }
int ftlc_pipe(int *pfds, unsigned int psz, int tm) { w32_crt(); int r = p_pipe ? p_pipe(pfds, psz, tm) : -1; if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_dup(int fd) { w32_crt(); int r = p_dup ? p_dup(fd) : -1; if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_dup2(int f1, int f2) { w32_crt(); int r = p_dup2 ? p_dup2(f1, f2) : -1; if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_isatty(int fd) { w32_crt(); return p_isatty ? p_isatty(fd) : 0; }
int ftlc_setmode(int fd, int m) { w32_crt(); int r = p_setmode ? p_setmode(fd, m) : -1; if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_setmaxstdio(int m) { w32_crt(); return p_setmaxstdio ? p_setmaxstdio(m) : -1; }
int ftlc_access(const char *p, int m) { w32_crt(); int r = p_access ? p_access(p, m) : -1; if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_unlink(const char *p) { w32_crt(); int r = p_unlink ? p_unlink(p) : -1; if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_putenv_s(const char *n, const char *v) { w32_crt(); return p_putenv_s ? p_putenv_s(n, v) : -1; }
int ftlc_mkdir(const char *p) { w32_crt(); int r = p_mkdir ? p_mkdir(p) : -1; if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_chdir(const char *p) { w32_crt(); int r = p_chdir ? p_chdir(p) : -1; if (r < 0) ftlc_sync_errno(); return r; }
char *ftlc_getcwd(char *b, int m) { w32_crt(); return p_getcwd ? p_getcwd(b, m) : 0; }
int ftlc_getpid(void) { w32_crt(); return p_getpid ? p_getpid() : 0; }
int _fstat64(int fd, struct _stat64 *st) { w32_crt(); int r = p_fstat64 ? p_fstat64(fd, st) : -1; if (r < 0) ftlc_sync_errno(); return r; }
int _stat64(const char *p, struct _stat64 *st) { w32_crt(); int r = p_stat64 ? p_stat64(p, st) : -1; if (r < 0) ftlc_sync_errno(); return r; }
