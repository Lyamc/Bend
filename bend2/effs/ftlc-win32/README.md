# ftlc-win32: Win32 Shim for Building Bend Programs with FTLC 0.5.8+

FTLC on x64 Windows (`ftlc 0.5.11 (x64-windows, experimental)`) does not ship
Windows SDK headers (`windows.h`, `winsock2.h`, `bcrypt.h`, `io.h`, `direct.h`, etc.),
does not define `_WIN32`, uses LP64 (`sizeof(long) == 8`, 4-byte UTF-32 `wchar_t`),
and polls non-blockingly with a sleep loop when `poll()`/`select()` mixes a wake pipe
with sockets (see `rysana-os/ftlc#79`, `#782`, `#2443`).

This folder provides a self-contained, FTLC-only Win32/Winsock2/BCrypt/UCRT shim so
Bend-generated C (networking, GUI windows, process/file I/O) compiles and runs natively
with FTLC without modifying any source files or affecting Clang builds.

## How It Works

1. **Lazy `dlopen` / `dlsym` Loading (`ftlc_win32.c`)**: Uses FTLC 0.5.8+'s native
   `<dlfcn.h>` (`dlopen` / `dlsym`) to lazily load `kernel32.dll`, `user32.dll`,
   `gdi32.dll`, `imm32.dll`, `ws2_32.dll`, `bcrypt.dll`, and `ucrtbase.dll`
   (fallback `msvcrt.dll`) on first use per subsystem, with FTLC's built-in
   SysV <-> MS x64 call bridging.
2. **Native Callback Bridging**: `RegisterClassW` (`WNDPROC`), `CreateThread`
   (`LPTHREAD_START_ROUTINE`), and `AddVectoredExceptionHandler`
   (`PVECTORED_EXCEPTION_HANDLER`) convert FTLC function pointers with
   `__builtin_ftl_callback`.
3. **Win64 Struct Layouts & UTF-32 <-> UTF-16**: Structs use fixed-width `int32_t`/`uint32_t`
   for `LONG`/`DWORD` to match LLP64 Win64 layouts. W-variant string APIs convert between
   FTLC's 4-byte UTF-32 `wchar_t` and Windows' 2-byte UTF-16.
4. **CRT & `errno` Translation**: Translates Linux-numbered `O_*` flags and copies UCRT
   `errno` into FTLC's `errno` after failing CRT calls.

Clang builds continue to use the real Windows SDK headers unchanged.

## Limitations

- Requires FTLC 0.5.8+ (`<dlfcn.h>` and `__builtin_ftl_callback` on Windows x64).
- Covers only the Win32/Winsock2/BCrypt/UCRT APIs used by Bend's `winposix` and Win32 window backend.
