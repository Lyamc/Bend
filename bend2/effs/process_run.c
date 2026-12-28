// Process
// =======

#ifndef _WIN32
#include <spawn.h>
#include <sys/wait.h>
#ifdef __APPLE__
#include <limits.h>
#include <sys/event.h>
#include <sys/stat.h>
#else
#include <sys/syscall.h>
#endif

extern char** environ;
#endif

typedef struct {
  char** argv;
  u32 argc;
  char* input;
  u64 input_len;
  char* out;
  char* err;
  u64 out_len;
  u64 err_len;
  u64 out_cap;
  u64 err_cap;
  u32 max;
  u32 timeout;
  u32 status;
  u32 code;
} ProcessCall;

static void process_free(ProcessCall* p) {
  for (u32 i = 0; i < p->argc; i += 1) {
    free(p->argv[i]);
  }
  free(p->argv);
  free(p->input);
  free(p->out);
  free(p->err);
  free(p);
}

static void process_append(ProcessCall* p, bool error, const char* data,
  u64 size) {
  if (size > (u64)p->max - p->out_len - p->err_len) {
    p->code = EFBIG;
    return;
  }
  char** buf = error ? &p->err : &p->out;
  u64* len  = error ? &p->err_len : &p->out_len;
  u64* cap  = error ? &p->err_cap : &p->out_cap;
  u64 need  = *len + size;
  if (need > *cap) {
    u64 next = *cap ? *cap : 4096;
    while (next < need) {
      next *= 2;
    }
    if (next > p->max) {
      next = p->max;
    }
    *buf = io_mem(realloc(*buf, next + 1));
    *cap = next;
  }
  memcpy(*buf + *len, data, size);
  *len = need;
}

#ifndef _WIN32
// A descriptor that polls readable once the child exits.
static int process_exitfd(pid_t child) {
#ifdef __APPLE__
  int kq = kqueue();
  struct kevent ev;
  EV_SET(&ev, child, EVFILT_PROC, EV_ADD | EV_ONESHOT, NOTE_EXIT, 0, NULL);
  if (kq >= 0 && kevent(kq, &ev, 1, NULL, 0, NULL) != 0) {
    close(kq);
    kq = -1;
  }
  return kq;
#elif defined(__linux__) && defined(SYS_pidfd_open) && !defined(__FTLC__)
  return (int)syscall(SYS_pidfd_open, child, 0);
#else
  return -1;
#endif
}

static int process_nonblock(int fd) {
  int flags = fcntl(fd, F_GETFL);
  return flags < 0 ? -1 : fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

static int process_pipe(int fds[2]) {
  if (pipe(fds) != 0) {
    return -1;
  }
  for (int i = 0; i < 2; i += 1) {
    if (fds[i] < 3) {
      int moved = fcntl(fds[i], F_DUPFD, 3);
      if (moved < 0) {
        return -1;
      }
      close(fds[i]);
      fds[i] = moved;
    }
    if (fcntl(fds[i], F_SETFD, FD_CLOEXEC) != 0) {
      return -1;
    }
  }
  return 0;
}

// Spawns argv with no shell. macOS's posix_spawnp reruns a file the kernel
// refuses (ENOEXEC: no #! line) with /bin/sh; Linux's and Bun's answer
// ENOEXEC. So on macOS the PATH search is done here, with posix_spawn and
// the rest of Libc's posix_spawnp: a name with a slash is not searched, an
// empty entry is ".", a candidate too long for the buffer is ENAMETOOLONG
// rather than a skip to another program, and an error from a candidate that
// stat can't see (behind a locked directory, say) moves on, as EACCES from
// one it can does once no later entry runs.
static int process_spawn(pid_t* child, char** argv,
  posix_spawn_file_actions_t* actions, posix_spawnattr_t* attrp) {
#ifdef __APPLE__
  const char* name = argv[0];
  if (strchr(name, '/') != NULL) {
    return posix_spawn(child, name, actions, attrp, argv, environ);
  }
  if (name[0] == 0) {
    return ENOENT;
  }
  const char* path = getenv("PATH");
  int code = ENOENT;
  char full[PATH_MAX];
  for (const char* dir = path != NULL ? path : "/usr/bin:/bin";; ) {
    size_t n = strcspn(dir, ":");
    int len = n == 0 ? snprintf(full, sizeof full, "./%s", name)
      : snprintf(full, sizeof full, "%.*s/%s", (int)n, dir, name);
    if (len < 0 || (size_t)len >= sizeof full) {
      return ENAMETOOLONG;
    }
    int got = posix_spawn(child, full, actions, attrp, argv, environ);
    bool next = got == ENOENT || got == ENOTDIR || got == ELOOP
      || got == ENAMETOOLONG;
    if (got != 0 && got != E2BIG && got != ENOMEM && got != ETXTBSY
      && !next) {
      struct stat st;
      next = stat(full, &st) != 0;
      if (!next && got == EACCES) {
        code = EACCES;
        next = true;
      }
    }
    if (!next) {
      return got;
    }
    if (dir[n] == 0) {
      return code;
    }
    dir += n + 1;
  }
#else
  return posix_spawnp(child, argv[0], actions, attrp, argv, environ);
#endif
}

static void process_call(IoWork* w) {
  ProcessCall* p = (ProcessCall*)w->data;
  int pipes[3][2] = {{-1, -1}, {-1, -1}, {-1, -1}};
  pid_t child = -1;
  int status = 0;
  int exitfd = -1;
  for (int i = 0; i < 3; i += 1) {
    if (process_pipe(pipes[i]) != 0) {
      p->code = errno;
      goto done;
    }
  }
  if (process_nonblock(pipes[0][1]) != 0
    || process_nonblock(pipes[1][0]) != 0
    || process_nonblock(pipes[2][0]) != 0) {
    p->code = errno;
    goto done;
  }
  posix_spawn_file_actions_t actions;
  p->code = posix_spawn_file_actions_init(&actions);
  if (p->code != 0) {
    goto done;
  }
  p->code = posix_spawn_file_actions_adddup2(&actions, pipes[0][0], 0);
  if (p->code == 0) {
    p->code = posix_spawn_file_actions_adddup2(&actions, pipes[1][1], 1);
  }
  if (p->code == 0) {
    p->code = posix_spawn_file_actions_adddup2(&actions, pipes[2][1], 2);
  }
  posix_spawnattr_t attr;
  posix_spawnattr_t* attrp = NULL;
  if (p->code == 0) {
    p->code = posix_spawnattr_init(&attr);
    if (p->code == 0) {
      attrp = &attr;
      sigset_t defaults;
      sigemptyset(&defaults);
      sigaddset(&defaults, SIGPIPE);
      p->code = posix_spawnattr_setsigdefault(&attr, &defaults);
      if (p->code == 0) {
        short flags = POSIX_SPAWN_SETSIGDEF;
#ifdef __APPLE__
        flags |= POSIX_SPAWN_CLOEXEC_DEFAULT;
#endif
        p->code = posix_spawnattr_setflags(&attr, flags);
      }
    }
  }
#if !defined(__APPLE__) && !defined(__ANDROID__) && !defined(__FTLC__)
  if (p->code == 0) {
    p->code = posix_spawn_file_actions_addclosefrom_np(&actions, 3);
  }
#endif
  if (p->code == 0) {
    p->code = process_spawn(&child, p->argv, &actions, attrp);
  }
  if (attrp != NULL) {
    posix_spawnattr_destroy(attrp);
  }
  posix_spawn_file_actions_destroy(&actions);
  if (p->code != 0) {
    child = -1;
    goto done;
  }
  close(pipes[0][0]); pipes[0][0] = -1;
  close(pipes[1][1]); pipes[1][1] = -1;
  close(pipes[2][1]); pipes[2][1] = -1;
  if (p->input_len == 0) {
    close(pipes[0][1]); pipes[0][1] = -1;
  }
  exitfd = process_exitfd(child);
  u64 deadline = io_tick() + (u64)p->timeout * 1000000ull;
  u64 written  = 0;
  while (p->code == 0) {
    bool reading = pipes[1][0] >= 0 || pipes[2][0] >= 0;
    pid_t got = reading ? 0 : waitpid(child, &status, WNOHANG);
    if (got == child) {
      child = -1;
      break;
    }
    if (got < 0 && errno != EINTR) {
      p->code = errno;
      break;
    }
    u64 now = io_tick();
    if (now >= deadline) {
      p->code = ETIMEDOUT;
      break;
    }
    struct pollfd fds[4] = {
      {pipes[0][1], POLLOUT, 0},
      {pipes[1][0], POLLIN, 0},
      {pipes[2][0], POLLIN, 0},
      {reading ? -1 : exitfd, POLLIN, 0}
    };
    u64 left = (deadline - now + 999999ull) / 1000000ull;
    u64 most = reading || exitfd >= 0 ? 1000000 : 50;
    int ready = poll(fds, 4, (int)(left > most ? most : left));
    if (ready < 0) {
      if (errno == EINTR) {
        continue;
      }
      p->code = errno;
      break;
    }
    for (int i = 0; i < 3 && p->code == 0; i += 1) {
      if (fds[i].revents == 0) {
        continue;
      }
      if (i == 0) {
        u64 remain = p->input_len - written;
        size_t size = remain < 8192 ? (size_t)remain : 8192;
        ssize_t n = write(pipes[0][1], p->input + written, size);
        if (n > 0) {
          written += (u64)n;
        } else if (n < 0 && errno != EAGAIN && errno != EINTR
          && errno != EPIPE) {
          p->code = errno;
        }
        if (written == p->input_len || (n < 0 && errno == EPIPE)) {
          close(pipes[0][1]); pipes[0][1] = -1;
        }
      } else {
        char buf[8192];
        ssize_t n = read(pipes[i][0], buf, sizeof buf);
        if (n > 0) {
          process_append(p, i == 2, buf, (u64)n);
        } else if (n == 0) {
          close(pipes[i][0]); pipes[i][0] = -1;
        } else if (errno != EAGAIN && errno != EINTR) {
          p->code = errno;
        }
      }
    }
  }
  if (child >= 0) {
    if (p->code != 0) {
      kill(child, SIGKILL);
    }
    while (waitpid(child, &status, 0) < 0 && errno == EINTR) {
    }
  }
  if (p->code == 0) {
    p->status = WIFEXITED(status) ? (u32)WEXITSTATUS(status)
      : WIFSIGNALED(status) ? 128 + (u32)WTERMSIG(status) : 1;
  }
done:
  if (exitfd >= 0) {
    close(exitfd);
  }
  for (int i = 0; i < 3; i += 1) {
    for (int j = 0; j < 2; j += 1) {
      if (pipes[i][j] >= 0) {
        close(pipes[i][j]);
      }
    }
  }
}

#endif

#ifdef _WIN32

// CreateProcess, no shell. A thread writes stdin so a full pipe cannot
// stall the reads. A timeout terminates the process.
static char* process_quote(char** buf, u64* n, u64* cap, const char* s) {
  u64 need = *n + 3;
  for (const char* c = s; *c != 0; c += 1) {
    need += *c == '"' || *c == '\\' ? 2 : 1;
  }
  if (need > *cap) {
    while (*cap < need) {
      *cap = *cap ? *cap * 2 : 64;
    }
    *buf = io_mem(realloc(*buf, *cap));
  }
  bool quote = s[0] == 0;
  for (const char* c = s; *c != 0 && !quote; c += 1) {
    quote = *c == ' ' || *c == '\t' || *c == '"';
  }
  if (quote) {
    (*buf)[(*n)++] = '"';
  }
  u32 slash = 0;
  for (const char* c = s; *c != 0; c += 1) {
    if (*c == '\\') {
      slash += 1;
      continue;
    }
    if (*c == '"') {
      for (u32 i = 0; i < slash * 2 + 1; i += 1) {
        (*buf)[(*n)++] = '\\';
      }
      slash = 0;
      (*buf)[(*n)++] = '"';
      continue;
    }
    while (slash > 0) {
      (*buf)[(*n)++] = '\\';
      slash -= 1;
    }
    (*buf)[(*n)++] = *c;
  }
  while (slash > 0) {
    (*buf)[(*n)++] = quote ? '\\' : '\\';
    if (quote) {
      (*buf)[(*n)++] = '\\';
    }
    slash -= 1;
  }
  if (quote) {
    (*buf)[(*n)++] = '"';
  }
  return *buf;
}

typedef struct {
  HANDLE h;
  const char* p;
  u64 n;
} ProcessWrite;

static DWORD WINAPI process_write(LPVOID arg) {
  ProcessWrite* w = arg;
  for (u64 at = 0; at < w->n;) {
    DWORD k = 0;
    DWORD m = w->n - at > 65536 ? 65536 : (DWORD)(w->n - at);
    if (!WriteFile(w->h, w->p + at, m, &k, NULL) || k == 0) {
      break;
    }
    at += k;
  }
  CloseHandle(w->h);
  return 0;
}

// A leading slash is a POSIX path. CreateProcess turns it into a
// drive-root or UNC name and can block on the network, so it is ENOENT.
static int process_local(const char* s) {
  return s != NULL && s[0] != 0 && s[0] != '/'
    && !(s[0] == '\\' && s[1] == '\\');
}

static void process_drain(ProcessCall* p, HANDLE rd, bool error) {
  for (;;) {
    char buf[8192];
    DWORD avail = 0;
    DWORD n = 0;
    if (!PeekNamedPipe(rd, NULL, 0, NULL, &avail, NULL) || avail == 0) {
      return;
    }
    if (!ReadFile(rd, buf, avail > sizeof buf ? sizeof buf : avail, &n, NULL)
      || n == 0) {
      return;
    }
    process_append(p, error, buf, n);
  }
}

static void process_call(IoWork* w) {
  ProcessCall* p = (ProcessCall*)w->data;
  HANDLE in[2] = { NULL, NULL };
  HANDLE out[2] = { NULL, NULL };
  HANDLE err[2] = { NULL, NULL };
  HANDLE thread = NULL;
  PROCESS_INFORMATION pi;
  STARTUPINFOA si;
  ProcessWrite wr = { NULL, NULL, 0 };
  bool open_out = true;
  bool open_err = true;
  char* cmd = NULL;
  memset(&pi, 0, sizeof pi);
  memset(&si, 0, sizeof si);
  if (!process_local(p->argv[0])) {
    p->code = ENOENT;
    return;
  }
  ULONGLONG deadline = GetTickCount64() + (p->timeout == 0 ? 0 : p->timeout);
  u64 cap = 64;
  u64 len = 0;
  cmd = io_mem(malloc(cap));
  SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, TRUE };
  for (u32 i = 0; i < p->argc; i += 1) {
    if (i != 0) {
      if (len + 1 >= cap) {
        cap *= 2;
        cmd = io_mem(realloc(cmd, cap));
      }
      cmd[len++] = ' ';
    }
    process_quote(&cmd, &len, &cap, p->argv[i]);
  }
  cmd[len] = 0;
  if (len >= 32768) {
    p->code = E2BIG;
    goto done;
  }
  if (GetTickCount64() >= deadline) {
    p->code = 110;
    goto done;
  }
  if (!CreatePipe(&in[0], &in[1], &sa, 0)
    || !CreatePipe(&out[0], &out[1], &sa, 0)
    || !CreatePipe(&err[0], &err[1], &sa, 0)) {
    p->code = EIO;
    goto done;
  }
  SetHandleInformation(in[1], HANDLE_FLAG_INHERIT, 0);
  SetHandleInformation(out[0], HANDLE_FLAG_INHERIT, 0);
  SetHandleInformation(err[0], HANDLE_FLAG_INHERIT, 0);
  si.cb = sizeof si;
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdInput = in[0];
  si.hStdOutput = out[1];
  si.hStdError = err[1];
  if (!CreateProcessA(NULL, cmd, NULL, NULL, TRUE, CREATE_NO_WINDOW, NULL,
    NULL, &si, &pi)) {
    DWORD e = GetLastError();
    p->code = e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND
      ? ENOENT : EIO;
    goto done;
  }
  CloseHandle(in[0]); in[0] = NULL;
  CloseHandle(out[1]); out[1] = NULL;
  CloseHandle(err[1]); err[1] = NULL;
  if (p->input_len == 0) {
    CloseHandle(in[1]); in[1] = NULL;
  } else {
    wr.h = in[1];
    wr.p = p->input;
    wr.n = p->input_len;
    thread = CreateThread(NULL, 0, process_write, &wr, 0, NULL);
    in[1] = NULL;
    if (thread == NULL) {
      CloseHandle(wr.h);
      p->code = EIO;
    }
  }
  while (p->code == 0 && GetTickCount64() < deadline && (open_out || open_err
    || (pi.hProcess != NULL && WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT))) {
    HANDLE rd[2] = { out[0], err[0] };
    bool* live[2] = { &open_out, &open_err };
    bool got = false;
    for (int i = 0; i < 2; i += 1) {
      if (!*live[i] || rd[i] == NULL) {
        continue;
      }
      char buf[8192];
      DWORD n = 0;
      DWORD avail = 0;
      if (!PeekNamedPipe(rd[i], NULL, 0, NULL, &avail, NULL)) {
        *live[i] = false;
        continue;
      }
      if (avail == 0) {
        continue;
      }
      if (!ReadFile(rd[i], buf, avail > sizeof buf ? sizeof buf : avail, &n, NULL)
        || n == 0) {
        *live[i] = false;
        continue;
      }
      process_append(p, i == 1, buf, n);
      got = true;
    }
    if (!got && pi.hProcess != NULL) {
      ULONGLONG now = GetTickCount64();
      DWORD slice = now >= deadline ? 0
        : (DWORD)((deadline - now) > 20 ? 20 : deadline - now);
      WaitForSingleObject(pi.hProcess, slice);
    }
  }
  if (open_out && out[0] != NULL) {
    process_drain(p, out[0], false);
  }
  if (open_err && err[0] != NULL) {
    process_drain(p, err[0], true);
  }
  if (pi.hProcess != NULL) {
    DWORD status = STILL_ACTIVE;
    BOOL ran = GetExitCodeProcess(pi.hProcess, &status);
    if (ran && status != STILL_ACTIVE) {
      if (p->code == 0) {
        p->status = status;
      }
    } else if (p->code == 0) {
      p->code = 110;
      TerminateProcess(pi.hProcess, 1);
    }
  } else if (p->code == 0) {
    p->code = EIO;
  }
done:
  free(cmd);
  if (thread != NULL) {
    WaitForSingleObject(thread, 2000);
    CloseHandle(thread);
  }
  HANDLE all[] = { in[0], in[1], out[0], out[1], err[0], err[1],
    pi.hProcess, pi.hThread };
  for (u32 i = 0; i < sizeof all / sizeof *all; i += 1) {
    if (all[i] != NULL) {
      CloseHandle(all[i]);
    }
  }
}

#endif

static Term process_pack(Env e, IoWork* w) {
  ProcessCall* p = (ProcessCall*)w->data;
  Term result;
  if (p->code != 0) {
    result = io_fail(e, p->code, NULL);
  } else {
    Term out = io_str(e, p->out == NULL ? "" : p->out, p->out_len);
    Term err = io_str(e, p->err == NULL ? "" : p->err, p->err_len);
    result = io_done(e, io_tup(e, p->status, io_tup(e, out, err)));
  }
  process_free(p);
  return result;
}

Term process_run_run(Env e, Term* f, IoWork* w) {
  ProcessCall* p = io_mem(calloc(1, sizeof(ProcessCall)));
  u64 len = 0;
  char* command = io_cstr(e, f[0], &len);
  p->code = io_nul(command, len) ? EINVAL : 0;
  u32 capacity = 8;
  p->argv = io_mem(calloc(capacity, sizeof(char*)));
  p->argv[p->argc++] = command;
  Term xs = f[1];
  while (term_aux(xs) == CID(Con)) {
    Term pair[2];
    spare_free(e, cls_fit(2), ctr_take(e, xs, 2, pair));
    char* arg = io_cstr(e, pair[0], &len);
    if (io_nul(arg, len)) {
      p->code = EINVAL;
    }
    if (p->argc + 1 >= capacity) {
      capacity *= 2;
      p->argv = io_mem(realloc(p->argv, capacity * sizeof(char*)));
    }
    p->argv[p->argc++] = arg;
    xs = pair[1];
  }
  p->argv[p->argc] = NULL;
  p->input = io_cstr(e, f[2], &p->input_len);
  p->max = (u32)f[3];
  p->timeout = (u32)f[4];
  if (p->max == 0 || p->timeout == 0) {
    p->code = EINVAL;
  }
  w->data = (char*)p;
  if (p->code != 0) {
    return process_pack(e, w);
  }
  io_sync();
  return io_work(w, process_call, process_pack);
}

static void __attribute__((constructor)) process_run_use(void) {
  io_eff(CID(Process.run), process_run_run);
}
