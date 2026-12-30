#ifndef FTLC_WINDOWS_H
#define FTLC_WINDOWS_H

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>

#define WINAPI
#define CALLBACK
#define APIENTRY
#define FAR

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif

typedef int BOOL;
typedef uint8_t BYTE;
typedef uint8_t BOOLEAN;
typedef uint16_t WORD;
typedef uint32_t DWORD;
typedef uint32_t ULONG;
typedef int32_t LONG;
typedef uint32_t UINT;
typedef uint32_t UINT32;
typedef uint64_t UINT64;
typedef int32_t INT;
typedef int16_t SHORT;
typedef uint16_t USHORT;
typedef uint64_t ULONGLONG;
typedef int64_t LONGLONG;
typedef uintptr_t UINT_PTR;
typedef intptr_t INT_PTR;
typedef uintptr_t ULONG_PTR;
typedef intptr_t LONG_PTR;
typedef uintptr_t DWORD_PTR;
typedef size_t SIZE_T;
typedef intptr_t SSIZE_T;
typedef uintptr_t WPARAM;
typedef intptr_t LPARAM;
typedef intptr_t LRESULT;
typedef uint16_t ATOM;
typedef uint32_t COLORREF;
typedef char CHAR;
typedef unsigned char UCHAR;
typedef wchar_t WCHAR;
typedef char *LPSTR;
typedef const char *LPCSTR;
typedef wchar_t *LPWSTR;
typedef const wchar_t *LPCWSTR;
typedef void *LPVOID;
typedef const void *LPCVOID;
typedef void *PVOID;
typedef DWORD *LPDWORD;
typedef BOOL *LPBOOL;
typedef BYTE *LPBYTE;
typedef LONG *LPLONG;

typedef void *HANDLE;
typedef void *HWND;
typedef void *HDC;
typedef void *HINSTANCE;
typedef void *HMODULE;
typedef void *HICON;
typedef void *HCURSOR;
typedef void *HBRUSH;
typedef void *HMENU;
typedef void *HGDIOBJ;
typedef void *HMONITOR;
typedef void *HIMC;
typedef void *HRGN;

typedef LRESULT (*WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef DWORD (*LPTHREAD_START_ROUTINE)(LPVOID);

#define MAX_PATH 260
#define INFINITE 0xFFFFFFFFu
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define INVALID_FILE_ATTRIBUTES 0xFFFFFFFFu

#ifndef LOWORD
#define LOWORD(l) ((WORD)(((DWORD_PTR)(l)) & 0xffff))
#endif
#ifndef HIWORD
#define HIWORD(l) ((WORD)((((DWORD_PTR)(l)) >> 16) & 0xffff))
#endif
#ifndef MAKEWORD
#define MAKEWORD(a, b) ((WORD)(((BYTE)(((DWORD_PTR)(a)) & 0xff)) | ((WORD)((BYTE)(((DWORD_PTR)(b)) & 0xff))) << 8))
#endif
#ifndef MAKEWPARAM
#define MAKEWPARAM(l, h) ((WPARAM)(DWORD)(((WORD)(((DWORD_PTR)(l)) & 0xffff)) | ((DWORD)((WORD)(((DWORD_PTR)(h)) & 0xffff))) << 16))
#endif
#ifndef MAKELPARAM
#define MAKELPARAM(l, h) ((LPARAM)(DWORD)(((WORD)(((DWORD_PTR)(l)) & 0xffff)) | ((DWORD)((WORD)(((DWORD_PTR)(h)) & 0xffff))) << 16))
#endif
#ifndef MAKEINTRESOURCEW
#define MAKEINTRESOURCEW(i) ((LPCWSTR)(uintptr_t)(WORD)(i))
#endif
#ifndef GET_WHEEL_DELTA_WPARAM
#define GET_WHEEL_DELTA_WPARAM(wParam) ((SHORT)HIWORD(wParam))
#endif
#ifndef ZeroMemory
#define ZeroMemory(dest, len) memset((dest), 0, (len))
#endif

// CRT helpers often expected with windows.h
char *ftlc_strdup(const char *s);
int64_t ftlc_atoi64(const char *s);
#ifndef _strdup
#define _strdup ftlc_strdup
#endif
#ifndef _atoi64
#define _atoi64 ftlc_atoi64
#endif

// Error codes
#define ERROR_SUCCESS              0u
#define ERROR_FILE_NOT_FOUND       2u
#define ERROR_PATH_NOT_FOUND       3u
#define ERROR_ACCESS_DENIED        5u
#define ERROR_INVALID_HANDLE       6u
#define ERROR_NOT_ENOUGH_MEMORY    8u
#define ERROR_NO_MORE_FILES        18u
#define ERROR_SHARING_VIOLATION    32u
#define ERROR_FILE_EXISTS          80u
#define ERROR_INVALID_PARAMETER    87u
#define ERROR_BROKEN_PIPE          109u
#define ERROR_DISK_FULL            112u
#define ERROR_ALREADY_EXISTS       183u
#define ERROR_NO_DATA              232u
#define ERROR_PIPE_NOT_CONNECTED   233u
#define ERROR_MORE_DATA            234u
#define ERROR_PIPE_CONNECTED       535u
#define ERROR_PIPE_LISTENING       536u
#define ERROR_IO_PENDING           997u

// Wait / sync
#define WAIT_OBJECT_0 0x00000000u
#define WAIT_TIMEOUT  0x00000102u
#define WAIT_FAILED   0xFFFFFFFFu
#define STILL_ACTIVE  259u

// Memory
#define MEM_COMMIT   0x00001000u
#define MEM_RESERVE  0x00002000u
#define MEM_DECOMMIT 0x00004000u
#define MEM_RELEASE  0x00008000u
#define PAGE_NOACCESS          0x01u
#define PAGE_READONLY          0x02u
#define PAGE_READWRITE         0x04u
#define PAGE_EXECUTE_READ      0x20u
#define PAGE_EXECUTE_READWRITE 0x40u
#define FILE_MAP_WRITE         0x0002u
#define FILE_MAP_READ          0x0004u

// Files & pipes & processes
#define GENERIC_READ  0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ   0x00000001u
#define FILE_SHARE_WRITE  0x00000002u
#define FILE_SHARE_DELETE 0x00000004u
#define CREATE_NEW        1u
#define CREATE_ALWAYS     2u
#define OPEN_EXISTING     3u
#define OPEN_ALWAYS       4u
#define TRUNCATE_EXISTING 5u
#define FILE_ATTRIBUTE_DIRECTORY 0x00000010u
#define FILE_ATTRIBUTE_NORMAL    0x00000080u
#define FILE_FLAG_OVERLAPPED     0x40000000u
#define FILE_TYPE_UNKNOWN 0x0000u
#define FILE_TYPE_DISK    0x0001u
#define FILE_TYPE_CHAR    0x0002u
#define FILE_TYPE_PIPE    0x0003u
#define PIPE_ACCESS_INBOUND  0x00000001u
#define PIPE_ACCESS_OUTBOUND 0x00000002u
#define PIPE_ACCESS_DUPLEX   0x00000003u
#define PIPE_TYPE_BYTE       0x00000000u
#define PIPE_READMODE_BYTE   0x00000000u
#define PIPE_WAIT            0x00000000u
#define PIPE_NOWAIT          0x00000001u
#define STD_INPUT_HANDLE  ((DWORD)-10)
#define STD_OUTPUT_HANDLE ((DWORD)-11)
#define STD_ERROR_HANDLE  ((DWORD)-12)
#define HANDLE_FLAG_INHERIT 0x00000001u
#define STARTF_USESTDHANDLES 0x00000100u
#define CREATE_NO_WINDOW     0x08000000u
#define CP_UTF8 65001u

// Exceptions
#define EXCEPTION_ACCESS_VIOLATION   0xC0000005u
#define EXCEPTION_CONTINUE_EXECUTION (-1)
#define EXCEPTION_CONTINUE_SEARCH    0

// Window / GDI / Input constants
#define CS_VREDRAW 0x0001u
#define CS_HREDRAW 0x0002u
#define CS_OWNDC   0x0020u
#define WS_OVERLAPPED       0x00000000u
#define WS_POPUP            0x80000000u
#define WS_VISIBLE          0x10000000u
#define WS_CAPTION          0x00C00000u
#define WS_SYSMENU          0x00080000u
#define WS_THICKFRAME       0x00040000u
#define WS_MINIMIZEBOX      0x00020000u
#define WS_MAXIMIZEBOX      0x00010000u
#define WS_OVERLAPPEDWINDOW (WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX)
#define CW_USEDEFAULT ((int)0x80000000u)
#define HWND_TOP     ((HWND)0)
#define HWND_MESSAGE ((HWND)(intptr_t)-3)
#define GWL_STYLE     (-16)
#define GWL_EXSTYLE   (-20)
#define GWLP_USERDATA (-21)
#define SW_HIDE 0
#define SW_SHOW 5
#define SWP_NOSIZE       0x0001u
#define SWP_NOMOVE       0x0002u
#define SWP_NOZORDER     0x0004u
#define SWP_NOACTIVATE   0x0010u
#define SWP_FRAMECHANGED 0x0020u
#define SWP_SHOWWINDOW   0x0040u
#define PM_NOREMOVE 0x0000u
#define PM_REMOVE   0x0001u
#define IDC_ARROW   MAKEINTRESOURCEW(32512)
#define BLACK_BRUSH 4
#define BI_RGB 0u
#define DIB_RGB_COLORS 0u
#define SRCCOPY 0x00CC0020u
#define TME_LEAVE 0x00000002u
#define MONITOR_DEFAULTTONEAREST 0x00000002u
#define ENUM_CURRENT_SETTINGS ((DWORD)-1)
#define GCS_RESULTSTR 0x0800
#define PT_POINTER 1
#define PT_TOUCH   2
#define PT_PEN     3
#define PT_MOUSE   4
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((void *)(intptr_t)-4)

// Window messages
#define WM_DESTROY              0x0002u
#define WM_SIZE                 0x0005u
#define WM_SETFOCUS             0x0007u
#define WM_KILLFOCUS            0x0008u
#define WM_PAINT                0x000Fu
#define WM_CLOSE                0x0010u
#define WM_QUIT                 0x0012u
#define WM_KEYDOWN              0x0100u
#define WM_KEYUP                0x0101u
#define WM_CHAR                 0x0102u
#define WM_SYSKEYDOWN           0x0104u
#define WM_SYSKEYUP             0x0105u
#define WM_IME_STARTCOMPOSITION 0x010Du
#define WM_IME_ENDCOMPOSITION   0x010Eu
#define WM_IME_COMPOSITION      0x010Fu
#define WM_MOUSEMOVE            0x0200u
#define WM_LBUTTONDOWN          0x0201u
#define WM_LBUTTONUP            0x0202u
#define WM_RBUTTONDOWN          0x0204u
#define WM_RBUTTONUP            0x0205u
#define WM_MBUTTONDOWN          0x0207u
#define WM_MBUTTONUP            0x0208u
#define WM_MOUSEWHEEL           0x020Au
#define WM_MOUSEHWHEEL          0x020Eu
#define WM_POINTERUPDATE        0x0245u
#define WM_POINTERDOWN          0x0246u
#define WM_POINTERUP            0x0247u
#define WM_MOUSELEAVE           0x02A3u
#define WM_DPICHANGED           0x02E0u

// Virtual keys
#define VK_BACK    0x08
#define VK_TAB     0x09
#define VK_RETURN  0x0D
#define VK_SHIFT   0x10
#define VK_CONTROL 0x11
#define VK_MENU    0x12
#define VK_CAPITAL 0x14
#define VK_ESCAPE  0x1B
#define VK_PRIOR   0x21
#define VK_NEXT    0x22
#define VK_END     0x23
#define VK_HOME    0x24
#define VK_LEFT    0x25
#define VK_UP      0x26
#define VK_RIGHT   0x27
#define VK_DOWN    0x28
#define VK_INSERT  0x2D
#define VK_DELETE  0x2E
#define VK_LWIN    0x5B
#define VK_RWIN    0x5C
#define VK_F1      0x70
#define VK_F2      0x71
#define VK_F3      0x72
#define VK_F4      0x73
#define VK_F5      0x74
#define VK_F6      0x75
#define VK_F7      0x76
#define VK_F8      0x77
#define VK_F9      0x78
#define VK_F10     0x79
#define VK_F11     0x7A
#define VK_F12     0x7B

// Exact Win64 struct layouts (verified against Windows SDK)
typedef union _LARGE_INTEGER {
    struct { DWORD LowPart; LONG HighPart; };
    LONGLONG QuadPart;
} LARGE_INTEGER;

typedef struct _CRITICAL_SECTION {
    void *DebugInfo;
    LONG LockCount;
    LONG RecursionCount;
    HANDLE OwningThread;
    HANDLE LockSemaphore;
    ULONG_PTR SpinCount;
} CRITICAL_SECTION, *LPCRITICAL_SECTION;

typedef struct _SRWLOCK { void *Ptr; } SRWLOCK, *PSRWLOCK;
#define SRWLOCK_INIT { 0 }

typedef struct _CONDITION_VARIABLE { void *Ptr; } CONDITION_VARIABLE, *PCONDITION_VARIABLE;
#define CONDITION_VARIABLE_INIT { 0 }

typedef struct _OVERLAPPED {
    ULONG_PTR Internal;
    ULONG_PTR InternalHigh;
    union {
        struct { DWORD Offset; DWORD OffsetHigh; };
        PVOID Pointer;
    };
    HANDLE hEvent;
} OVERLAPPED, *LPOVERLAPPED;

typedef struct _SECURITY_ATTRIBUTES {
    DWORD nLength;
    LPVOID lpSecurityDescriptor;
    BOOL bInheritHandle;
    DWORD _pad;
} SECURITY_ATTRIBUTES, *LPSECURITY_ATTRIBUTES;

typedef struct _STARTUPINFOA {
    DWORD cb;
    LPSTR lpReserved;
    LPSTR lpDesktop;
    LPSTR lpTitle;
    DWORD dwX;
    DWORD dwY;
    DWORD dwXSize;
    DWORD dwYSize;
    DWORD dwXCountChars;
    DWORD dwYCountChars;
    DWORD dwFillAttribute;
    DWORD dwFlags;
    WORD wShowWindow;
    WORD cbReserved2;
    LPBYTE lpReserved2;
    HANDLE hStdInput;
    HANDLE hStdOutput;
    HANDLE hStdError;
} STARTUPINFOA, *LPSTARTUPINFOA;

typedef struct _PROCESS_INFORMATION {
    HANDLE hProcess;
    HANDLE hThread;
    DWORD dwProcessId;
    DWORD dwThreadId;
} PROCESS_INFORMATION, *LPPROCESS_INFORMATION;

typedef struct _SYSTEM_INFO {
    DWORD dwOemId;
    DWORD dwPageSize;
    LPVOID lpMinimumApplicationAddress;
    LPVOID lpMaximumApplicationAddress;
    DWORD_PTR dwActiveProcessorMask;
    DWORD dwNumberOfProcessors;
    DWORD dwProcessorType;
    DWORD dwAllocationGranularity;
    WORD wProcessorLevel;
    WORD wProcessorRevision;
} SYSTEM_INFO, *LPSYSTEM_INFO;

typedef struct _FILETIME {
    DWORD dwLowDateTime;
    DWORD dwHighDateTime;
} FILETIME;

typedef struct _WIN32_FIND_DATAA {
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD dwReserved0;
    DWORD dwReserved1;
    CHAR cFileName[MAX_PATH];
    CHAR cAlternateFileName[14];
    WORD _pad;
} WIN32_FIND_DATAA, *LPWIN32_FIND_DATAA;

typedef struct _EXCEPTION_RECORD {
    DWORD ExceptionCode;
    DWORD ExceptionFlags;
    struct _EXCEPTION_RECORD *ExceptionRecord;
    PVOID ExceptionAddress;
    DWORD NumberParameters;
    DWORD _pad;
    ULONG_PTR ExceptionInformation[15];
} EXCEPTION_RECORD, *PEXCEPTION_RECORD;

typedef struct _EXCEPTION_POINTERS {
    PEXCEPTION_RECORD ExceptionRecord;
    PVOID ContextRecord;
} EXCEPTION_POINTERS, *PEXCEPTION_POINTERS;

typedef LONG (*PVECTORED_EXCEPTION_HANDLER)(PEXCEPTION_POINTERS);

typedef struct tagPOINT { LONG x; LONG y; } POINT, *LPPOINT;
typedef struct tagRECT { LONG left; LONG top; LONG right; LONG bottom; } RECT, *LPRECT;

typedef struct tagWNDCLASSW {
    UINT style;
    WNDPROC lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    HINSTANCE hInstance;
    HICON hIcon;
    HCURSOR hCursor;
    HBRUSH hbrBackground;
    LPCWSTR lpszMenuName;
    LPCWSTR lpszClassName;
} WNDCLASSW;

typedef struct tagMSG {
    HWND hwnd;
    UINT message;
    WPARAM wParam;
    LPARAM lParam;
    DWORD time;
    POINT pt;
    DWORD lPrivate;
} MSG, *LPMSG;

typedef struct tagPAINTSTRUCT {
    HDC hdc;
    BOOL fErase;
    RECT rcPaint;
    BOOL fRestore;
    BOOL fIncUpdate;
    BYTE rgbReserved[32];
} PAINTSTRUCT, *LPPAINTSTRUCT;

typedef struct tagBITMAPINFOHEADER {
    DWORD biSize;
    LONG biWidth;
    LONG biHeight;
    WORD biPlanes;
    WORD biBitCount;
    DWORD biCompression;
    DWORD biSizeImage;
    LONG biXPelsPerMeter;
    LONG biYPelsPerMeter;
    DWORD biClrUsed;
    DWORD biClrImportant;
} BITMAPINFOHEADER;

typedef struct tagRGBQUAD {
    BYTE rgbBlue;
    BYTE rgbGreen;
    BYTE rgbRed;
    BYTE rgbReserved;
} RGBQUAD;

typedef struct tagBITMAPINFO {
    BITMAPINFOHEADER bmiHeader;
    RGBQUAD bmiColors[1];
} BITMAPINFO;

typedef struct tagTRACKMOUSEEVENT {
    DWORD cbSize;
    DWORD dwFlags;
    HWND hwndTrack;
    DWORD dwHoverTime;
    DWORD _pad;
} TRACKMOUSEEVENT, *LPTRACKMOUSEEVENT;

typedef struct tagMONITORINFO {
    DWORD cbSize;
    RECT rcMonitor;
    RECT rcWork;
    DWORD dwFlags;
} MONITORINFO, *LPMONITORINFO;

typedef struct tagWINDOWPLACEMENT {
    UINT length;
    UINT flags;
    UINT showCmd;
    POINT ptMinPosition;
    POINT ptMaxPosition;
    RECT rcNormalPosition;
} WINDOWPLACEMENT;

typedef struct _devicemodeW {
    uint16_t dmDeviceName[32];
    WORD dmSpecVersion;
    WORD dmDriverVersion;
    WORD dmSize;
    WORD dmDriverExtra;
    DWORD dmFields;
    BYTE _opaque[108];
    DWORD dmDisplayFrequency;
    BYTE _tail[32];
} DEVMODEW;

typedef struct tagPOINTER_INFO {
    DWORD pointerType;
    UINT pointerId;
    UINT frameId;
    UINT pointerFlags;
    HANDLE sourceDevice;
    HWND hwndTarget;
    POINT ptPixelLocation;
    POINT ptHimetricLocation;
    POINT ptPixelLocationRaw;
    POINT ptHimetricLocationRaw;
    DWORD dwTime;
    UINT historyCount;
    INT InputData;
    DWORD dwKeyStates;
    UINT64 PerformanceCount;
    INT ButtonChangeType;
    DWORD _pad;
} POINTER_INFO;

typedef struct tagPOINTER_TOUCH_INFO {
    POINTER_INFO pointerInfo;
    UINT touchFlags;
    UINT touchMask;
    RECT rcContact;
    RECT rcContactRaw;
    UINT orientation;
    UINT pressure;
} POINTER_TOUCH_INFO;

typedef struct tagPOINTER_PEN_INFO {
    POINTER_INFO pointerInfo;
    UINT penFlags;
    UINT penMask;
    UINT pressure;
    UINT rotation;
    INT tiltX;
    INT tiltY;
} POINTER_PEN_INFO;

// Interlocked ops (native atomic intrinsics)
static inline LONG InterlockedIncrement(volatile LONG *p) { return __sync_add_and_fetch(p, 1); }
static inline LONG InterlockedDecrement(volatile LONG *p) { return __sync_sub_and_fetch(p, 1); }
static inline LONG InterlockedCompareExchange(volatile LONG *dest, LONG exch, LONG comp) {
    return __sync_val_compare_and_swap(dest, comp, exch);
}

// Kernel32 declarations
void ftlc_InitializeCriticalSection(LPCRITICAL_SECTION cs);
void ftlc_DeleteCriticalSection(LPCRITICAL_SECTION cs);
void ftlc_EnterCriticalSection(LPCRITICAL_SECTION cs);
void ftlc_LeaveCriticalSection(LPCRITICAL_SECTION cs);
void ftlc_AcquireSRWLockExclusive(PSRWLOCK lock);
void ftlc_ReleaseSRWLockExclusive(PSRWLOCK lock);
BOOL ftlc_SleepConditionVariableSRW(PCONDITION_VARIABLE cv, PSRWLOCK lock, DWORD ms, ULONG flags);
void ftlc_WakeConditionVariable(PCONDITION_VARIABLE cv);
void ftlc_WakeAllConditionVariable(PCONDITION_VARIABLE cv);
DWORD ftlc_GetLastError(void);
void ftlc_SetLastError(DWORD err);
BOOL ftlc_CloseHandle(HANDLE h);
HANDLE ftlc_GetStdHandle(DWORD nStdHandle);
DWORD ftlc_GetFileType(HANDLE h);
BOOL ftlc_ReadFile(HANDLE h, LPVOID buf, DWORD n, LPDWORD read, LPOVERLAPPED ov);
BOOL ftlc_WriteFile(HANDLE h, LPCVOID buf, DWORD n, LPDWORD written, LPOVERLAPPED ov);
BOOL ftlc_GetOverlappedResult(HANDLE h, LPOVERLAPPED ov, LPDWORD xfer, BOOL wait);
BOOL ftlc_CancelIoEx(HANDLE h, LPOVERLAPPED ov);
BOOL ftlc_DeviceIoControl(HANDLE h, DWORD code, LPVOID inb, DWORD insz, LPVOID outb, DWORD outsz, LPDWORD ret, LPOVERLAPPED ov);
HANDLE ftlc_CreateEventA(LPSECURITY_ATTRIBUTES sa, BOOL manual, BOOL init, LPCSTR name);
HANDLE ftlc_CreateEventW(LPSECURITY_ATTRIBUTES sa, BOOL manual, BOOL init, LPCWSTR name);
BOOL ftlc_SetEvent(HANDLE h);
BOOL ftlc_ResetEvent(HANDLE h);
DWORD ftlc_WaitForSingleObject(HANDLE h, DWORD ms);
DWORD ftlc_WaitForMultipleObjects(DWORD n, const HANDLE *hs, BOOL all, DWORD ms);
HANDLE ftlc_CreateThread(LPSECURITY_ATTRIBUTES sa, SIZE_T stack, LPTHREAD_START_ROUTINE fn, LPVOID arg, DWORD flags, LPDWORD tid);
DWORD ftlc_GetCurrentThreadId(void);
void ftlc_Sleep(DWORD ms);
BOOL ftlc_SwitchToThread(void);
void ftlc_ExitProcess(UINT code);
DWORD ftlc_GetTickCount(void);
ULONGLONG ftlc_GetTickCount64(void);
BOOL ftlc_QueryPerformanceCounter(LARGE_INTEGER *out);
BOOL ftlc_QueryPerformanceFrequency(LARGE_INTEGER *out);
void ftlc_GetSystemInfo(LPSYSTEM_INFO out);
LPVOID ftlc_VirtualAlloc(LPVOID addr, SIZE_T sz, DWORD type, DWORD prot);
BOOL ftlc_VirtualFree(LPVOID addr, SIZE_T sz, DWORD type);
BOOL ftlc_VirtualProtect(LPVOID addr, SIZE_T sz, DWORD prot, LPDWORD oldp);
HANDLE ftlc_CreateFileA(LPCSTR name, DWORD acc, DWORD share, LPSECURITY_ATTRIBUTES sa, DWORD disp, DWORD flags, HANDLE tmpl);
DWORD ftlc_GetFileAttributesA(LPCSTR name);
HANDLE ftlc_FindFirstFileA(LPCSTR name, LPWIN32_FIND_DATAA fd);
BOOL ftlc_FindNextFileA(HANDLE h, LPWIN32_FIND_DATAA fd);
BOOL ftlc_FindClose(HANDLE h);
HANDLE ftlc_CreateFileMappingW(HANDLE hFile, LPSECURITY_ATTRIBUTES sa, DWORD prot, DWORD maxHi, DWORD maxLo, LPCWSTR name);
LPVOID ftlc_MapViewOfFile(HANDLE hMap, DWORD acc, DWORD offHi, DWORD offLo, SIZE_T bytes);
BOOL ftlc_UnmapViewOfFile(LPCVOID addr);
BOOL ftlc_CreatePipe(HANDLE *r, HANDLE *w, LPSECURITY_ATTRIBUTES sa, DWORD sz);
HANDLE ftlc_CreateNamedPipeA(LPCSTR name, DWORD openMode, DWORD pipeMode, DWORD maxInst, DWORD outBuf, DWORD inBuf, DWORD timeout, LPSECURITY_ATTRIBUTES sa);
BOOL ftlc_ConnectNamedPipe(HANDLE h, LPOVERLAPPED ov);
BOOL ftlc_PeekNamedPipe(HANDLE h, LPVOID buf, DWORD sz, LPDWORD read, LPDWORD avail, LPDWORD left);
BOOL ftlc_SetNamedPipeHandleState(HANDLE h, LPDWORD mode, LPDWORD maxCol, LPDWORD colTo);
BOOL ftlc_SetHandleInformation(HANDLE h, DWORD mask, DWORD flags);
BOOL ftlc_CreateProcessA(LPCSTR app, LPSTR cmd, LPSECURITY_ATTRIBUTES pa, LPSECURITY_ATTRIBUTES ta, BOOL inherit, DWORD flags, LPVOID env, LPCSTR dir, LPSTARTUPINFOA si, LPPROCESS_INFORMATION pi);
BOOL ftlc_TerminateProcess(HANDLE h, UINT code);
DWORD ftlc_GetModuleFileNameA(HMODULE h, LPSTR buf, DWORD sz);
HMODULE ftlc_GetModuleHandleW(LPCWSTR name);
HMODULE ftlc_LoadLibraryA(LPCSTR name);
void *ftlc_GetProcAddress(HMODULE h, LPCSTR name);
PVOID ftlc_AddVectoredExceptionHandler(ULONG first, PVECTORED_EXCEPTION_HANDLER handler);
int ftlc_MultiByteToWideChar(UINT cp, DWORD flags, LPCSTR src, int cbSrc, LPWSTR dst, int cchDst);
int ftlc_WideCharToMultiByte(UINT cp, DWORD flags, LPCWSTR src, int cchSrc, LPSTR dst, int cbDst, LPCSTR defCh, LPBOOL usedDef);

// User32 / Gdi32 / Imm32 declarations
ATOM ftlc_RegisterClassW(const WNDCLASSW *wc);
HWND ftlc_CreateWindowExW(DWORD ex, LPCWSTR cls, LPCWSTR title, DWORD style, int x, int y, int w, int h, HWND parent, HMENU menu, HINSTANCE inst, LPVOID param);
BOOL ftlc_DestroyWindow(HWND hwnd);
BOOL ftlc_ShowWindow(HWND hwnd, int cmd);
BOOL ftlc_UpdateWindow(HWND hwnd);
BOOL ftlc_IsWindow(HWND hwnd);
BOOL ftlc_IsWindowVisible(HWND hwnd);
BOOL ftlc_SetWindowTextW(HWND hwnd, LPCWSTR text);
int ftlc_GetWindowTextW(HWND hwnd, LPWSTR buf, int max);
LRESULT ftlc_DefWindowProcW(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
LRESULT ftlc_SendMessageW(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
BOOL ftlc_PeekMessageW(LPMSG msg, HWND hwnd, UINT min, UINT max, UINT rem);
BOOL ftlc_TranslateMessage(const MSG *msg);
LRESULT ftlc_DispatchMessageW(const MSG *msg);
LONG ftlc_GetWindowLongW(HWND hwnd, int idx);
LONG ftlc_SetWindowLongW(HWND hwnd, int idx, LONG val);
LONG_PTR ftlc_GetWindowLongPtrW(HWND hwnd, int idx);
LONG_PTR ftlc_SetWindowLongPtrW(HWND hwnd, int idx, LONG_PTR val);
BOOL ftlc_GetClientRect(HWND hwnd, LPRECT r);
BOOL ftlc_AdjustWindowRect(LPRECT r, DWORD style, BOOL menu);
BOOL ftlc_ClientToScreen(HWND hwnd, LPPOINT pt);
BOOL ftlc_ScreenToClient(HWND hwnd, LPPOINT pt);
BOOL ftlc_SetWindowPos(HWND hwnd, HWND after, int x, int y, int cx, int cy, UINT flags);
BOOL ftlc_GetWindowPlacement(HWND hwnd, WINDOWPLACEMENT *wp);
BOOL ftlc_SetWindowPlacement(HWND hwnd, const WINDOWPLACEMENT *wp);
HMONITOR ftlc_MonitorFromWindow(HWND hwnd, DWORD flags);
BOOL ftlc_GetMonitorInfoW(HMONITOR mon, LPMONITORINFO mi);
BOOL ftlc_EnumDisplaySettingsW(LPCWSTR dev, DWORD mode, DEVMODEW *dm);
BOOL ftlc_ClipCursor(const RECT *r);
int ftlc_ShowCursor(BOOL show);
BOOL ftlc_SetCursorPos(int x, int y);
HCURSOR ftlc_LoadCursorW(HINSTANCE inst, LPCWSTR name);
BOOL ftlc_TrackMouseEvent(LPTRACKMOUSEEVENT tme);
HDC ftlc_BeginPaint(HWND hwnd, LPPAINTSTRUCT ps);
BOOL ftlc_EndPaint(HWND hwnd, const PAINTSTRUCT *ps);
HDC ftlc_GetDC(HWND hwnd);
int ftlc_ReleaseDC(HWND hwnd, HDC hdc);
int ftlc_FillRect(HDC hdc, const RECT *r, HBRUSH br);
HGDIOBJ ftlc_GetStockObject(int i);
int ftlc_StretchDIBits(HDC hdc, int dx, int dy, int dw, int dh, int sx, int sy, int sw, int sh, const void *bits, const BITMAPINFO *bmi, UINT usage, DWORD rop);
BOOL ftlc_GetPointerInfo(UINT32 id, POINTER_INFO *info);
BOOL ftlc_GetPointerTouchInfo(UINT32 id, POINTER_TOUCH_INFO *info);
BOOL ftlc_GetPointerPenInfo(UINT32 id, POINTER_PEN_INFO *info);
HIMC ftlc_ImmGetContext(HWND hwnd);
BOOL ftlc_ImmReleaseContext(HWND hwnd, HIMC himc);
LONG ftlc_ImmGetCompositionStringW(HIMC himc, DWORD idx, LPVOID buf, DWORD len);

// Map Win32 names to ftlc_* wrappers
#define InitializeCriticalSection ftlc_InitializeCriticalSection
#define DeleteCriticalSection ftlc_DeleteCriticalSection
#define EnterCriticalSection ftlc_EnterCriticalSection
#define LeaveCriticalSection ftlc_LeaveCriticalSection
#define AcquireSRWLockExclusive ftlc_AcquireSRWLockExclusive
#define ReleaseSRWLockExclusive ftlc_ReleaseSRWLockExclusive
#define SleepConditionVariableSRW ftlc_SleepConditionVariableSRW
#define WakeConditionVariable ftlc_WakeConditionVariable
#define WakeAllConditionVariable ftlc_WakeAllConditionVariable
#define GetLastError ftlc_GetLastError
#define SetLastError ftlc_SetLastError
#define CloseHandle ftlc_CloseHandle
#define GetStdHandle ftlc_GetStdHandle
#define GetFileType ftlc_GetFileType
#define ReadFile ftlc_ReadFile
#define WriteFile ftlc_WriteFile
#define GetOverlappedResult ftlc_GetOverlappedResult
#define CancelIoEx ftlc_CancelIoEx
#define DeviceIoControl ftlc_DeviceIoControl
#define CreateEventA ftlc_CreateEventA
#define CreateEventW ftlc_CreateEventW
#define SetEvent ftlc_SetEvent
#define ResetEvent ftlc_ResetEvent
#define WaitForSingleObject ftlc_WaitForSingleObject
#define WaitForMultipleObjects ftlc_WaitForMultipleObjects
#define CreateThread ftlc_CreateThread
#define GetCurrentThreadId ftlc_GetCurrentThreadId
#define Sleep ftlc_Sleep
#define SwitchToThread ftlc_SwitchToThread
#define ExitProcess ftlc_ExitProcess
#define GetTickCount ftlc_GetTickCount
#define GetTickCount64 ftlc_GetTickCount64
#define QueryPerformanceCounter ftlc_QueryPerformanceCounter
#define QueryPerformanceFrequency ftlc_QueryPerformanceFrequency
#define GetSystemInfo ftlc_GetSystemInfo
#define VirtualAlloc ftlc_VirtualAlloc
#define VirtualFree ftlc_VirtualFree
#define VirtualProtect ftlc_VirtualProtect
#define CreateFileA ftlc_CreateFileA
#define GetFileAttributesA ftlc_GetFileAttributesA
#define FindFirstFileA ftlc_FindFirstFileA
#define FindNextFileA ftlc_FindNextFileA
#define FindClose ftlc_FindClose
#define CreateFileMappingW ftlc_CreateFileMappingW
#define MapViewOfFile ftlc_MapViewOfFile
#define UnmapViewOfFile ftlc_UnmapViewOfFile
#define CreatePipe ftlc_CreatePipe
#define CreateNamedPipeA ftlc_CreateNamedPipeA
#define ConnectNamedPipe ftlc_ConnectNamedPipe
#define PeekNamedPipe ftlc_PeekNamedPipe
#define SetNamedPipeHandleState ftlc_SetNamedPipeHandleState
#define SetHandleInformation ftlc_SetHandleInformation
#define CreateProcessA ftlc_CreateProcessA
BOOL ftlc_GetExitCodeProcess(HANDLE h, LPDWORD code);
#define GetExitCodeProcess ftlc_GetExitCodeProcess
#define TerminateProcess ftlc_TerminateProcess
#define GetModuleFileNameA ftlc_GetModuleFileNameA
#define GetModuleHandleW ftlc_GetModuleHandleW
#define LoadLibraryA ftlc_LoadLibraryA
#define GetProcAddress ftlc_GetProcAddress
#define AddVectoredExceptionHandler ftlc_AddVectoredExceptionHandler
#define MultiByteToWideChar ftlc_MultiByteToWideChar
#define WideCharToMultiByte ftlc_WideCharToMultiByte

#define RegisterClassW ftlc_RegisterClassW
#define CreateWindowExW ftlc_CreateWindowExW
#define DestroyWindow ftlc_DestroyWindow
#define ShowWindow ftlc_ShowWindow
#define UpdateWindow ftlc_UpdateWindow
#define IsWindow ftlc_IsWindow
#define IsWindowVisible ftlc_IsWindowVisible
#define SetWindowTextW ftlc_SetWindowTextW
#define GetWindowTextW ftlc_GetWindowTextW
#define DefWindowProcW ftlc_DefWindowProcW
#define SendMessageW ftlc_SendMessageW
#define PeekMessageW ftlc_PeekMessageW
#define TranslateMessage ftlc_TranslateMessage
#define DispatchMessageW ftlc_DispatchMessageW
#define GetWindowLongW ftlc_GetWindowLongW
#define SetWindowLongW ftlc_SetWindowLongW
#define GetWindowLongPtrW ftlc_GetWindowLongPtrW
#define SetWindowLongPtrW ftlc_SetWindowLongPtrW
#define GetClientRect ftlc_GetClientRect
#define AdjustWindowRect ftlc_AdjustWindowRect
#define ClientToScreen ftlc_ClientToScreen
#define ScreenToClient ftlc_ScreenToClient
#define SetWindowPos ftlc_SetWindowPos
#define GetWindowPlacement ftlc_GetWindowPlacement
#define SetWindowPlacement ftlc_SetWindowPlacement
#define MonitorFromWindow ftlc_MonitorFromWindow
#define GetMonitorInfoW ftlc_GetMonitorInfoW
#define EnumDisplaySettingsW ftlc_EnumDisplaySettingsW
#define ClipCursor ftlc_ClipCursor
#define ShowCursor ftlc_ShowCursor
#define SetCursorPos ftlc_SetCursorPos
#define LoadCursorW ftlc_LoadCursorW
#define TrackMouseEvent ftlc_TrackMouseEvent
#define BeginPaint ftlc_BeginPaint
#define EndPaint ftlc_EndPaint
#define GetDC ftlc_GetDC
#define ReleaseDC ftlc_ReleaseDC
#define FillRect ftlc_FillRect
#define GetStockObject ftlc_GetStockObject
#define StretchDIBits ftlc_StretchDIBits
#define GetPointerInfo ftlc_GetPointerInfo
#define GetPointerTouchInfo ftlc_GetPointerTouchInfo
#define GetPointerPenInfo ftlc_GetPointerPenInfo
#define ImmGetContext ftlc_ImmGetContext
#define ImmReleaseContext ftlc_ImmReleaseContext
#define ImmGetCompositionStringW ftlc_ImmGetCompositionStringW

#endif

