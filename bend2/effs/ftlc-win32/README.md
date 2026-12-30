# ftlc-win32: Win32 Shim for Building Bread with FTLC 0.5.4

FTLC 0.5.4 on x64 Windows (`ftlc 0.5.4 (x64-windows, experimental)`) does not ship
Windows SDK headers (`windows.h`, `winsock2.h`, `bcrypt.h`, `io.h`, `direct.h`, etc.),
does not define `_WIN32`, cannot link `.lib` import libraries, uses LP64 (`sizeof(long) == 8`,
4-byte UTF-32 `wchar_t`), uses the System V AMD64 calling convention internally, and encodes
C function pointers as indirect-call table indices rather than raw code addresses.

This folder provides a self-contained, FTLC-only Win32/Winsock2/BCrypt/UCRT shim so
`bread`'s Windows UI host (`windows/bread_win_host.c`) and Bend-generated C
(`app/android_ui.bend`) compile and run natively with FTLC without modifying any source files
or affecting Clang builds.

## How It Works

1. **PEB Bootstrap (`ftlc_win32.c`)**: Walks `gs:[0x60]` (`PEB -> Ldr -> InLoadOrderModuleList`)
   to locate `kernel32.dll`, parses its PE export table for `LoadLibraryA` and `GetProcAddress`,
   then dynamically loads `user32.dll`, `gdi32.dll`, `ws2_32.dll`, `bcrypt.dll`, `imm32.dll`,
   and `ucrtbase.dll` (fallback `msvcrt.dll`).
2. **SysV -> MS x64 Trampoline**: All Win32/Winsock/UCRT calls go through a 14-argument inline
   assembly trampoline (`win64_call`) that aligns `%rsp` to 16 bytes, allocates the 32-byte
   shadow space + stack slots, and passes arguments in `rcx, rdx, r8, r9` + stack.
3. **MS x64 -> SysV Callback Thunks**: `RegisterClassW` (`WNDPROC`), `CreateThread`
   (`LPTHREAD_START_ROUTINE`), and `AddVectoredExceptionHandler` (`PVECTORED_EXCEPTION_HANDLER`)
   wrap C callbacks in `VirtualAlloc` RWX thunks that save/restore `rdi`, `rsi`, and
   `xmm6..xmm15`, translate `rcx/rdx/r8/r9` -> `rdi/rsi/rdx/rcx`, and invoke typed C dispatchers
   whose native addresses are captured via `__builtin_return_address(0)`.
4. **Win64 Struct Layouts & UTF-32 <-> UTF-16**: Structs use fixed-width `int32_t`/`uint32_t`
   for `LONG`/`DWORD` to match LLP64 Win64 layouts. W-variant string APIs convert between FTLC's
   4-byte UTF-32 `wchar_t` and Windows' 2-byte UTF-16.

## Build & Run

```powershell
# Build with FTLC (reusing existing _tmp\bread_win_ui.c with -SkipBend, or regenerating it)
powershell -ExecutionPolicy Bypass -File .\ftlc-win32\build_ftlc.ps1

# Build and launch
powershell -ExecutionPolicy Bypass -File .\ftlc-win32\build_ftlc.ps1 -Run
```

Clang builds (`.\windows\build_win.ps1`) continue to use the real Windows SDK headers unchanged.

## Limitations

- Covers only the Win32/Winsock2/BCrypt/UCRT APIs used by `bread` and Bend's `winposix` / Win32 window backend.
- `GetProcAddress` only wraps `SetProcessDpiAwarenessContext` and `SetProcessDPIAware`; arbitrary dynamic `GetProcAddress` calls returning raw MS x64 pointers cannot be called directly from FTLC SysV C code without a wrapper.
- Callback thunks allocate one `VirtualAlloc` page per registered callback (fine for long-lived window classes/VEH/worker threads; not freed).
- Adds `GetExitCodeProcess`/`STILL_ACTIVE` and `sys/stat.h` (UCRT `struct _stat64` layout, `_fstat64`/`_stat64`) so Bend-generated C for programs such as bplay compiles with `-D_WIN32` and uses the Win32 `WSAPoll` path instead of FTLC's polling `select`.
