// ftlc_win32.c: Dynamic Win32 / Winsock2 / BCrypt / UCRT ABI bridge for FTLC 0.5.4 (x64 Windows).
//
// FTLC on Windows x64 compiles C with System V AMD64 ABI (rdi/rsi/rdx/rcx/r8/r9),
// 8-byte long, 4-byte UTF-32 wchar_t, and indirect-call indices for C function pointers.
// This bridge:
//   1. Locates kernel32.dll via PEB->Ldr->InLoadOrderModuleList and resolves LoadLibraryA / GetProcAddress.
//   2. Loads user32, gdi32, ws2_32, bcrypt, imm32, ucrtbase (or msvcrt) dynamically.
//   3. Translates SysV -> MS x64 calls via a 14-arg inline-asm trampoline (16-byte stack aligned + 32-byte shadow space).
//   4. Translates MS x64 -> SysV callbacks (WNDPROC, LPTHREAD_START_ROUTINE, PVECTORED_EXCEPTION_HANDLER)
//      via VirtualAlloc RWX thunks that preserve rdi, rsi, and xmm6..xmm15.
//   5. Translates UTF-32 wchar_t <-> UTF-16 at W-variant Win32 boundaries.

#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "winsock2.h"
#include "ws2tcpip.h"
#include "windows.h"
#include "bcrypt.h"
#include "direct.h"
#include "io.h"
#include "process.h"
#include "sys/stat.h"

// ---------------------------------------------------------------------------
// 1. PEB walker & PE export parser (kernel32 bootstrap)
// ---------------------------------------------------------------------------
typedef struct { uint16_t Length; uint16_t MaximumLength; uint16_t *Buffer; } FTLC_UNICODE_STRING;
typedef struct FTLC_LIST_ENTRY { struct FTLC_LIST_ENTRY *Flink; struct FTLC_LIST_ENTRY *Blink; } FTLC_LIST_ENTRY;
typedef struct {
    FTLC_LIST_ENTRY InLoadOrderLinks;
    FTLC_LIST_ENTRY InMemoryOrderLinks;
    FTLC_LIST_ENTRY InInitializationOrderLinks;
    void *DllBase;
    void *EntryPoint;
    uint32_t SizeOfImage;
    FTLC_UNICODE_STRING FullDllName;
    FTLC_UNICODE_STRING BaseDllName;
} FTLC_LDR_ENTRY;

static int eq_ascii_u16_ci(const char *a, const uint16_t *w, uint16_t bytes) {
    size_t n = strlen(a);
    if (bytes != n * 2) return 0;
    for (size_t i = 0; i < n; i++) {
        uint16_t c = w[i];
        if (c >= 'A' && c <= 'Z') c += 32;
        char ca = a[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (c != (uint16_t)(unsigned char)ca) return 0;
    }
    return 1;
}

static void *find_module_base(const char *name) {
    uint8_t *peb = 0;
    __asm__ volatile("movq %%gs:0x60, %0" : "=r"(peb));
    if (!peb) return 0;
    uint8_t *ldr = *(uint8_t **)(peb + 0x18);
    FTLC_LIST_ENTRY *head = (FTLC_LIST_ENTRY *)(ldr + 0x10);
    for (FTLC_LIST_ENTRY *cur = head->Flink; cur && cur != head; cur = cur->Flink) {
        FTLC_LDR_ENTRY *ent = (FTLC_LDR_ENTRY *)cur;
        if (ent->BaseDllName.Buffer && eq_ascii_u16_ci(name, ent->BaseDllName.Buffer, ent->BaseDllName.Length)) {
            return ent->DllBase;
        }
    }
    return 0;
}

static void *find_export_raw(void *base, const char *name) {
    uint8_t *b = (uint8_t *)base;
    uint32_t e_lfanew = *(uint32_t *)(b + 0x3c);
    uint8_t *nt = b + e_lfanew;
    uint32_t exp_rva = *(uint32_t *)(nt + 0x88);
    if (!exp_rva) return 0;
    uint8_t *exp = b + exp_rva;
    uint32_t num_names = *(uint32_t *)(exp + 0x18);
    uint32_t *funcs = (uint32_t *)(b + *(uint32_t *)(exp + 0x1c));
    uint32_t *names = (uint32_t *)(b + *(uint32_t *)(exp + 0x20));
    uint16_t *ords  = (uint16_t *)(b + *(uint32_t *)(exp + 0x24));
    for (uint32_t i = 0; i < num_names; i++) {
        const char *en = (const char *)(b + names[i]);
        if (strcmp(en, name) == 0) {
            return b + funcs[ords[i]];
        }
    }
    return 0;
}

// ---------------------------------------------------------------------------
// 2. SysV -> MS x64 trampoline (up to 14 integer/pointer arguments)
// ---------------------------------------------------------------------------
static uint64_t win64_call(void *fn, const uint64_t *a) {
    if (!fn) return 0;
    uint64_t ret;
    __asm__ volatile(
        "pushq %%rbp\n\t"
        "movq %%rsp, %%rbp\n\t"
        "subq $0x78, %%rsp\n\t"
        "andq $-16, %%rsp\n\t"
        "movq 32(%%rsi), %%rax\n\t"  "movq %%rax, 0x20(%%rsp)\n\t"
        "movq 40(%%rsi), %%rax\n\t"  "movq %%rax, 0x28(%%rsp)\n\t"
        "movq 48(%%rsi), %%rax\n\t"  "movq %%rax, 0x30(%%rsp)\n\t"
        "movq 56(%%rsi), %%rax\n\t"  "movq %%rax, 0x38(%%rsp)\n\t"
        "movq 64(%%rsi), %%rax\n\t"  "movq %%rax, 0x40(%%rsp)\n\t"
        "movq 72(%%rsi), %%rax\n\t"  "movq %%rax, 0x48(%%rsp)\n\t"
        "movq 80(%%rsi), %%rax\n\t"  "movq %%rax, 0x50(%%rsp)\n\t"
        "movq 88(%%rsi), %%rax\n\t"  "movq %%rax, 0x58(%%rsp)\n\t"
        "movq 96(%%rsi), %%rax\n\t"  "movq %%rax, 0x60(%%rsp)\n\t"
        "movq 104(%%rsi), %%rax\n\t" "movq %%rax, 0x68(%%rsp)\n\t"
        "movq 0(%%rsi), %%rcx\n\t"
        "movq 8(%%rsi), %%rdx\n\t"
        "movq 16(%%rsi), %%r8\n\t"
        "movq 24(%%rsi), %%r9\n\t"
        "callq *%%rdi\n\t"
        "movq %%rbp, %%rsp\n\t"
        "popq %%rbp\n\t"
        : "=a"(ret)
        : "D"(fn), "S"(a)
        : "rcx", "rdx", "r8", "r9", "r10", "r11", "memory", "cc"
    );
    return ret;
}
static inline uint64_t wc0(void *f) { uint64_t a[14]={0}; return win64_call(f,a); }
static inline uint64_t wc1(void *f, uint64_t a0) { uint64_t a[14]={a0}; return win64_call(f,a); }
static inline uint64_t wc2(void *f, uint64_t a0, uint64_t a1) { uint64_t a[14]={a0,a1}; return win64_call(f,a); }
static inline uint64_t wc3(void *f, uint64_t a0, uint64_t a1, uint64_t a2) { uint64_t a[14]={a0,a1,a2}; return win64_call(f,a); }
static inline uint64_t wc4(void *f, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3) { uint64_t a[14]={a0,a1,a2,a3}; return win64_call(f,a); }
static inline uint64_t wc5(void *f, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4) { uint64_t a[14]={a0,a1,a2,a3,a4}; return win64_call(f,a); }
static inline uint64_t wc6(void *f, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5) { uint64_t a[14]={a0,a1,a2,a3,a4,a5}; return win64_call(f,a); }
static inline uint64_t wc7(void *f, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6) { uint64_t a[14]={a0,a1,a2,a3,a4,a5,a6}; return win64_call(f,a); }
static inline uint64_t wc8(void *f, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, uint64_t a7) { uint64_t a[14]={a0,a1,a2,a3,a4,a5,a6,a7}; return win64_call(f,a); }
static inline uint64_t wc10(void *f, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, uint64_t a7, uint64_t a8, uint64_t a9) { uint64_t a[14]={a0,a1,a2,a3,a4,a5,a6,a7,a8,a9}; return win64_call(f,a); }
static inline uint64_t wc12(void *f, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, uint64_t a7, uint64_t a8, uint64_t a9, uint64_t a10, uint64_t a11) { uint64_t a[14]={a0,a1,a2,a3,a4,a5,a6,a7,a8,a9,a10,a11}; return win64_call(f,a); }
static inline uint64_t wc13(void *f, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, uint64_t a7, uint64_t a8, uint64_t a9, uint64_t a10, uint64_t a11, uint64_t a12) { uint64_t a[14]={a0,a1,a2,a3,a4,a5,a6,a7,a8,a9,a10,a11,a12}; return win64_call(f,a); }

// ---------------------------------------------------------------------------
// 3. Resolved Win32 / Winsock / BCrypt / UCRT function pointer table
// ---------------------------------------------------------------------------
static volatile int g_inited = 0;
static void *h_k32, *h_u32, *h_g32, *h_ws2, *h_bcr, *h_imm, *h_crt;
static void *p_errno;
static void *pLoadLibraryA, *pGetProcAddress;

static void *pInitializeCriticalSection, *pDeleteCriticalSection, *pEnterCriticalSection, *pLeaveCriticalSection;
static void *pAcquireSRWLockExclusive, *pReleaseSRWLockExclusive;
static void *pSleepConditionVariableSRW, *pWakeConditionVariable, *pWakeAllConditionVariable;
static void *pGetLastError, *pSetLastError, *pCloseHandle, *pGetStdHandle, *pGetFileType;
static void *pReadFile, *pWriteFile, *pGetOverlappedResult, *pCancelIoEx, *pDeviceIoControl;
static void *pCreateEventA, *pCreateEventW, *pSetEvent, *pResetEvent;
static void *pWaitForSingleObject, *pWaitForMultipleObjects;
static void *pCreateThread, *pGetCurrentThreadId, *pSleep, *pSwitchToThread, *pExitProcess;
static void *pGetTickCount, *pGetTickCount64, *pQueryPerformanceCounter, *pQueryPerformanceFrequency, *pGetSystemInfo;
static void *pVirtualAlloc, *pVirtualFree, *pVirtualProtect;
static void *pCreateFileA, *pGetFileAttributesA, *pFindFirstFileA, *pFindNextFileA, *pFindClose;
static void *pCreateFileMappingW, *pMapViewOfFile, *pUnmapViewOfFile;
static void *pCreatePipe, *pCreateNamedPipeA, *pConnectNamedPipe, *pPeekNamedPipe, *pSetNamedPipeHandleState, *pSetHandleInformation;
static void *pCreateProcessA, *pTerminateProcess, *pGetExitCodeProcess, *pGetModuleFileNameA, *pGetModuleHandleW, *pGetModuleHandleA;
static void *pAddVectoredExceptionHandler;

static void *pRegisterClassW, *pCreateWindowExW, *pDestroyWindow, *pShowWindow, *pUpdateWindow;
static void *pIsWindow, *pIsWindowVisible, *pSetWindowTextW, *pGetWindowTextW, *pDefWindowProcW, *pSendMessageW;
static void *pPeekMessageW, *pTranslateMessage, *pDispatchMessageW;
static void *pGetWindowLongW, *pSetWindowLongW, *pGetWindowLongPtrW, *pSetWindowLongPtrW;
static void *pGetClientRect, *pAdjustWindowRect, *pClientToScreen, *pScreenToClient;
static void *pSetWindowPos, *pGetWindowPlacement, *pSetWindowPlacement;
static void *pMonitorFromWindow, *pGetMonitorInfoW, *pEnumDisplaySettingsW;
static void *pClipCursor, *pShowCursor, *pSetCursorPos, *pLoadCursorW, *pTrackMouseEvent;
static void *pBeginPaint, *pEndPaint, *pGetDC, *pReleaseDC, *pFillRect;
static void *pGetPointerInfo, *pGetPointerTouchInfo, *pGetPointerPenInfo;
static void *pSetProcessDpiAwarenessContext, *pSetProcessDPIAware;

static void *pGetStockObject, *pStretchDIBits;
static void *pImmGetContext, *pImmReleaseContext, *pImmGetCompositionStringW;
static void *pBCryptGenRandom;

static void *pWSAStartup, *pWSAGetLastError, *pWSASetLastError, *pWSASocketW, *pWSAPoll;
static void *pclosesocket, *pioctlsocket, *pbind, *plisten, *paccept, *pconnect;
static void *psend, *precv, *psendto, *precvfrom, *pgetsockname, *pgetpeername;
static void *psetsockopt, *pgetsockopt, *pshutdown;
static void *pgetaddrinfo, *pfreeaddrinfo, *pinet_ntop, *pinet_pton;

static void *p_open, *p_close, *p_read, *p_write, *p_lseeki64, *p_telli64;
static void *p_get_osfhandle, *p_open_osfhandle, *p_pipe, *p_dup, *p_dup2;
static void *p_isatty, *p_setmode, *p_setmaxstdio, *p_access, *p_unlink, *p_putenv_s;
static void *p_mkdir, *p_chdir, *p_getcwd, *p_getpid, *p_fstat64, *p_stat64;

static void *gpa(void *mod, const char *name) {
    if (!mod || !pGetProcAddress) return 0;
    return (void *)wc2(pGetProcAddress, (uint64_t)mod, (uint64_t)name);
}

static void *lla(const char *name) {
    if (!pLoadLibraryA) return 0;
    return (void *)wc1(pLoadLibraryA, (uint64_t)name);
}

static void w32_init(void) {
    if (g_inited) return;
    h_k32 = find_module_base("kernel32.dll");
    pLoadLibraryA = find_export_raw(h_k32, "LoadLibraryA");
    pGetProcAddress = find_export_raw(h_k32, "GetProcAddress");

    h_u32 = lla("user32.dll");
    h_g32 = lla("gdi32.dll");
    h_ws2 = lla("ws2_32.dll");
    h_bcr = lla("bcrypt.dll");
    h_imm = lla("imm32.dll");
    h_crt = lla("ucrtbase.dll");
    if (!h_crt) h_crt = lla("msvcrt.dll");

    #define RK(n) p##n = gpa(h_k32, #n)
    RK(InitializeCriticalSection); RK(DeleteCriticalSection); RK(EnterCriticalSection); RK(LeaveCriticalSection);
    RK(AcquireSRWLockExclusive); RK(ReleaseSRWLockExclusive);
    RK(SleepConditionVariableSRW); RK(WakeConditionVariable); RK(WakeAllConditionVariable);
    RK(GetLastError); RK(SetLastError); RK(CloseHandle); RK(GetStdHandle); RK(GetFileType);
    RK(ReadFile); RK(WriteFile); RK(GetOverlappedResult); RK(CancelIoEx); RK(DeviceIoControl);
    RK(CreateEventA); RK(CreateEventW); RK(SetEvent); RK(ResetEvent);
    RK(WaitForSingleObject); RK(WaitForMultipleObjects);
    RK(CreateThread); RK(GetCurrentThreadId); RK(Sleep); RK(SwitchToThread); RK(ExitProcess);
    RK(GetTickCount); RK(GetTickCount64); RK(QueryPerformanceCounter); RK(QueryPerformanceFrequency); RK(GetSystemInfo);
    RK(VirtualAlloc); RK(VirtualFree); RK(VirtualProtect);
    RK(CreateFileA); RK(GetFileAttributesA); RK(FindFirstFileA); RK(FindNextFileA); RK(FindClose);
    RK(CreateFileMappingW); RK(MapViewOfFile); RK(UnmapViewOfFile);
    RK(CreatePipe); RK(CreateNamedPipeA); RK(ConnectNamedPipe); RK(PeekNamedPipe); RK(SetNamedPipeHandleState); RK(SetHandleInformation);
    RK(CreateProcessA); RK(TerminateProcess); RK(GetExitCodeProcess); RK(GetModuleFileNameA); RK(GetModuleHandleW); RK(GetModuleHandleA);
    RK(AddVectoredExceptionHandler);
    #undef RK

    #define RU(n) p##n = gpa(h_u32, #n)
    RU(RegisterClassW); RU(CreateWindowExW); RU(DestroyWindow); RU(ShowWindow); RU(UpdateWindow);
    RU(IsWindow); RU(IsWindowVisible); RU(SetWindowTextW); RU(GetWindowTextW); RU(DefWindowProcW); RU(SendMessageW);
    RU(PeekMessageW); RU(TranslateMessage); RU(DispatchMessageW);
    RU(GetWindowLongW); RU(SetWindowLongW); RU(GetWindowLongPtrW); RU(SetWindowLongPtrW);
    RU(GetClientRect); RU(AdjustWindowRect); RU(ClientToScreen); RU(ScreenToClient);
    RU(SetWindowPos); RU(GetWindowPlacement); RU(SetWindowPlacement);
    RU(MonitorFromWindow); RU(GetMonitorInfoW); RU(EnumDisplaySettingsW);
    RU(ClipCursor); RU(ShowCursor); RU(SetCursorPos); RU(LoadCursorW); RU(TrackMouseEvent);
    RU(BeginPaint); RU(EndPaint); RU(GetDC); RU(ReleaseDC); RU(FillRect);
    RU(GetPointerInfo); RU(GetPointerTouchInfo); RU(GetPointerPenInfo);
    RU(SetProcessDpiAwarenessContext); RU(SetProcessDPIAware);
    #undef RU

    pGetStockObject = gpa(h_g32, "GetStockObject");
    pStretchDIBits = gpa(h_g32, "StretchDIBits");
    pImmGetContext = gpa(h_imm, "ImmGetContext");
    pImmReleaseContext = gpa(h_imm, "ImmReleaseContext");
    pImmGetCompositionStringW = gpa(h_imm, "ImmGetCompositionStringW");
    pBCryptGenRandom = gpa(h_bcr, "BCryptGenRandom");

    #define RW(n) p##n = gpa(h_ws2, #n)
    RW(WSAStartup); RW(WSAGetLastError); RW(WSASetLastError); RW(WSASocketW); RW(WSAPoll);
    RW(closesocket); RW(ioctlsocket); RW(bind); RW(listen); RW(accept); RW(connect);
    RW(send); RW(recv); RW(sendto); RW(recvfrom); RW(getsockname); RW(getpeername);
    RW(setsockopt); RW(getsockopt); RW(shutdown);
    RW(getaddrinfo); RW(freeaddrinfo); RW(inet_ntop); RW(inet_pton);
    #undef RW

    #define RC(n) p##n = gpa(h_crt, #n)
    RC(_open); RC(_close); RC(_read); RC(_write); RC(_lseeki64); RC(_telli64);
    RC(_get_osfhandle); RC(_open_osfhandle); RC(_pipe); RC(_dup); RC(_dup2);
    RC(_isatty); RC(_setmode); RC(_setmaxstdio); RC(_access); RC(_unlink); RC(_putenv_s);
    RC(_mkdir); RC(_chdir); RC(_getcwd); RC(_getpid); RC(_fstat64); RC(_stat64); p_errno = gpa(h_crt, "_errno");
    #undef RC

    g_inited = 1;
}

// ---------------------------------------------------------------------------
// 4. MS x64 -> SysV callback thunks (preserving rdi, rsi, xmm6..xmm15)
// ---------------------------------------------------------------------------
static void *emit_ms64_to_sysv_thunk(void *disp_native, void *c_fn) {
    w32_init();
    uint8_t *code = (uint8_t *)wc4(pVirtualAlloc, 0, 256, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    int i = 0;
    // Entry: rsp % 16 == 8. Push rdi, rsi -> rsp % 16 == 8.
    code[i++] = 0x57; // push rdi
    code[i++] = 0x56; // push rsi
    // sub rsp, 0xA8 (160 bytes for xmm6..xmm15 + 8 bytes alignment -> rsp % 16 == 0)
    code[i++] = 0x48; code[i++] = 0x81; code[i++] = 0xEC;
    code[i++] = 0xA8; code[i++] = 0x00; code[i++] = 0x00; code[i++] = 0x00;
    // Save xmm6..xmm15 at [rsp + 0x00 .. 0x90]
    // movaps [rsp+disp8], xmm6: 0F 29 74 24 disp8  (xmm6=6, xmm7=7)
    code[i++] = 0x0F; code[i++] = 0x29; code[i++] = 0x74; code[i++] = 0x24; code[i++] = 0x00; // xmm6
    code[i++] = 0x0F; code[i++] = 0x29; code[i++] = 0x7C; code[i++] = 0x24; code[i++] = 0x10; // xmm7
    // xmm8..xmm15: 44 0F 29 (04|0C|14|1C|24|2C|34|3C) 24 disp8 (note disp8 >= 0x80 uses disp32!)
    for (int r = 0; r < 8; r++) {
        uint32_t off = (uint32_t)(0x20 + r * 0x10);
        code[i++] = 0x44; code[i++] = 0x0F; code[i++] = 0x29;
        code[i++] = (uint8_t)(0x84 | (r << 3)); // mod=10 (disp32), rm=100 (SIB)
        code[i++] = 0x24; // SIB: rsp
        memcpy(code + i, &off, 4); i += 4;
    }
    // Move MS x64 args (rcx, rdx, r8, r9) -> SysV args (rdi, rsi, rdx, rcx)
    code[i++] = 0x48; code[i++] = 0x89; code[i++] = 0xCF; // mov rdi, rcx
    code[i++] = 0x48; code[i++] = 0x89; code[i++] = 0xD6; // mov rsi, rdx
    code[i++] = 0x4C; code[i++] = 0x89; code[i++] = 0xC2; // mov rdx, r8
    code[i++] = 0x4C; code[i++] = 0x89; code[i++] = 0xC9; // mov rcx, r9
    // movabs r8, c_fn
    code[i++] = 0x49; code[i++] = 0xB8;
    uint64_t fnv = (uint64_t)(uintptr_t)c_fn;
    memcpy(code + i, &fnv, 8); i += 8;
    // movabs rax, disp_native
    code[i++] = 0x48; code[i++] = 0xB8;
    uint64_t dv = (uint64_t)(uintptr_t)disp_native;
    memcpy(code + i, &dv, 8); i += 8;
    // call rax
    code[i++] = 0xFF; code[i++] = 0xD0;
    // Restore xmm6..xmm15
    code[i++] = 0x0F; code[i++] = 0x28; code[i++] = 0x74; code[i++] = 0x24; code[i++] = 0x00; // xmm6
    code[i++] = 0x0F; code[i++] = 0x28; code[i++] = 0x7C; code[i++] = 0x24; code[i++] = 0x10; // xmm7
    for (int r = 0; r < 8; r++) {
        uint32_t off = (uint32_t)(0x20 + r * 0x10);
        code[i++] = 0x44; code[i++] = 0x0F; code[i++] = 0x28;
        code[i++] = (uint8_t)(0x84 | (r << 3));
        code[i++] = 0x24;
        memcpy(code + i, &off, 4); i += 4;
    }
    // add rsp, 0xA8; pop rsi; pop rdi; ret
    code[i++] = 0x48; code[i++] = 0x81; code[i++] = 0xC4;
    code[i++] = 0xA8; code[i++] = 0x00; code[i++] = 0x00; code[i++] = 0x00;
    code[i++] = 0x5E;
    code[i++] = 0x5F;
    code[i++] = 0xC3;
    return code;
}

static void *capture_call_target(uint8_t *ra) {
    if (ra && ra[-5] == 0xE8) {
        int32_t rel = *(int32_t *)(ra - 4);
        return (void *)(ra + rel);
    }
    return 0;
}

static void *g_disp_wndproc = 0;
static volatile int g_cap_wndproc = 0;
__attribute__((noinline))
LRESULT ftlc_disp_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, void *c_fn) {
    if (g_cap_wndproc) {
        g_disp_wndproc = capture_call_target((uint8_t *)__builtin_return_address(0));
        return 0;
    }
    WNDPROC fn = (WNDPROC)c_fn;
    return fn(hwnd, msg, wp, lp);
}

static void *g_disp_thread = 0;
static volatile int g_cap_thread = 0;
__attribute__((noinline))
DWORD ftlc_disp_thread(LPVOID arg, uint64_t u1, uint64_t u2, uint64_t u3, void *c_fn) {
    (void)u1; (void)u2; (void)u3;
    if (g_cap_thread) {
        g_disp_thread = capture_call_target((uint8_t *)__builtin_return_address(0));
        return 0;
    }
    LPTHREAD_START_ROUTINE fn = (LPTHREAD_START_ROUTINE)c_fn;
    return fn(arg);
}

static void *g_disp_veh = 0;
static volatile int g_cap_veh = 0;
__attribute__((noinline))
LONG ftlc_disp_veh(PEXCEPTION_POINTERS ep, uint64_t u1, uint64_t u2, uint64_t u3, void *c_fn) {
    (void)u1; (void)u2; (void)u3;
    if (g_cap_veh) {
        g_disp_veh = capture_call_target((uint8_t *)__builtin_return_address(0));
        return 0;
    }
    PVECTORED_EXCEPTION_HANDLER fn = (PVECTORED_EXCEPTION_HANDLER)c_fn;
    return fn(ep);
}

static void *wrap_wndproc(WNDPROC fn) {
    if (!g_disp_wndproc) {
        volatile uint64_t v0=0,v1=0,v2=0,v3=0; void *volatile vp=0;
        g_cap_wndproc = 1;
        ftlc_disp_wndproc((HWND)v0, (UINT)v1, (WPARAM)v2, (LPARAM)v3, vp);
        g_cap_wndproc = 0;
    }
    return emit_ms64_to_sysv_thunk(g_disp_wndproc, (void *)fn);
}

static void *wrap_thread(LPTHREAD_START_ROUTINE fn) {
    if (!g_disp_thread) {
        volatile uint64_t v0=0,v1=0,v2=0,v3=0; void *volatile vp=0;
        g_cap_thread = 1;
        ftlc_disp_thread((LPVOID)v0, v1, v2, v3, vp);
        g_cap_thread = 0;
    }
    return emit_ms64_to_sysv_thunk(g_disp_thread, (void *)fn);
}

static void *wrap_veh(PVECTORED_EXCEPTION_HANDLER fn) {
    if (!g_disp_veh) {
        volatile uint64_t v0=0,v1=0,v2=0,v3=0; void *volatile vp=0;
        g_cap_veh = 1;
        ftlc_disp_veh((PEXCEPTION_POINTERS)v0, v1, v2, v3, vp);
        g_cap_veh = 0;
    }
    return emit_ms64_to_sysv_thunk(g_disp_veh, (void *)fn);
}

// ---------------------------------------------------------------------------
// 5. UTF-32 (FTLC wchar_t) <-> UTF-16 (Win32) & UTF-8 helpers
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
// 6. GetProcAddress special wrappers (so C code calling returned fn ptrs uses SysV)
// ---------------------------------------------------------------------------
static BOOL wrap_SetProcessDpiAwarenessContext(void *ctx) {
    w32_init();
    if (!pSetProcessDpiAwarenessContext) return 0;
    return (BOOL)wc1(pSetProcessDpiAwarenessContext, (uint64_t)ctx);
}

static BOOL wrap_SetProcessDPIAware(void) {
    w32_init();
    if (!pSetProcessDPIAware) return 0;
    return (BOOL)wc0(pSetProcessDPIAware);
}

void *ftlc_GetProcAddress(HMODULE h, LPCSTR name) {
    w32_init();
    if (!name || (uintptr_t)name < 0x10000u) return 0;
    if (strcmp(name, "SetProcessDpiAwarenessContext") == 0) {
        return pSetProcessDpiAwarenessContext ? (void *)wrap_SetProcessDpiAwarenessContext : 0;
    }
    if (strcmp(name, "SetProcessDPIAware") == 0) {
        return pSetProcessDPIAware ? (void *)wrap_SetProcessDPIAware : 0;
    }
    return 0;
}

// ---------------------------------------------------------------------------
// 7. Kernel32 wrappers
// ---------------------------------------------------------------------------
void ftlc_InitializeCriticalSection(LPCRITICAL_SECTION cs) { w32_init(); wc1(pInitializeCriticalSection, (uint64_t)cs); }
void ftlc_DeleteCriticalSection(LPCRITICAL_SECTION cs) { w32_init(); wc1(pDeleteCriticalSection, (uint64_t)cs); }
void ftlc_EnterCriticalSection(LPCRITICAL_SECTION cs) { w32_init(); wc1(pEnterCriticalSection, (uint64_t)cs); }
void ftlc_LeaveCriticalSection(LPCRITICAL_SECTION cs) { w32_init(); wc1(pLeaveCriticalSection, (uint64_t)cs); }
void ftlc_AcquireSRWLockExclusive(PSRWLOCK l) { w32_init(); wc1(pAcquireSRWLockExclusive, (uint64_t)l); }
void ftlc_ReleaseSRWLockExclusive(PSRWLOCK l) { w32_init(); wc1(pReleaseSRWLockExclusive, (uint64_t)l); }
BOOL ftlc_SleepConditionVariableSRW(PCONDITION_VARIABLE cv, PSRWLOCK l, DWORD ms, ULONG fl) { w32_init(); return (BOOL)wc4(pSleepConditionVariableSRW, (uint64_t)cv, (uint64_t)l, ms, fl); }
void ftlc_WakeConditionVariable(PCONDITION_VARIABLE cv) { w32_init(); wc1(pWakeConditionVariable, (uint64_t)cv); }
void ftlc_WakeAllConditionVariable(PCONDITION_VARIABLE cv) { w32_init(); wc1(pWakeAllConditionVariable, (uint64_t)cv); }
DWORD ftlc_GetLastError(void) { w32_init(); return (DWORD)wc0(pGetLastError); }
void ftlc_SetLastError(DWORD err) { w32_init(); wc1(pSetLastError, err); }
BOOL ftlc_CloseHandle(HANDLE h) { w32_init(); return (BOOL)wc1(pCloseHandle, (uint64_t)h); }
HANDLE ftlc_GetStdHandle(DWORD n) { w32_init(); return (HANDLE)wc1(pGetStdHandle, n); }
DWORD ftlc_GetFileType(HANDLE h) { w32_init(); return (DWORD)wc1(pGetFileType, (uint64_t)h); }
BOOL ftlc_ReadFile(HANDLE h, LPVOID b, DWORD n, LPDWORD r, LPOVERLAPPED ov) { w32_init(); return (BOOL)wc5(pReadFile, (uint64_t)h, (uint64_t)b, n, (uint64_t)r, (uint64_t)ov); }
BOOL ftlc_WriteFile(HANDLE h, LPCVOID b, DWORD n, LPDWORD w, LPOVERLAPPED ov) { w32_init(); return (BOOL)wc5(pWriteFile, (uint64_t)h, (uint64_t)b, n, (uint64_t)w, (uint64_t)ov); }
BOOL ftlc_GetOverlappedResult(HANDLE h, LPOVERLAPPED ov, LPDWORD x, BOOL wt) { w32_init(); return (BOOL)wc4(pGetOverlappedResult, (uint64_t)h, (uint64_t)ov, (uint64_t)x, wt); }
BOOL ftlc_CancelIoEx(HANDLE h, LPOVERLAPPED ov) { w32_init(); return (BOOL)wc2(pCancelIoEx, (uint64_t)h, (uint64_t)ov); }
BOOL ftlc_DeviceIoControl(HANDLE h, DWORD c, LPVOID ib, DWORD is, LPVOID ob, DWORD os, LPDWORD r, LPOVERLAPPED ov) { w32_init(); return (BOOL)wc8(pDeviceIoControl, (uint64_t)h, c, (uint64_t)ib, is, (uint64_t)ob, os, (uint64_t)r, (uint64_t)ov); }
HANDLE ftlc_CreateEventA(LPSECURITY_ATTRIBUTES sa, BOOL m, BOOL i, LPCSTR n) { w32_init(); return (HANDLE)wc4(pCreateEventA, (uint64_t)sa, m, i, (uint64_t)n); }
HANDLE ftlc_CreateEventW(LPSECURITY_ATTRIBUTES sa, BOOL m, BOOL i, LPCWSTR n) {
    w32_init();
    uint16_t *u = w32_to_u16_alloc(n);
    HANDLE h = (HANDLE)wc4(pCreateEventW, (uint64_t)sa, m, i, (uint64_t)u);
    w32_free_u16(n, u);
    return h;
}
BOOL ftlc_SetEvent(HANDLE h) { w32_init(); return (BOOL)wc1(pSetEvent, (uint64_t)h); }
BOOL ftlc_ResetEvent(HANDLE h) { w32_init(); return (BOOL)wc1(pResetEvent, (uint64_t)h); }
DWORD ftlc_WaitForSingleObject(HANDLE h, DWORD ms) { w32_init(); return (DWORD)wc2(pWaitForSingleObject, (uint64_t)h, ms); }
DWORD ftlc_WaitForMultipleObjects(DWORD n, const HANDLE *hs, BOOL all, DWORD ms) { w32_init(); return (DWORD)wc4(pWaitForMultipleObjects, n, (uint64_t)hs, all, ms); }
HANDLE ftlc_CreateThread(LPSECURITY_ATTRIBUTES sa, SIZE_T st, LPTHREAD_START_ROUTINE fn, LPVOID arg, DWORD fl, LPDWORD tid) {
    w32_init();
    void *thunk = wrap_thread(fn);
    return (HANDLE)wc6(pCreateThread, (uint64_t)sa, st, (uint64_t)thunk, (uint64_t)arg, fl, (uint64_t)tid);
}
DWORD ftlc_GetCurrentThreadId(void) { w32_init(); return (DWORD)wc0(pGetCurrentThreadId); }
void ftlc_Sleep(DWORD ms) { w32_init(); wc1(pSleep, ms); }
BOOL ftlc_SwitchToThread(void) { w32_init(); return (BOOL)wc0(pSwitchToThread); }
void ftlc_ExitProcess(UINT code) { w32_init(); wc1(pExitProcess, code); }
DWORD ftlc_GetTickCount(void) { w32_init(); return (DWORD)wc0(pGetTickCount); }
ULONGLONG ftlc_GetTickCount64(void) { w32_init(); return wc0(pGetTickCount64); }
BOOL ftlc_QueryPerformanceCounter(LARGE_INTEGER *o) { w32_init(); return (BOOL)wc1(pQueryPerformanceCounter, (uint64_t)o); }
BOOL ftlc_QueryPerformanceFrequency(LARGE_INTEGER *o) { w32_init(); return (BOOL)wc1(pQueryPerformanceFrequency, (uint64_t)o); }
void ftlc_GetSystemInfo(LPSYSTEM_INFO o) { w32_init(); wc1(pGetSystemInfo, (uint64_t)o); }
LPVOID ftlc_VirtualAlloc(LPVOID a, SIZE_T s, DWORD t, DWORD p) { w32_init(); return (LPVOID)wc4(pVirtualAlloc, (uint64_t)a, s, t, p); }
BOOL ftlc_VirtualFree(LPVOID a, SIZE_T s, DWORD t) { w32_init(); return (BOOL)wc3(pVirtualFree, (uint64_t)a, s, t); }
BOOL ftlc_VirtualProtect(LPVOID a, SIZE_T s, DWORD p, LPDWORD op) { w32_init(); return (BOOL)wc4(pVirtualProtect, (uint64_t)a, s, p, (uint64_t)op); }
HANDLE ftlc_CreateFileA(LPCSTR n, DWORD a, DWORD sh, LPSECURITY_ATTRIBUTES sa, DWORD d, DWORD fl, HANDLE t) { w32_init(); return (HANDLE)wc7(pCreateFileA, (uint64_t)n, a, sh, (uint64_t)sa, d, fl, (uint64_t)t); }
DWORD ftlc_GetFileAttributesA(LPCSTR n) { w32_init(); return (DWORD)wc1(pGetFileAttributesA, (uint64_t)n); }
HANDLE ftlc_FindFirstFileA(LPCSTR n, LPWIN32_FIND_DATAA fd) { w32_init(); return (HANDLE)wc2(pFindFirstFileA, (uint64_t)n, (uint64_t)fd); }
BOOL ftlc_FindNextFileA(HANDLE h, LPWIN32_FIND_DATAA fd) { w32_init(); return (BOOL)wc2(pFindNextFileA, (uint64_t)h, (uint64_t)fd); }
BOOL ftlc_FindClose(HANDLE h) { w32_init(); return (BOOL)wc1(pFindClose, (uint64_t)h); }
HANDLE ftlc_CreateFileMappingW(HANDLE hf, LPSECURITY_ATTRIBUTES sa, DWORD pr, DWORD hi, DWORD lo, LPCWSTR n) {
    w32_init();
    uint16_t *u = w32_to_u16_alloc(n);
    HANDLE h = (HANDLE)wc6(pCreateFileMappingW, (uint64_t)hf, (uint64_t)sa, pr, hi, lo, (uint64_t)u);
    w32_free_u16(n, u);
    return h;
}
LPVOID ftlc_MapViewOfFile(HANDLE hm, DWORD a, DWORD hi, DWORD lo, SIZE_T b) { w32_init(); return (LPVOID)wc5(pMapViewOfFile, (uint64_t)hm, a, hi, lo, b); }
BOOL ftlc_UnmapViewOfFile(LPCVOID a) { w32_init(); return (BOOL)wc1(pUnmapViewOfFile, (uint64_t)a); }
BOOL ftlc_CreatePipe(HANDLE *r, HANDLE *w, LPSECURITY_ATTRIBUTES sa, DWORD sz) { w32_init(); return (BOOL)wc4(pCreatePipe, (uint64_t)r, (uint64_t)w, (uint64_t)sa, sz); }
HANDLE ftlc_CreateNamedPipeA(LPCSTR n, DWORD om, DWORD pm, DWORD mi, DWORD ob, DWORD ib, DWORD to, LPSECURITY_ATTRIBUTES sa) { w32_init(); return (HANDLE)wc8(pCreateNamedPipeA, (uint64_t)n, om, pm, mi, ob, ib, to, (uint64_t)sa); }
BOOL ftlc_ConnectNamedPipe(HANDLE h, LPOVERLAPPED ov) { w32_init(); return (BOOL)wc2(pConnectNamedPipe, (uint64_t)h, (uint64_t)ov); }
BOOL ftlc_PeekNamedPipe(HANDLE h, LPVOID b, DWORD sz, LPDWORD r, LPDWORD av, LPDWORD l) { w32_init(); return (BOOL)wc6(pPeekNamedPipe, (uint64_t)h, (uint64_t)b, sz, (uint64_t)r, (uint64_t)av, (uint64_t)l); }
BOOL ftlc_SetNamedPipeHandleState(HANDLE h, LPDWORD m, LPDWORD mc, LPDWORD ct) { w32_init(); return (BOOL)wc4(pSetNamedPipeHandleState, (uint64_t)h, (uint64_t)m, (uint64_t)mc, (uint64_t)ct); }
BOOL ftlc_SetHandleInformation(HANDLE h, DWORD m, DWORD f) { w32_init(); return (BOOL)wc3(pSetHandleInformation, (uint64_t)h, m, f); }
BOOL ftlc_CreateProcessA(LPCSTR app, LPSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta, BOOL inh, DWORD fl, LPVOID env, LPCSTR dir, LPSTARTUPINFOA si, LPPROCESS_INFORMATION pi) {
    w32_init();
    return (BOOL)wc10(pCreateProcessA, (uint64_t)app, (uint64_t)cmd, (uint64_t)pa, (uint64_t)ta, inh, fl, (uint64_t)env, (uint64_t)dir, (uint64_t)si, (uint64_t)pi);
}
BOOL ftlc_GetExitCodeProcess(HANDLE h, LPDWORD c) { w32_init(); return (BOOL)wc2(pGetExitCodeProcess, (uint64_t)h, (uint64_t)c); }
BOOL ftlc_TerminateProcess(HANDLE h, UINT c) { w32_init(); return (BOOL)wc2(pTerminateProcess, (uint64_t)h, c); }
DWORD ftlc_GetModuleFileNameA(HMODULE h, LPSTR b, DWORD sz) { w32_init(); return (DWORD)wc3(pGetModuleFileNameA, (uint64_t)h, (uint64_t)b, sz); }
HMODULE ftlc_GetModuleHandleW(LPCWSTR n) {
    w32_init();
    uint16_t *u = w32_to_u16_alloc(n);
    HMODULE h = (HMODULE)wc1(pGetModuleHandleW, (uint64_t)u);
    w32_free_u16(n, u);
    return h;
}
HMODULE ftlc_LoadLibraryA(LPCSTR n) { w32_init(); return (HMODULE)wc1(pLoadLibraryA, (uint64_t)n); }
PVOID ftlc_AddVectoredExceptionHandler(ULONG first, PVECTORED_EXCEPTION_HANDLER h) {
    w32_init();
    void *thunk = wrap_veh(h);
    return (PVOID)wc2(pAddVectoredExceptionHandler, first, (uint64_t)thunk);
}

// ---------------------------------------------------------------------------
// 8. User32 / Gdi32 / Imm32 / BCrypt wrappers
// ---------------------------------------------------------------------------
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

ATOM ftlc_RegisterClassW(const WNDCLASSW *wc) {
    w32_init();
    REAL_WNDCLASSW r;
    r.style = wc->style;
    r.lpfnWndProc = wrap_wndproc(wc->lpfnWndProc);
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
    ATOM a = (ATOM)wc1(pRegisterClassW, (uint64_t)&r);
    w32_free_u16(wc->lpszMenuName, menu);
    w32_free_u16(wc->lpszClassName, cls);
    return a;
}

HWND ftlc_CreateWindowExW(DWORD ex, LPCWSTR cls, LPCWSTR title, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu, HINSTANCE inst, LPVOID param) {
    w32_init();
    uint16_t *ucls = w32_to_u16_alloc(cls);
    uint16_t *utit = w32_to_u16_alloc(title);
    HWND hw = (HWND)wc12(pCreateWindowExW, ex, (uint64_t)ucls, (uint64_t)utit, style, (uint64_t)(int64_t)x, (uint64_t)(int64_t)y, (uint64_t)(int64_t)w, (uint64_t)(int64_t)h, (uint64_t)parent, (uint64_t)menu, (uint64_t)inst, (uint64_t)param);
    w32_free_u16(cls, ucls);
    w32_free_u16(title, utit);
    return hw;
}

BOOL ftlc_DestroyWindow(HWND hw) { w32_init(); return (BOOL)wc1(pDestroyWindow, (uint64_t)hw); }
BOOL ftlc_ShowWindow(HWND hw, int cmd) { w32_init(); return (BOOL)wc2(pShowWindow, (uint64_t)hw, (uint64_t)(int64_t)cmd); }
BOOL ftlc_UpdateWindow(HWND hw) { w32_init(); return (BOOL)wc1(pUpdateWindow, (uint64_t)hw); }
BOOL ftlc_IsWindow(HWND hw) { w32_init(); return (BOOL)wc1(pIsWindow, (uint64_t)hw); }
BOOL ftlc_IsWindowVisible(HWND hw) { w32_init(); return (BOOL)wc1(pIsWindowVisible, (uint64_t)hw); }
BOOL ftlc_SetWindowTextW(HWND hw, LPCWSTR t) {
    w32_init();
    uint16_t *ut = w32_to_u16_alloc(t);
    BOOL r = (BOOL)wc2(pSetWindowTextW, (uint64_t)hw, (uint64_t)ut);
    w32_free_u16(t, ut);
    return r;
}
// GetWindowTextW returns UTF-16; the caller's buffer holds FTLC's 4-byte
// wchar_t, so decode surrogate pairs into code points. Returns the number of
// wchar_t written, not counting the terminating NUL.
int ftlc_GetWindowTextW(HWND hw, LPWSTR buf, int max) {
    w32_init();
    if (!buf || max <= 0) return 0;
    uint16_t *tmp = (uint16_t *)malloc((size_t)max * sizeof(uint16_t));
    if (!tmp) { buf[0] = 0; return 0; }
    tmp[0] = 0;
    int n = (int)wc3(pGetWindowTextW, (uint64_t)hw, (uint64_t)tmp, (uint64_t)(uint32_t)max);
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
LRESULT ftlc_DefWindowProcW(HWND hw, UINT m, WPARAM w, LPARAM l) { w32_init(); return (LRESULT)wc4(pDefWindowProcW, (uint64_t)hw, m, w, (uint64_t)l); }
LRESULT ftlc_SendMessageW(HWND hw, UINT m, WPARAM w, LPARAM l) { w32_init(); return (LRESULT)wc4(pSendMessageW, (uint64_t)hw, m, w, (uint64_t)l); }
BOOL ftlc_PeekMessageW(LPMSG m, HWND hw, UINT mn, UINT mx, UINT rm) { w32_init(); return (BOOL)wc5(pPeekMessageW, (uint64_t)m, (uint64_t)hw, mn, mx, rm); }
BOOL ftlc_TranslateMessage(const MSG *m) { w32_init(); return (BOOL)wc1(pTranslateMessage, (uint64_t)m); }
LRESULT ftlc_DispatchMessageW(const MSG *m) { w32_init(); return (LRESULT)wc1(pDispatchMessageW, (uint64_t)m); }
LONG ftlc_GetWindowLongW(HWND hw, int idx) { w32_init(); return (LONG)wc2(pGetWindowLongW, (uint64_t)hw, (uint64_t)(int64_t)idx); }
LONG ftlc_SetWindowLongW(HWND hw, int idx, LONG v) { w32_init(); return (LONG)wc3(pSetWindowLongW, (uint64_t)hw, (uint64_t)(int64_t)idx, (uint64_t)(int64_t)v); }
LONG_PTR ftlc_GetWindowLongPtrW(HWND hw, int idx) { w32_init(); return (LONG_PTR)wc2(pGetWindowLongPtrW, (uint64_t)hw, (uint64_t)(int64_t)idx); }
LONG_PTR ftlc_SetWindowLongPtrW(HWND hw, int idx, LONG_PTR v) { w32_init(); return (LONG_PTR)wc3(pSetWindowLongPtrW, (uint64_t)hw, (uint64_t)(int64_t)idx, (uint64_t)v); }
BOOL ftlc_GetClientRect(HWND hw, LPRECT r) { w32_init(); return (BOOL)wc2(pGetClientRect, (uint64_t)hw, (uint64_t)r); }
BOOL ftlc_AdjustWindowRect(LPRECT r, DWORD st, BOOL m) { w32_init(); return (BOOL)wc3(pAdjustWindowRect, (uint64_t)r, st, m); }
BOOL ftlc_ClientToScreen(HWND hw, LPPOINT p) { w32_init(); return (BOOL)wc2(pClientToScreen, (uint64_t)hw, (uint64_t)p); }
BOOL ftlc_ScreenToClient(HWND hw, LPPOINT p) { w32_init(); return (BOOL)wc2(pScreenToClient, (uint64_t)hw, (uint64_t)p); }
BOOL ftlc_SetWindowPos(HWND hw, HWND a, int x, int y, int cx, int cy, UINT fl) { w32_init(); return (BOOL)wc7(pSetWindowPos, (uint64_t)hw, (uint64_t)a, (uint64_t)(int64_t)x, (uint64_t)(int64_t)y, (uint64_t)(int64_t)cx, (uint64_t)(int64_t)cy, fl); }
BOOL ftlc_GetWindowPlacement(HWND hw, WINDOWPLACEMENT *wp) { w32_init(); return (BOOL)wc2(pGetWindowPlacement, (uint64_t)hw, (uint64_t)wp); }
BOOL ftlc_SetWindowPlacement(HWND hw, const WINDOWPLACEMENT *wp) { w32_init(); return (BOOL)wc2(pSetWindowPlacement, (uint64_t)hw, (uint64_t)wp); }
HMONITOR ftlc_MonitorFromWindow(HWND hw, DWORD fl) { w32_init(); return (HMONITOR)wc2(pMonitorFromWindow, (uint64_t)hw, fl); }
BOOL ftlc_GetMonitorInfoW(HMONITOR m, LPMONITORINFO mi) { w32_init(); return (BOOL)wc2(pGetMonitorInfoW, (uint64_t)m, (uint64_t)mi); }
BOOL ftlc_EnumDisplaySettingsW(LPCWSTR dev, DWORD mode, DEVMODEW *dm) {
    w32_init();
    uint16_t *ud = w32_to_u16_alloc(dev);
    BOOL r = (BOOL)wc3(pEnumDisplaySettingsW, (uint64_t)ud, mode, (uint64_t)dm);
    w32_free_u16(dev, ud);
    return r;
}
BOOL ftlc_ClipCursor(const RECT *r) { w32_init(); return (BOOL)wc1(pClipCursor, (uint64_t)r); }
int ftlc_ShowCursor(BOOL s) { w32_init(); return (int)wc1(pShowCursor, s); }
BOOL ftlc_SetCursorPos(int x, int y) { w32_init(); return (BOOL)wc2(pSetCursorPos, (uint64_t)(int64_t)x, (uint64_t)(int64_t)y); }
HCURSOR ftlc_LoadCursorW(HINSTANCE inst, LPCWSTR n) {
    w32_init();
    uint16_t *un = w32_to_u16_alloc(n);
    HCURSOR c = (HCURSOR)wc2(pLoadCursorW, (uint64_t)inst, (uint64_t)un);
    w32_free_u16(n, un);
    return c;
}
BOOL ftlc_TrackMouseEvent(LPTRACKMOUSEEVENT t) { w32_init(); return (BOOL)wc1(pTrackMouseEvent, (uint64_t)t); }
HDC ftlc_BeginPaint(HWND hw, LPPAINTSTRUCT ps) { w32_init(); return (HDC)wc2(pBeginPaint, (uint64_t)hw, (uint64_t)ps); }
BOOL ftlc_EndPaint(HWND hw, const PAINTSTRUCT *ps) { w32_init(); return (BOOL)wc2(pEndPaint, (uint64_t)hw, (uint64_t)ps); }
HDC ftlc_GetDC(HWND hw) { w32_init(); return (HDC)wc1(pGetDC, (uint64_t)hw); }
int ftlc_ReleaseDC(HWND hw, HDC dc) { w32_init(); return (int)wc2(pReleaseDC, (uint64_t)hw, (uint64_t)dc); }
int ftlc_FillRect(HDC dc, const RECT *r, HBRUSH br) { w32_init(); return (int)wc3(pFillRect, (uint64_t)dc, (uint64_t)r, (uint64_t)br); }
HGDIOBJ ftlc_GetStockObject(int i) { w32_init(); return (HGDIOBJ)wc1(pGetStockObject, (uint64_t)(int64_t)i); }
int ftlc_StretchDIBits(HDC dc, int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, const void *bits, const BITMAPINFO *bmi, UINT u, DWORD rop) {
    w32_init();
    return (int)wc13(pStretchDIBits, (uint64_t)dc, (uint64_t)(int64_t)dx, (uint64_t)(int64_t)dy, (uint64_t)(int64_t)dw, (uint64_t)(int64_t)dh,
                     (uint64_t)(int64_t)sx, (uint64_t)(int64_t)sy, (uint64_t)(int64_t)sw, (uint64_t)(int64_t)sh,
                     (uint64_t)bits, (uint64_t)bmi, u, rop);
}
BOOL ftlc_GetPointerInfo(UINT32 id, POINTER_INFO *info) { w32_init(); return (BOOL)wc2(pGetPointerInfo, id, (uint64_t)info); }
BOOL ftlc_GetPointerTouchInfo(UINT32 id, POINTER_TOUCH_INFO *info) { w32_init(); return (BOOL)wc2(pGetPointerTouchInfo, id, (uint64_t)info); }
BOOL ftlc_GetPointerPenInfo(UINT32 id, POINTER_PEN_INFO *info) { w32_init(); return (BOOL)wc2(pGetPointerPenInfo, id, (uint64_t)info); }
HIMC ftlc_ImmGetContext(HWND hw) { w32_init(); return (HIMC)wc1(pImmGetContext, (uint64_t)hw); }
BOOL ftlc_ImmReleaseContext(HWND hw, HIMC hc) { w32_init(); return (BOOL)wc2(pImmReleaseContext, (uint64_t)hw, (uint64_t)hc); }
LONG ftlc_ImmGetCompositionStringW(HIMC hc, DWORD idx, LPVOID buf, DWORD len) {
    w32_init();
    if (!pImmGetCompositionStringW) return 0;
    LONG u16_bytes = (LONG)wc4(pImmGetCompositionStringW, (uint64_t)hc, idx, 0, 0);
    if (u16_bytes <= 0) return u16_bytes;
    LONG w32_bytes = (u16_bytes / 2) * (LONG)sizeof(wchar_t);
    if (!buf || len == 0) return w32_bytes;
    uint16_t *tmp = (uint16_t *)malloc((size_t)u16_bytes);
    if (!tmp) return 0;
    LONG got = (LONG)wc4(pImmGetCompositionStringW, (uint64_t)hc, idx, (uint64_t)tmp, (DWORD)u16_bytes);
    if (got <= 0) { free(tmp); return 0; }
    LONG chars = got / 2;
    LONG max_chars = (LONG)(len / sizeof(wchar_t));
    if (chars > max_chars) chars = max_chars;
    wchar_t *out = (wchar_t *)buf;
    for (LONG i = 0; i < chars; i++) out[i] = (wchar_t)tmp[i];
    free(tmp);
    return chars * (LONG)sizeof(wchar_t);
}
NTSTATUS ftlc_BCryptGenRandom(void *alg, PUCHAR buf, ULONG cb, ULONG fl) { w32_init(); return (NTSTATUS)wc4(pBCryptGenRandom, (uint64_t)alg, (uint64_t)buf, cb, fl); }

// ---------------------------------------------------------------------------
// 9. Winsock2 wrappers
// ---------------------------------------------------------------------------
int ftlc_WSAStartup(uint16_t v, WSADATA *d) { w32_init(); return (int)wc2(pWSAStartup, v, (uint64_t)d); }
int ftlc_WSAGetLastError(void) { w32_init(); return (int)wc0(pWSAGetLastError); }
void ftlc_WSASetLastError(int e) { w32_init(); wc1(pWSASetLastError, (uint64_t)(int64_t)e); }
SOCKET ftlc_WSASocketW(int af, int ty, int pr, void *pi, uint32_t g, uint32_t fl) { w32_init(); return (SOCKET)wc6(pWSASocketW, (uint64_t)(int64_t)af, (uint64_t)(int64_t)ty, (uint64_t)(int64_t)pr, (uint64_t)pi, g, fl); }
int ftlc_WSAPoll(WSAPOLLFD *fa, uint32_t fds, int to) { w32_init(); return (int)wc3(pWSAPoll, (uint64_t)fa, fds, (uint64_t)(int64_t)to); }
int ftlc_closesocket(SOCKET s) { w32_init(); return (int)wc1(pclosesocket, s); }
int ftlc_ioctlsocket(SOCKET s, long cmd, unsigned long *argp) { w32_init(); uint32_t v = argp ? (uint32_t)*argp : 0; int r = (int)wc3(pioctlsocket, s, (uint32_t)cmd, (uint64_t)&v); if (argp) *argp = v; return r; }
int ftlc_bind(SOCKET s, const struct sockaddr *n, int l) { w32_init(); return (int)wc3(pbind, s, (uint64_t)n, (uint64_t)(int64_t)l); }
int ftlc_listen(SOCKET s, int b) { w32_init(); return (int)wc2(plisten, s, (uint64_t)(int64_t)b); }
SOCKET ftlc_accept(SOCKET s, struct sockaddr *a, int *l) { w32_init(); return (SOCKET)wc3(paccept, s, (uint64_t)a, (uint64_t)l); }
int ftlc_connect(SOCKET s, const struct sockaddr *n, int l) { w32_init(); return (int)wc3(pconnect, s, (uint64_t)n, (uint64_t)(int64_t)l); }
int ftlc_send(SOCKET s, const char *b, int l, int f) { w32_init(); return (int)wc4(psend, s, (uint64_t)b, (uint64_t)(int64_t)l, (uint64_t)(int64_t)f); }
int ftlc_recv(SOCKET s, char *b, int l, int f) { w32_init(); return (int)wc4(precv, s, (uint64_t)b, (uint64_t)(int64_t)l, (uint64_t)(int64_t)f); }
int ftlc_sendto(SOCKET s, const char *b, int l, int f, const struct sockaddr *to, int tl) { w32_init(); return (int)wc6(psendto, s, (uint64_t)b, (uint64_t)(int64_t)l, (uint64_t)(int64_t)f, (uint64_t)to, (uint64_t)(int64_t)tl); }
int ftlc_recvfrom(SOCKET s, char *b, int l, int f, struct sockaddr *fr, int *fl) { w32_init(); return (int)wc6(precvfrom, s, (uint64_t)b, (uint64_t)(int64_t)l, (uint64_t)(int64_t)f, (uint64_t)fr, (uint64_t)fl); }
int getsockname(SOCKET s, struct sockaddr *n, int *l) { w32_init(); return (int)wc3(pgetsockname, s, (uint64_t)n, (uint64_t)l); }
int ftlc_getpeername(SOCKET s, struct sockaddr *n, int *l) { w32_init(); return (int)wc3(pgetpeername, s, (uint64_t)n, (uint64_t)l); }
int ftlc_setsockopt(SOCKET s, int lv, int on, const char *ov, int ol) { w32_init(); return (int)wc5(psetsockopt, s, (uint64_t)(int64_t)lv, (uint64_t)(int64_t)on, (uint64_t)ov, (uint64_t)(int64_t)ol); }
int ftlc_getsockopt(SOCKET s, int lv, int on, char *ov, int *ol) { w32_init(); return (int)wc5(pgetsockopt, s, (uint64_t)(int64_t)lv, (uint64_t)(int64_t)on, (uint64_t)ov, (uint64_t)ol); }
int ftlc_shutdown(SOCKET s, int h) { w32_init(); return (int)wc2(pshutdown, s, (uint64_t)(int64_t)h); }
int ftlc_getaddrinfo(const char *n, const char *s, const struct addrinfo *h, struct addrinfo **r) { w32_init(); return (int)wc4(pgetaddrinfo, (uint64_t)n, (uint64_t)s, (uint64_t)h, (uint64_t)r); }
void ftlc_freeaddrinfo(struct addrinfo *r) { w32_init(); wc1(pfreeaddrinfo, (uint64_t)r); }
const char *ftlc_inet_ntop(int af, const void *src, char *dst, size_t sz) { w32_init(); return (const char *)wc4(pinet_ntop, (uint64_t)(int64_t)af, (uint64_t)src, (uint64_t)dst, sz); }
int ftlc_inet_pton(int af, const char *src, void *dst) { w32_init(); return (int)wc3(pinet_pton, (uint64_t)(int64_t)af, (uint64_t)src, (uint64_t)dst); }
uint32_t ftlc_htonl(uint32_t x) { return ((x & 0xFFu) << 24) | ((x & 0xFF00u) << 8) | ((x & 0xFF0000u) >> 8) | ((x >> 24) & 0xFFu); }
uint16_t ftlc_htons(uint16_t x) { return (uint16_t)(((x & 0xFFu) << 8) | ((x >> 8) & 0xFFu)); }
uint32_t ftlc_ntohl(uint32_t x) { return ftlc_htonl(x); }
uint16_t ftlc_ntohs(uint16_t x) { return ftlc_htons(x); }

// ---------------------------------------------------------------------------
// UCRT errno -> FTLC errno. Calls into the UCRT set the UCRT's own errno,
// which FTLC's libc never sees, so failing wrappers copy it across, mapping
// the values that differ between the UCRT and FTLC's Linux-numbered errno.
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
    if (p_errno) errno = ftlc_errno_from_ucrt(*(int *)(uintptr_t)wc0(p_errno));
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

// ---------------------------------------------------------------------------
// 10. CRT wrappers (UCRT + pure-C helpers)
// ---------------------------------------------------------------------------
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
    w32_init();
    int pmode = 0;
    // Linux O_CREAT is 0100; _O_CREAT is accepted too for callers using MSVC names.
    if (oflag & (0x0040 | _O_CREAT)) {
        va_list ap; va_start(ap, oflag); pmode = va_arg(ap, int); va_end(ap);
    }
    int fd = (int)wc3(p_open, (uint64_t)path, (uint64_t)(int64_t)ftlc_ucrt_oflags(oflag), (uint64_t)(int64_t)pmode);
    if (fd < 0) ftlc_sync_errno();
    return fd;
}

int ftlc_close(int fd) { w32_init(); int r = (int)wc1(p_close, (uint64_t)(int64_t)fd); if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_read(int fd, void *buf, unsigned int c) { w32_init(); int r = (int)wc3(p_read, (uint64_t)(int64_t)fd, (uint64_t)buf, c); if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_write(int fd, const void *buf, unsigned int c) { w32_init(); int r = (int)wc3(p_write, (uint64_t)(int64_t)fd, (uint64_t)buf, c); if (r < 0) ftlc_sync_errno(); return r; }
int64_t ftlc_lseeki64(int fd, int64_t off, int orig) { w32_init(); int64_t r = (int64_t)wc3(p_lseeki64, (uint64_t)(int64_t)fd, (uint64_t)off, (uint64_t)(int64_t)orig); if (r < 0) ftlc_sync_errno(); return r; }
int64_t ftlc_telli64(int fd) { w32_init(); int64_t r = (int64_t)wc1(p_telli64, (uint64_t)(int64_t)fd); if (r < 0) ftlc_sync_errno(); return r; }
intptr_t ftlc_get_osfhandle(int fd) { w32_init(); return (intptr_t)wc1(p_get_osfhandle, (uint64_t)(int64_t)fd); }
int ftlc_open_osfhandle(intptr_t h, int fl) { w32_init(); return (int)wc2(p_open_osfhandle, (uint64_t)h, (uint64_t)(int64_t)fl); }
int ftlc_pipe(int *pfds, unsigned int psz, int tm) { w32_init(); int r = (int)wc3(p_pipe, (uint64_t)pfds, psz, (uint64_t)(int64_t)tm); if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_dup(int fd) { w32_init(); int r = (int)wc1(p_dup, (uint64_t)(int64_t)fd); if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_dup2(int f1, int f2) { w32_init(); int r = (int)wc2(p_dup2, (uint64_t)(int64_t)f1, (uint64_t)(int64_t)f2); if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_isatty(int fd) { w32_init(); return (int)wc1(p_isatty, (uint64_t)(int64_t)fd); }
int ftlc_setmode(int fd, int m) { w32_init(); int r = (int)wc2(p_setmode, (uint64_t)(int64_t)fd, (uint64_t)(int64_t)m); if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_setmaxstdio(int m) { w32_init(); return (int)wc1(p_setmaxstdio, (uint64_t)(int64_t)m); }
int ftlc_access(const char *p, int m) { w32_init(); int r = (int)wc2(p_access, (uint64_t)p, (uint64_t)(int64_t)m); if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_unlink(const char *p) { w32_init(); int r = (int)wc1(p_unlink, (uint64_t)p); if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_putenv_s(const char *n, const char *v) { w32_init(); return (int)wc2(p_putenv_s, (uint64_t)n, (uint64_t)v); }
int ftlc_mkdir(const char *p) { w32_init(); int r = (int)wc1(p_mkdir, (uint64_t)p); if (r < 0) ftlc_sync_errno(); return r; }
int ftlc_chdir(const char *p) { w32_init(); int r = (int)wc1(p_chdir, (uint64_t)p); if (r < 0) ftlc_sync_errno(); return r; }
char *ftlc_getcwd(char *b, int m) { w32_init(); return (char *)wc2(p_getcwd, (uint64_t)b, (uint64_t)(int64_t)m); }
int ftlc_getpid(void) { w32_init(); return (int)wc0(p_getpid); }
int _fstat64(int fd, struct _stat64 *st) { w32_init(); int r = (int)wc2(p_fstat64, (uint64_t)(int64_t)fd, (uint64_t)st); if (r < 0) ftlc_sync_errno(); return r; }
int _stat64(const char *p, struct _stat64 *st) { w32_init(); int r = (int)wc2(p_stat64, (uint64_t)p, (uint64_t)st); if (r < 0) ftlc_sync_errno(); return r; }