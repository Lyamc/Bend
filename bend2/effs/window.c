// Window
// ======

// All window effects share this source; each entry is present only when
// its effect is reachable.
#ifdef _WIN32
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#endif

// An event: its constructor's id, then its fields as the compiler lays
// them out (a Tool inline, as its tag and five words).
#define WIN_EV 13

// a Press's words
enum { WIN_TAG = 2, WIN_BUTTON = 11, WIN_DOWN = 12 };

// A Tool's tag
enum { WIN_MOUSE, WIN_FINGER, WIN_PEN };

typedef struct {
  u32 tag;
  f32 v[5];
} WinTool;

// A window's events since its last frame, and what they leave held: per pointer id (the mouse 0, the
// others 1 to 15) its system name and buttons down, the ids live (the
// mouse while over the window), the keys down and the focus.
typedef struct {
  u32*  evs;
  u32   n;
  u32   cap;
  u64   name[16];
  u32   down[16];
  u32   live;
  u32   keys[32];
  u32   nk;
  bool  focus;
} WinQueue;

#ifdef __OBJC__

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

#elif defined(__linux__) && !defined(__ANDROID__)

#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <dlfcn.h>
#include <limits.h>
#include <langinfo.h>
#include <locale.h>

#ifdef CID(Window.fullscreen)
// XRender is loaded at run time, like RandR below: only Xlib headers are needed.
typedef struct {
  XID id;
  int type, depth;
  struct {
    short red, redMask, green, greenMask, blue, blueMask, alpha, alphaMask;
  } direct;
  Colormap colormap;
} BendRenderFormat;

typedef struct {
  int repeat;
  XID alpha_map;
  int alpha_x_origin, alpha_y_origin, clip_x_origin, clip_y_origin;
  Pixmap clip_mask;
  Bool graphics_exposures;
  int subwindow_mode, poly_edge, poly_mode;
  Atom dither;
  Bool component_alpha;
} BendRenderAttrs;

typedef struct {
  int matrix[3][3];
} BendRenderTransform;

enum {
  BEND_RENDER_SRC = 1,
  BEND_RENDER_REPEAT = 1,
  BEND_RENDER_PAD = 2
};
#endif

// XInput2's names and types, as XI2.h and XInput2.h have them (a build
// needs no libxi-dev). Device and leave (its mode at flags) events share
// the head.
#define XIAllDevices          0
#define XIAllMasterDevices    1
#define XI_ButtonPress        4
#define XI_ButtonRelease      5
#define XI_Motion             6
#define XI_Leave              8
#define XI_HierarchyChanged   11
#define XI_TouchBegin         18
#define XI_TouchUpdate        19
#define XI_TouchEnd           20
#define XIValuatorClass       2
#define XITouchClass          8
#define XIDirectTouch         1
#define XINotifyPassiveGrab   4
#define XISetMask(ptr, event) \
  (((unsigned char*)(ptr))[(event) >> 3] |= (1 << ((event) & 7)))

typedef struct {
  int            deviceid;
  int            mask_len;
  unsigned char* mask;
} WinXIMask;

typedef struct {
  int            type;
  unsigned long  serial;
  Bool           send_event;
  Display*       display;
  int            extension;
  int            evtype;
  Time           time;
  int            deviceid;
  int            sourceid;
  int            detail;
  Window         root;
  Window         event;
  Window         child;
  double         root_x;
  double         root_y;
  double         event_x;
  double         event_y;
} WinXIHead;

typedef struct {
  int            len;
  unsigned char* mask;
} WinXIBits;

typedef struct {
  int            len;
  unsigned char* mask;
  double*        values;
} WinXIVals;

typedef struct {
  WinXIHead      h;
  int            flags;
  WinXIBits      buttons;
  WinXIVals      vals;
} WinXIEvent;

// A device's class: a valuator's, whose number stands at a touch class's
// mode.
typedef struct {
  int            type;
  int            sourceid;
  int            number;
  Atom           label;
  double         min, max, value;
} WinXIClass;

typedef struct {
  int            deviceid;
  char*          name;
  int            use, attachment;
  Bool           enabled;
  int            num_classes;
  WinXIClass**   classes;
} WinXIDevice;

// A device met: its tool (a pen's contact is button 5 at its eraser),
// each axis's valuator (-1: none), range and last value (events carry only
// changes), and a touch screen's pixels per unit of position.
enum { WIN_FORCE, WIN_TILT_X, WIN_TILT_Y, WIN_MAJOR, WIN_MINOR, WIN_AXES };

typedef struct {
  int    id;
  u32    tool;
  bool   eraser;
  int    ax[WIN_AXES];
  double lo[WIN_AXES], hi[WIN_AXES], at[WIN_AXES];
  double px;
} WinDev;

// The X11 window: its own connection (so its queue holds only its
// events), its input method and context (NULL if none opened), the
// time and code of the last key the method took, the frame's image and
// the window's size, its events, its pointer grab and warp baseline, the
// display's refresh period in ns, XInput2's opcode (0 if none) and the
// devices met.
typedef struct {
  Display* dpy;
  Window   win;
  XIM      im;
  XIC      ic;
  Time     kt;
  u32      kc;
  Atom     del;
#ifdef CID(Window.fullscreen)
  Atom     state;
  Atom     full;
  bool     full_supported;
  bool     mapped;
  bool     full_sent;
  u64      full_due;
  Pixmap   pix;
  XID      source;
  XID      target;
  u32      vx, vy, vw, vh;
  f32      sx, sy;
  bool     full_now;
  bool     full_want;
  bool     full_wait;
#endif
  XImage*  img;
  u32      width;
  u32      height;
  WinQueue q;
  u32      grab;
  unsigned long warp_serial, warp_floor;
  int      mouse_x, mouse_y;
  u64      period;
  int      xi;
  u32      nd;
  WinDev   devs[8];
} BendWin;

// A grab or resize changes the basis; an ordinary recenter preserves queued input.
static void window_warp(BendWin* win, int x, int y, bool reset) {
  if (!reset && win->warp_serial) {
    return;
  }
  win->warp_serial = NextRequest(win->dpy);
  if (reset) {
    win->warp_floor = win->warp_serial;
    win->mouse_x = x;
    win->mouse_y = y;
  }
  XWarpPointer(win->dpy, None, win->win, 0, 0, 0, 0, x, y);
}

static void window_hints(BendWin* win, bool on) {
  u32 w = win->img->width, h = win->img->height;
  XSizeHints hints = { .flags = PMinSize | PMaxSize, .min_width = w,
    .min_height = h, .max_width = w, .max_height = h };
  if (on) {
    hints.flags = PMinSize;
    hints.min_width = hints.min_height = 1;
  }
  XSetWMNormalHints(win->dpy, win->win, &hints);
}

#ifdef CID(Window.fullscreen)
static struct {
  bool tried;
  BendRenderFormat* (*format)(Display*, Visual*);
  XID (*create)(Display*, Drawable, BendRenderFormat*, unsigned long,
    const BendRenderAttrs*);
  void (*destroy)(Display*, XID);
  void (*transform)(Display*, XID, BendRenderTransform*);
  void (*filter)(Display*, XID, const char*, int*, int);
  void (*composite)(Display*, int, XID, XID, XID,
    int, int, int, int, int, int, unsigned int, unsigned int);
} window_render;

static bool window_renderer(Display* dpy) {
  if (!window_render.tried) {
    window_render.tried = true;
    void* lib = dlopen("libXrender.so.1", RTLD_LAZY | RTLD_LOCAL);
    if (lib != NULL) {
      window_render.format = (__typeof__(window_render.format))dlsym(lib, "XRenderFindVisualFormat");
      window_render.create = (__typeof__(window_render.create))dlsym(lib, "XRenderCreatePicture");
      window_render.destroy = (__typeof__(window_render.destroy))dlsym(lib, "XRenderFreePicture");
      window_render.transform = (__typeof__(window_render.transform))dlsym(lib, "XRenderSetPictureTransform");
      window_render.filter = (__typeof__(window_render.filter))dlsym(lib, "XRenderSetPictureFilter");
      window_render.composite = (__typeof__(window_render.composite))dlsym(lib, "XRenderComposite");
    }
  }
  int op, ev, er;
  return window_render.format && window_render.create && window_render.destroy
    && window_render.transform && window_render.filter && window_render.composite
    && XQueryExtension(dpy, "RENDER", &op, &ev, &er);
}

static bool window_has_value(Display* dpy, Window at, Atom property, Atom kind,
  unsigned long value) {
  Atom type;
  int format;
  unsigned long n, rest;
  unsigned char* data = NULL;
  bool found = false;
  if (XGetWindowProperty(dpy, at, property, 0, INT_MAX, False, kind,
    &type, &format, &n, &rest, &data) == Success && type == kind && format == 32) {
    for (unsigned long i = 0; i < n; ++i) {
      found |= ((unsigned long*)data)[i] == value;
    }
  }
  XFree(data);
  return found;
}

static void window_viewport(BendWin* win) {
  u32 w = win->img->width, h = win->img->height;
  u32 vw = w, vh = h;
  bool full = win->full_now && win->source;
  if (full) {
    if ((u64)win->width * h <= (u64)win->height * w) {
      vw = win->width;
      vh = (u64)h * vw / w;
      vh = vh ? vh : 1;
    } else {
      vh = win->height;
      vw = (u64)w * vh / h;
      vw = vw ? vw : 1;
    }
  }
  win->vx = full ? (win->width - vw) / 2 : 0;
  win->vy = full ? (win->height - vh) / 2 : 0;
  win->vw = vw;
  win->vh = vh;
  win->sx = (f32)w / vw;
  win->sy = (f32)h / vh;
  if (full) {
    BendRenderTransform transform = {{{ (int)((double)w / vw * 65536), 0, 0 },
      { 0, (int)((double)h / vh * 65536), 0 }, { 0, 0, 65536 }}};
    window_render.transform(win->dpy, win->source, &transform);
    XClearWindow(win->dpy, win->win);
  }
}

static bool window_surface(BendWin* win) {
  if (win->source) {
    return true;
  }
  if (!win->full_supported) {
    return false;
  }
  Display* dpy = win->dpy;
  int scr = DefaultScreen(dpy);
  BendRenderFormat* format = window_render.format(dpy, DefaultVisual(dpy, scr));
  if (format == NULL) {
    win->full_supported = false;
    return false;
  }
  win->pix = XCreatePixmap(dpy, win->win, win->img->width, win->img->height,
    DefaultDepth(dpy, scr));
  BendRenderAttrs attrs = { .repeat = BEND_RENDER_PAD };
  win->source = window_render.create(dpy, win->pix, format, BEND_RENDER_REPEAT, &attrs);
  win->target = window_render.create(dpy, win->win, format, 0, NULL);
  window_render.filter(dpy, win->source, "nearest", NULL, 0);
  return true;
}

static void window_full_request(BendWin* win) {
  if (!win->full_wait || !win->mapped) {
    return;
  }
  XEvent ev = { 0 };
  ev.xclient.type = ClientMessage;
  ev.xclient.window = win->win;
  ev.xclient.message_type = win->state;
  ev.xclient.format = 32;
  ev.xclient.data.l[0] = win->full_want ? 1 : 0;
  ev.xclient.data.l[1] = win->full;
  ev.xclient.data.l[3] = 1;
  XSendEvent(win->dpy, DefaultRootWindow(win->dpy), False,
    SubstructureRedirectMask | SubstructureNotifyMask, &ev);
  win->full_sent = true;
  win->full_due = io_tick() + 5000000000ull;
  XFlush(win->dpy);
}
#endif

// Names the window in UTF-8: _NET_WM_NAME, which window managers show,
// and WM_NAME, which XStoreName types Latin-1, for those that read only it.
static inline void window_x_title(Display* dpy, Window w, const char* text,
  u64 n) {
  XStoreName(dpy, w, text);
  XChangeProperty(dpy, w, XInternAtom(dpy, "_NET_WM_NAME", False),
    XInternAtom(dpy, "UTF8_STRING", False), 8, PropModeReplace,
    (const unsigned char*)text, (int)n);
}

#elif defined(__ANDROID__)

// Android window: there is no window to open from a plain binary. The app
// that loads this code (a JNI library, not a standalone executable) owns a
// Surface; it hands the ANativeWindow to bend_win_attach and forwards its
// input to bend_win_touch / bend_win_key / bend_win_focus. The Bend side
// draws at the image size it asked Window.open for, and the window scales
// that into the surface, letterboxed.
#include <android/native_window.h>
#include <pthread.h>

typedef struct {
  ANativeWindow* win;
  u32 width, height;   // the surface
  u32 iw, ih;          // the image
  u32* pix;
  WinQueue q;
  u64 period;
  u32 grab;
  int vx, vy, vw, vh;
  f32 sx, sy;
} BendWin;

// what the app forwarded, kept until the next frame moves it into q
enum { WIN_H_TOUCH, WIN_H_KEY, WIN_H_TEXT, WIN_H_FOCUS, WIN_H_CLOSE };

typedef struct {
  u32 kind;
  u32 id;        // the pointer id
  u32 action;    // 0 down, 1 move, 2 up, 3 cancel
  u32 code;      // a key code
  bool down;
  f32 x, y, pressure;
  char text[17];
} WinHostEv;

#define WIN_HOST_MAX 256

static pthread_mutex_t window_lock = PTHREAD_MUTEX_INITIALIZER;
static ANativeWindow* window_surface = NULL;
static BendWin* window_live = NULL;
static WinHostEv window_host[WIN_HOST_MAX];
static u32 window_host_n = 0;

// The surface the hosting app hands over. It keeps one reference: the app
// must not release it after the call (window_close releases it).
void bend_win_attach(ANativeWindow* w) {
  pthread_mutex_lock(&window_lock);
  if (window_surface != NULL) {
    ANativeWindow_release(window_surface);
  }
  window_surface = w;
  pthread_mutex_unlock(&window_lock);
}

// The app's surface is going away (its Activity is stopping).
void bend_win_detach(void) {
  pthread_mutex_lock(&window_lock);
  if (window_surface != NULL) {
    ANativeWindow_release(window_surface);
    window_surface = NULL;
  }
  pthread_mutex_unlock(&window_lock);
}

static WinHostEv* window_host_slot(void) {
  if (window_host_n >= WIN_HOST_MAX) {
    return NULL;
  }
  WinHostEv* h = &window_host[window_host_n];
  window_host_n += 1;
  memset(h, 0, sizeof *h);
  return h;
}

// A touch or pen point from the app, in surface pixels.
void bend_win_touch(u32 id, u32 action, f32 x, f32 y, f32 pressure) {
  pthread_mutex_lock(&window_lock);
  WinHostEv* h = window_host_slot();
  if (h != NULL) {
    h->kind = WIN_H_TOUCH;
    h->id = id;
    h->action = action;
    h->x = x;
    h->y = y;
    h->pressure = pressure;
  }
  pthread_mutex_unlock(&window_lock);
}

void bend_win_key(u32 code, bool down) {
  pthread_mutex_lock(&window_lock);
  WinHostEv* h = window_host_slot();
  if (h != NULL) {
    h->kind = WIN_H_KEY;
    h->code = code;
    h->down = down;
  }
  pthread_mutex_unlock(&window_lock);
}

// Committed UTF-8 text (a soft keyboard's result), at most 16 bytes.
void bend_win_text(const char* s) {
  pthread_mutex_lock(&window_lock);
  WinHostEv* h = window_host_slot();
  if (h != NULL) {
    h->kind = WIN_H_TEXT;
    strncpy(h->text, s, 16);
    h->text[16] = 0;
  }
  pthread_mutex_unlock(&window_lock);
}

void bend_win_focus(bool on) {
  pthread_mutex_lock(&window_lock);
  WinHostEv* h = window_host_slot();
  if (h != NULL) {
    h->kind = WIN_H_FOCUS;
    h->down = on;
  }
  pthread_mutex_unlock(&window_lock);
}

void bend_win_close(void) {
  pthread_mutex_lock(&window_lock);
  WinHostEv* h = window_host_slot();
  if (h != NULL) {
    h->kind = WIN_H_CLOSE;
  }
  pthread_mutex_unlock(&window_lock);
}

static u64 window_period(void) {
  return 16666667;
}

// the image letterboxed into the surface
static void window_view(BendWin* win) {
  u32 cw = win->width ? win->width : win->iw;
  u32 ch = win->height ? win->height : win->ih;
  u32 vw = cw;
  u32 vh = ch;
  if ((u64)cw * win->ih <= (u64)ch * win->iw) {
    vw = cw;
    vh = win->iw ? (u32)((u64)win->ih * vw / win->iw) : 1;
  } else {
    vh = ch;
    vw = win->ih ? (u32)((u64)win->iw * vh / win->ih) : 1;
  }
  if (vw == 0) vw = 1;
  if (vh == 0) vh = 1;
  win->vw = (int)vw;
  win->vh = (int)vh;
  win->vx = (int)(cw - vw) / 2;
  win->vy = (int)(ch - vh) / 2;
  win->sx = (f32)win->iw / (f32)vw;
  win->sy = (f32)win->ih / (f32)vh;
}

#elif defined(_WIN32)

// Win32 window: a fixed client area, or a letterboxed fullscreen popup.
// Events use the same queue as X11 (Key, Text, Press, Move, Look, Scroll,
// Focus, Leave, Close).
typedef struct {
  HWND     hwnd;
  u32      width;
  u32      height;
  u32*     pix;
  WinQueue q;
  u64      period;
  u32      grab;
  f32      look_x, look_y;
  wchar_t  lead;
  bool     full_now;
  LONG     style;
  WINDOWPLACEMENT place;
  int      vx, vy, vw, vh;
  f32      sx, sy;
  u32      cw, ch;
  bool     tracked;
  bool     headless;
} BendWin;

// winmm-like effect sources are linked by pragma already; the input method
// needs its own import library.
#pragma comment(lib, "imm32.lib")

// The monitor's refresh period in ns, so a window paces at the display's
// rate as it does on X11 (CHANGELOG #1379). Remote or headless sessions do
// not report a rate: fall back to 60 Hz.
static u64 window_period(void) {
  DEVMODEW dm;
  memset(&dm, 0, sizeof dm);
  dm.dmSize = sizeof dm;
  if (EnumDisplaySettingsW(NULL, ENUM_CURRENT_SETTINGS, &dm)
    && dm.dmDisplayFrequency > 1 && dm.dmDisplayFrequency < 1000) {
    u64 ns = 1000000000ULL / dm.dmDisplayFrequency;
    if (ns >= 1000000 && ns <= 50000000) {
      return ns;
    }
  }
  return 16666667;
}

// Per-monitor DPI awareness (Windows 10 1703+), loaded by name so the same
// binary still starts on older Windows. The value is the documented
// DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 handle.
static void window_dpi_aware(void) {
  HMODULE u = GetModuleHandleW(L"user32.dll");
  if (u == NULL) {
    return;
  }
  BOOL (WINAPI *set_ctx)(void*) = (BOOL (WINAPI *)(void*))
    GetProcAddress(u, "SetProcessDpiAwarenessContext");
  if (set_ctx != NULL) {
    set_ctx((void*)(intptr_t)-4);
    return;
  }
  BOOL (WINAPI *set_pm)(void) = (BOOL (WINAPI *)(void))
    GetProcAddress(u, "SetProcessDPIAware");
  if (set_pm != NULL) {
    set_pm();
  }
}

static void window_view(BendWin* win) {
  u32 w = win->width, h = win->height;
  u32 cw = win->cw ? win->cw : w;
  u32 ch = win->ch ? win->ch : h;
  if (!win->full_now) {
    win->vx = win->vy = 0;
    win->vw = (int)w;
    win->vh = (int)h;
    win->sx = win->sy = 1;
    return;
  }
  u32 vw = cw, vh = ch;
  if ((u64)cw * h <= (u64)ch * w) {
    vw = cw;
    vh = w ? (u32)((u64)h * vw / w) : 1;
  } else {
    vh = ch;
    vw = h ? (u32)((u64)w * vh / h) : 1;
  }
  if (vw == 0) vw = 1;
  if (vh == 0) vh = 1;
  win->vw = (int)vw;
  win->vh = (int)vh;
  win->vx = (int)(cw - vw) / 2;
  win->vy = (int)(ch - vh) / 2;
  win->sx = (f32)w / (f32)vw;
  win->sy = (f32)h / (f32)vh;
}

#endif

#ifdef CID(Window.open)

#if defined(__OBJC__) || defined(__linux__) || defined(_WIN32) || defined(__ANDROID__)

// Typed text, from *at on, as the next Text event: up to 16 bytes of
// UTF-8 in its four words, cut between characters, so a long input
// method commit comes as several. Control characters and the Mac's
// function-key characters (U+F700 on) are keys, not text: dropped.
static inline bool window_chunk(const char* s, u64 n, u64* at,
  u32 ev[WIN_EV]) {
  char b[16] = { 0 };
  u32  k = 0;
  while (*at < n) {
    u8  c = (u8)s[*at];
    u32 l = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    u32 u = l == 1 ? c : c & (0x7F >> l);
    if (*at + l > n) {
      *at = n;
      break;
    }
    for (u32 i = 1; i < l; i += 1) {
      u = u << 6 | ((u8)s[*at + i] & 0x3F);
    }
    if (u >= 0x20 && (u < 0x7F || u >= 0xA0) && (u < 0xF700 || u >= 0xF900)) {
      if (k + l > sizeof b) {
        break;
      }
      memcpy(b + k, s + *at, l);
      k += l;
    }
    *at += l;
  }
  ev[0] = CID(Text);
  memcpy(ev + 1, b, sizeof b);
  return k > 0;
}

// The id of the pointer the system names name: the one it holds, else (if
// make) the least free, else 16 (none). The mouse's is 0, by its lane.
static inline u32 window_id(WinQueue* q, u64 name, bool make) {
  u32 free = 16;
  for (u32 i = 15; i > 0; i -= 1) {
    if (!(q->live >> i & 1)) {
      free = i;
    } else if (q->name[i] == name) {
      return i;
    }
  }
  if (!make || free == 16) {
    return 16;
  }
  q->name[free] = name;
  q->live |= 1u << free;
  return free;
}

// Whether ev goes out, as it updates q: a Key or Press up of nothing down,
// an event of an id not live (or none) and a Focus that changes nothing do
// not. A Press or Move makes its id live, a finger's last Press up, a
// Leave or a Lost frees it.
static inline bool window_keep(WinQueue* q, const u32* ev) {
  u32 c = ev[0];
  u32 a = ev[1];
  if (c == CID(Key)) {
    u32 i = 0;
    while (i < q->nk && q->keys[i] != a) {
      i += 1;
    }
    if (ev[2] && i == q->nk && i < 32) {
      q->keys[q->nk++] = a;
    } else if (!ev[2] && i == q->nk) {
      return false;
    } else if (!ev[2]) {
      q->keys[i] = q->keys[--q->nk];
    }
    return true;
  }
  if (c == CID(Focus)) {
    bool was = q->focus;
    q->focus = a;
    return was != a;
  }
  bool gone = c == CID(Leave) || c == CID(Lost);
  if (c != CID(Press) && c != CID(Move) && !gone) {
    return true;
  }
  if (a >= 16 || (gone && !(q->live >> a & 1))) {
    return false;
  }
  u32 m = 1u << a;
  u32 b = c == CID(Press) ? 1u << (ev[WIN_BUTTON] & 31) : 0;
  if (gone) {
    q->live &= ~m;
    q->down[a] = 0;
    return true;
  }
  if (c == CID(Press) && !ev[WIN_DOWN]) {
    if (!(q->down[a] & b)) {
      return false;
    }
    q->down[a] &= ~b;
    if (ev[WIN_TAG] == WIN_FINGER && q->down[a] == 0) {
      q->live &= ~m;
    }
    return true;
  }
  q->down[a] |= b;
  q->live |= m;
  return true;
}

static inline void window_put(WinQueue* q, const u32* ev) {
  if (!window_keep(q, ev)) {
    return;
  }
  if (q->n == q->cap) {
    q->cap = q->cap == 0 ? 64 : q->cap * 2;
    q->evs = io_mem(realloc(q->evs, q->cap * WIN_EV * sizeof *ev));
  }
  memcpy(q->evs + q->n * WIN_EV, ev, WIN_EV * sizeof *ev);
  q->n += 1;
}

static inline void window_push(WinQueue* q, u32 cid, u32 a, u32 b, u32 c,
  u32 d) {
  u32 ev[WIN_EV] = { cid, a, b, c, d };
  window_put(q, ev);
}

// A Press, or a Move (which ends before b), at ms.
static inline void window_point(WinQueue* q, u32 cid, u32 id, WinTool t,
  f32 x, f32 y, u32 ms, u32 b, bool down) {
  u32 ev[WIN_EV] = { cid, id, t.tag, f32_rewrap(t.v[0]), f32_rewrap(t.v[1]),
    f32_rewrap(t.v[2]), f32_rewrap(t.v[3]), f32_rewrap(t.v[4]),
    f32_rewrap(x), f32_rewrap(y), ms, b, down };
  window_put(q, ev);
}

// The focus come, or gone: then it first loses the pointers pressed and
// lets go of the keys held.
static inline void window_focus(WinQueue* q, bool on) {
  for (u32 i = 0; !on && i < 16; i += 1) {
    if (q->down[i] != 0) {
      window_push(q, CID(Lost), i, 0, 0, 0);
    }
  }
  while (!on && q->nk > 0) {
    window_push(q, CID(Key), q->keys[q->nk - 1], false, 0, 0);
  }
  window_push(q, CID(Focus), on, 0, 0, 0);
}

#endif

#ifdef __OBJC__

// The modifiers: Command, Shift, Control and Option, each with its left
// key's code and its right's, and the bit a keyboard's flags hold for each
// key (the device's) beside the modifier's own.
static const u64 WIN_MODS[4] = { NSEventModifierFlagCommand,
  NSEventModifierFlagShift, NSEventModifierFlagControl,
  NSEventModifierFlagOption };
static const u16 WIN_MOD_KEYS[8] = { 55, 54, 56, 60, 59, 62, 58, 61 };
static const u64 WIN_MOD_BITS[8] = { 0x8, 0x10, 0x2, 0x4, 0x1, 0x2000, 0x20,
  0x40 };

// NSApp drops the up of a key let go while Command is held, so it goes to
// its window directly.
static inline void window_send(NSEvent* ev) {
  if (ev.type == NSEventTypeKeyUp && ev.window != nil
    && (ev.modifierFlags & NSEventModifierFlagCommand)) {
    [ev.window sendEvent:ev];
  } else {
    [NSApp sendEvent:ev];
  }
}

// The view takes typed text as the Mac's text input client: keys go
// through the input method, and its commits come to insertText as Text.
// It draws no composition: marked holds it only so the method can work.
@interface BendView : NSView <NSWindowDelegate, NSTextInputClient> {
  @public
  WinQueue       q;
  BOOL           grab;
  BOOL           eraser;
  CGSize         draw_size;
  CGSize         points;
  u32            per_point;
  NSSize         least;
  NSSize         most;
  BOOL           loose;
#ifdef CID(Window.fullscreen)
  NSUInteger     full_style;
  NSUInteger     full_behavior;
  BOOL           full_want;
  BOOL           full_busy;
  BOOL           full_started;
  BOOL           full_dirty;
  u64            full_due;
#endif
  NSString*      marked;
  NSMutableArray* held;
  BOOL           other;
}
@end

@implementation BendView

- (CALayer*)makeBackingLayer {
  return [CAMetalLayer layer];
}

- (void)setFrameSize:(NSSize)size {
  [super setFrameSize:size];
  if (draw_size.width > 0) {
    ((CAMetalLayer*)self.layer).drawableSize = draw_size;
  }
}

- (void)viewDidChangeBackingProperties {
  [super viewDidChangeBackingProperties];
  ((CAMetalLayer*)self.layer).drawableSize = draw_size;
}

#ifdef CID(Window.limits)
// The view's points become the image's, and the image the next frame should
// have is them times the scale Window.scale answered. The layer takes that
// size as the next frame shows: one on its way keeps the drawable it drew for.
- (void)measure {
  NSSize b = self.bounds.size;
  points = CGSizeMake(fmax(1, round(b.width)), fmax(1, round(b.height)));
  draw_size = CGSizeMake(points.width * per_point, points.height * per_point);
}

// The window takes its limits: the edges, and a green button that zooms
// (AppKit would have it enter fullscreen, which is Window.fullscreen's to
// do), when they let it change, and a size inside them, from its top left
// corner. Fullscreen holds none, since AppKit would keep its content inside
// the largest: it takes them as it leaves.
- (void)fit {
  NSWindow*  win  = self.window;
  NSUInteger bit  = NSWindowStyleMaskResizable;
  NSUInteger none = NSWindowCollectionBehaviorFullScreenNone;
#ifdef CID(Window.fullscreen)
  full_style    = loose ? full_style | bit : full_style & ~bit;
  full_behavior = loose ? full_behavior | none : full_behavior & ~none;
  if (full_busy || (win.styleMask & NSWindowStyleMaskFullScreen)) {
    return;
  }
#endif
  win.styleMask = loose ? win.styleMask | bit : win.styleMask & ~bit;
  win.collectionBehavior = loose ? win.collectionBehavior | none
    : win.collectionBehavior & ~none;
  win.contentMinSize = least;
  win.contentMaxSize = most;
  NSSize now  = self.bounds.size;
  NSSize want = NSMakeSize(fmin(fmax(now.width, least.width), most.width),
    fmin(fmax(now.height, least.height), most.height));
  if (!NSEqualSizes(now, want)) {
    NSRect old = win.frame;
    [win setContentSize:want];
    [win setFrameTopLeftPoint:NSMakePoint(NSMinX(old), NSMaxY(old))];
  }
  [self measure];
}

// A window the user resized. Fullscreen keeps its image's size, letterboxed,
// so its sizes are not taken: fit takes the window's as it leaves.
- (void)windowDidResize:(NSNotification*)note {
  if (self.window.styleMask & NSWindowStyleMaskFullScreen) {
    return;
  }
#ifdef CID(Window.fullscreen)
  if (full_busy) {
    return;
  }
#endif
  [self measure];
}
#endif

- (BOOL)acceptsFirstResponder {
  return YES;
}

- (BOOL)acceptsFirstMouse:(NSEvent*)ev {
  return YES;
}

- (BOOL)isFlipped {
  return YES;
}

- (void)dealloc {
  free(q.evs);
}

- (u32)code:(NSEvent*)ev {
  NSString* s = [ev.charactersIgnoringModifiers lowercaseString];
  return s.length > 0 ? [s characterAtIndex:0] : 65536 + ev.keyCode;
}

- (void)key:(NSEvent*)ev down:(BOOL)down {
  window_push(&q, CID(Key), [self code:ev], down, 0, 0);
}

// Whether the program has been told that the key is down.
- (BOOL)held:(u32)key {
  for (u32 i = 0; i < q.nk; i += 1) {
    if (q.keys[i] == key) {
      return YES;
    }
  }
  return NO;
}

// A key with Command comes with the modifiers its flags hold: one that no
// flagsChanged announced (another program sent the key, or the modifier
// went down before the window had the keys) goes down before the key and
// up after it, as its right key when the flags hold only that one's bit.
// A repeat of a key the program has down comes alone, as a held key's
// repeats do.
- (void)keyDown:(NSEvent*)ev {
  u64 now = ev.modifierFlags;
  if (now & NSEventModifierFlagCommand) {
    u32  told[4], n = 0;
    bool again = ev.isARepeat && [self held:[self code:ev]];
    for (u32 i = 0; i < 8 && !again; i += 2) {
      if ((now & WIN_MODS[i / 2]) && ![self held:65536 + WIN_MOD_KEYS[i]]
        && ![self held:65536 + WIN_MOD_KEYS[i + 1]]) {
        bool right = (now & (WIN_MOD_BITS[i] | WIN_MOD_BITS[i + 1]))
          == WIN_MOD_BITS[i + 1];
        told[n++] = 65536 + WIN_MOD_KEYS[i + right];
        window_push(&q, CID(Key), told[n - 1], true, 0, 0);
      }
    }
    [self key:ev down:YES];
    while (n > 0) {
      window_push(&q, CID(Key), told[--n], false, 0, 0);
    }
    return;
  }
  [self key:ev down:YES];
  BOOL fresh = marked.length == 0;
  held  = [NSMutableArray new];
  other = NO;
  [self interpretKeyEvents:@[ev]];
  // An input method (Korean, Vietnamese) can commit the first key a view
  // gets bare, where it should start composing; asked again, it composes.
  NSString* t = held.count == 1 ? held[0] : nil;
  if (fresh && !other && !ev.ARepeat && t.length == 1
    && ![self.inputContext.selectedKeyboardInputSource
      hasPrefix:@"com.apple.keylayout."]) {
    [held removeAllObjects];
    [self interpretKeyEvents:@[ev]];
  }
  NSArray* ts = held;
  held = nil;
  for (NSString* h in ts) {
    [self insertText:h replacementRange:NSMakeRange(NSNotFound, 0)];
  }
}

- (void)insertText:(id)s replacementRange:(NSRange)r {
  marked = nil;
  if (held != nil) {
    [held addObject:[s isKindOfClass:NSAttributedString.class] ? [s string]
      : [s copy]];
    return;
  }
  const char* t = [([s isKindOfClass:NSAttributedString.class] ? [s string]
    : s) UTF8String];
  u64 n  = strlen(t);
  u64 at = 0;
  u32 ev[WIN_EV];
  while (window_chunk(t, n, &at, ev)) {
    window_put(&q, ev);
  }
}

- (void)doCommandBySelector:(SEL)sel {
  other = YES;
}

- (void)setMarkedText:(id)s selectedRange:(NSRange)sel
  replacementRange:(NSRange)r {
  other  = YES;
  marked = [[s isKindOfClass:NSAttributedString.class] ? [s string] : s
    copy];
}

- (void)unmarkText {
  other  = YES;
  marked = nil;
}

- (BOOL)hasMarkedText {
  return marked.length > 0;
}

- (NSRange)markedRange {
  return marked.length > 0 ? NSMakeRange(0, marked.length)
    : NSMakeRange(NSNotFound, 0);
}

- (NSRange)selectedRange {
  return NSMakeRange(NSNotFound, 0);
}

- (NSArray<NSAttributedStringKey>*)validAttributesForMarkedText {
  return @[];
}

- (NSAttributedString*)attributedSubstringForProposedRange:(NSRange)r
  actualRange:(NSRangePointer)actual {
  return nil;
}

- (NSUInteger)characterIndexForPoint:(NSPoint)p {
  return NSNotFound;
}

// With no caret, the candidate list goes at the view's bottom left.
- (NSRect)firstRectForCharacterRange:(NSRange)r
  actualRange:(NSRangePointer)actual {
  NSRect v = [self convertRect:self.bounds toView:nil];
  return [self.window convertRectToScreen:NSMakeRect(NSMinX(v), NSMinY(v), 0,
    0)];
}

- (void)keyUp:(NSEvent*)ev {
  [self key:ev down:NO];
}

// A modifier is down when the event's flags hold its key's own bit: the
// device's, which tells the left key from the right, when the event has
// one for the modifier (a keyboard's does). An event another program made
// may have only the modifier's bit, which either key holds: then a key
// the program has down is going up (and with both keys held before the
// window had the keys, the first let go reads as pressed: such an event
// cannot say which). No flags are kept from one event to the next: a
// modifier pressed or let go while another window had the keys would leave
// them stale, and its next press would read as a release.
- (void)flagsChanged:(NSEvent*)ev {
  u64  now  = ev.modifierFlags;
  bool down = (now & (ev.keyCode == 57 ? NSEventModifierFlagCapsLock
    : NSEventModifierFlagFunction)) != 0;
  for (u32 i = 0; i < 8; i += 1) {
    if (WIN_MOD_KEYS[i] == ev.keyCode) {
      down = now & (WIN_MOD_BITS[i] | WIN_MOD_BITS[i ^ 1])
        ? (now & WIN_MOD_BITS[i]) != 0
        : (now & WIN_MODS[i / 2]) && ![self held:65536 + ev.keyCode];
    }
  }
  window_push(&q, CID(Key), 65536 + ev.keyCode, down, 0, 0);
}

- (NSPoint)at:(NSEvent*)ev {
  return [self convertPoint:ev.locationInWindow fromView:nil];
}

// Where the image shows in the view: all of it, or fullscreen, letterboxed.
- (NSRect)imageRect {
  NSSize bounds = self.bounds.size;
  BOOL full = [self.layer.contentsGravity isEqualToString:kCAGravityResizeAspect];
  if (!full) {
    return self.bounds;
  }
  CGFloat scale = fmin(bounds.width / draw_size.width,
    bounds.height / draw_size.height);
  CGFloat w = draw_size.width * scale, h = draw_size.height * scale;
  return NSMakeRect((bounds.width - w) / 2, (bounds.height - h) / 2, w, h);
}

// A view point in the image's units.
- (NSPoint)px:(NSPoint)p {
  NSRect r = [self imageRect];
  return NSMakePoint((p.x - r.origin.x) * draw_size.width / r.size.width,
    (p.y - r.origin.y) * draw_size.height / r.size.height);
}

- (u32)ms:(NSEvent*)ev {
  return (u32)(u64)(ev.timestamp * 1000);
}

// A tablet's pen moves the cursor, but is its own pointer: one off the
// image takes no id (if make is NO) but the one it holds.
- (u32)pointer:(NSEvent*)ev tool:(WinTool*)t make:(BOOL)make {
  if (ev.subtype != NSEventSubtypeTabletPoint) {
    *t = (WinTool){ WIN_MOUSE };
    return 0;
  }
  *t = (WinTool){ WIN_PEN, { ev.pressure, ev.tangentialPressure,
    ev.tilt.x * 90, ev.tilt.y * 90, fmod(ev.rotation + 360, 360) } };
  return window_id(&q, ev.deviceID, make);
}

// The Mac's buttons 1 and 2 are W3C's 2 and 1; an eraser's contact is 5.
// Let go past the image, the pointer leaves; fullscreen, a press on the
// bars is off the window.
- (void)mouse:(NSEvent*)ev down:(BOOL)down {
  WinTool t;
  NSPoint p  = [self at:ev];
  NSPoint i  = [self px:p];
  BOOL    on = NSPointInRect(p, [self imageRect]);
  u32     id = [self pointer:ev tool:&t make:on || !down];
  u32     n  = (u32)ev.buttonNumber;
  if (down && !on && (id >= 16 || q.down[id] == 0)) {
    return;
  }
  window_point(&q, CID(Press), id, t, i.x, i.y, [self ms:ev],
    t.tag == WIN_PEN && eraser && n == 0 ? 5 : n == 1 ? 2 : n == 2 ? 1 : n,
    down);
  if (!down && id < 16 && q.down[id] == 0 && !on) {
    window_push(&q, CID(Leave), id, 0, 0, 0);
  }
}

// Past the image, only a held pointer moves; fullscreen, one with no button
// held leaves on the bars.
- (void)move:(NSEvent*)ev {
  if (grab) {
    NSSize s = [self imageRect].size;
    window_push(&q, CID(Look), f32_rewrap(ev.deltaX * draw_size.width / s.width),
      f32_rewrap(ev.deltaY * draw_size.height / s.height), 0, 0);
    return;
  }
  if (ev.subtype == NSEventSubtypeTabletProximity) {
    [self tabletProximity:ev];
    return;
  }
  WinTool t;
  NSPoint p  = [self at:ev];
  BOOL    on = NSPointInRect(p, [self imageRect]);
  u32     id = [self pointer:ev tool:&t make:on];
  if (id < 16 && (q.down[id] != 0 || on)) {
    NSPoint i = [self px:p];
    window_point(&q, CID(Move), id, t, i.x, i.y, [self ms:ev], 0, 0);
  } else if (id < 16 && NSPointInRect(p, self.bounds)) {
    window_push(&q, CID(Leave), id, 0, 0, 0);
  }
}

- (void)tabletProximity:(NSEvent*)ev {
  if (ev.enteringProximity) {
    eraser = ev.pointingDeviceType == NSPointingDeviceTypeEraser;
  } else {
    u32 id = window_id(&q, ev.deviceID, NO);
    window_push(&q, id < 16 && q.down[id] != 0 ? CID(Lost) : CID(Leave), id,
      0, 0, 0);
  }
}

- (void)mouseExited:(NSEvent*)ev {
  if (q.down[0] == 0) {
    window_push(&q, CID(Leave), 0, 0, 0, 0);
  }
}

- (void)scrollWheel:(NSEvent*)ev {
  NSPoint v = [self at:ev];
  if (!NSPointInRect(v, [self imageRect])) {
    return;
  }
  NSPoint p = [self px:v];
  NSSize  s = [self imageRect].size;
  // a trackpad's deltas are points, the image's units as Look's; a wheel's
  // are notches
  CGFloat kx = ev.hasPreciseScrollingDeltas ? draw_size.width / s.width : 1;
  CGFloat ky = ev.hasPreciseScrollingDeltas ? draw_size.height / s.height : 1;
  window_push(&q, CID(Scroll), f32_rewrap(p.x), f32_rewrap(p.y),
    f32_rewrap(ev.scrollingDeltaX * kx), f32_rewrap(ev.scrollingDeltaY * ky));
}

// Window.grab sets this by key: the cursor is hidden and held at the
// window's centre, and only a focused window takes it.
- (void)setGrab:(BOOL)on {
  if (on == grab || (on && !self.window.isKeyWindow)) {
    return;
  }
  grab = on;
  if (on) {
    NSRect r = [self.window convertRectToScreen:self.frame];
    CGWarpMouseCursorPosition(CGPointMake(NSMidX(r),
      NSMaxY(NSScreen.screens[0].frame) - NSMidY(r)));
    [NSCursor hide];
  } else {
    [NSCursor unhide];
  }
  CGAssociateMouseAndMouseCursorPosition(!on);
}

- (void)windowDidResignKey:(NSNotification*)note {
  [self setGrab:NO];
  window_focus(&q, false);
}

- (void)windowDidBecomeKey:(NSNotification*)note {
  window_focus(&q, true);
}

#ifdef CID(Window.fullscreen)
// Queue the latest target during Cocoa's asynchronous transition. A
// user-initiated exit has no queued target, so it does not enter again.
- (void)setFullscreen:(BOOL)on {
  [self fullTick];
  full_want = on;
  full_dirty = YES;
  if (full_busy) {
    return;
  }
  full_dirty = NO;
  NSWindow* win = self.window;
  if (on != ((win.styleMask & NSWindowStyleMaskFullScreen) != 0)) {
    if (on) {
      self.layer.contentsGravity = kCAGravityResizeAspect;
      full_style = win.styleMask;
      full_behavior = win.collectionBehavior;
      win.styleMask |= NSWindowStyleMaskResizable;
      win.collectionBehavior = (full_behavior
        & ~NSWindowCollectionBehaviorFullScreenNone)
        | NSWindowCollectionBehaviorFullScreenPrimary;
      win.contentMinSize = NSZeroSize;
      win.contentMaxSize = NSMakeSize(FLT_MAX, FLT_MAX);
    }
    full_busy = YES;
    full_started = NO;
    full_due = io_tick() + 5000000000ull;
    [win toggleFullScreen:nil];
  }
}

- (void)fullDone {
  full_busy = NO;
  full_started = NO;
  if (!(self.window.styleMask & NSWindowStyleMaskFullScreen)) {
    self.window.styleMask = full_style;
    self.window.collectionBehavior = full_behavior;
    self.layer.contentsGravity = kCAGravityResize;
#ifdef CID(Window.limits)
    [self fit];
#endif
  }
}

// An ignored toggle sends no delegate notification. Frames and later requests
// retire it rather than leaving every future target queued forever. A target
// queued during a transition goes here, after it: AppKit ignores a toggle
// sent from its own did-enter or did-exit notification.
- (void)fullTick {
  if (full_busy && !full_started && io_tick() >= full_due) {
    [self fullDone];
  }
  if (!full_busy && full_dirty) {
    full_dirty = NO;
    [self setFullscreen:full_want];
  }
}

- (void)windowWillEnterFullScreen:(NSNotification*)note {
  full_busy = YES;
  full_started = YES;
  self.layer.contentsGravity = kCAGravityResizeAspect;
}

- (void)windowWillExitFullScreen:(NSNotification*)note {
  full_busy = YES;
  full_started = YES;
}

- (void)windowDidEnterFullScreen:(NSNotification*)note {
  [self fullDone];
}

- (void)windowDidExitFullScreen:(NSNotification*)note {
  [self fullDone];
}

- (void)windowDidFailToEnterFullScreen:(NSWindow*)win {
  [self fullDone];
}

- (void)windowDidFailToExitFullScreen:(NSWindow*)win {
  [self fullDone];
}
#endif

- (void)mouseDown:(NSEvent*)ev {
  [self mouse:ev down:YES];
}

- (void)mouseUp:(NSEvent*)ev {
  [self mouse:ev down:NO];
}

- (void)rightMouseDown:(NSEvent*)ev {
  [self mouse:ev down:YES];
}

- (void)rightMouseUp:(NSEvent*)ev {
  [self mouse:ev down:NO];
}

- (void)otherMouseDown:(NSEvent*)ev {
  [self mouse:ev down:YES];
}

- (void)otherMouseUp:(NSEvent*)ev {
  [self mouse:ev down:NO];
}

- (void)mouseMoved:(NSEvent*)ev {
  [self move:ev];
}

- (void)mouseDragged:(NSEvent*)ev {
  [self move:ev];
}

- (void)rightMouseDragged:(NSEvent*)ev {
  [self move:ev];
}

- (void)otherMouseDragged:(NSEvent*)ev {
  [self move:ev];
}

- (BOOL)windowShouldClose:(NSWindow*)sender {
  window_push(&q, CID(Close), 0, 0, 0, 0);
  return NO;
}

@end

static id<MTLDevice> window_dev;

static u32 window_make(const char* title, u32 w, u32 h, intptr_t* out,
  const char** why) {
  if (w < 1 || h < 1 || w > 16384 || h > 16384) {
    return EINVAL;
  }
  if (NSScreen.screens.count == 0) {
    *why = "Window.open: no display (build a native binary with bend <file> -o <out> and run it from a desktop session)";
    return ENOTSUP;
  }
  if (window_dev == nil) {
    window_dev = gpu_buf != nil ? gpu_dev : MTLCreateSystemDefaultDevice();
  }
  if (window_dev == nil) {
    *why = "Window.open: no Metal device";
    return ENXIO;
  }
  if (NSApp == nil) {
    [NSApplication sharedApplication];
    NSApp.activationPolicy = NSApplicationActivationPolicyRegular;
    [NSApp finishLaunching];
  }
  @autoreleasepool {
    NSWindow* win = [[NSWindow alloc]
      initWithContentRect:NSMakeRect(0, 0, 1, 1)
      styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
        | NSWindowStyleMaskMiniaturizable
      backing:NSBackingStoreBuffered defer:NO];
    win.releasedWhenClosed = NO;
    win.acceptsMouseMovedEvents = YES;
    win.title = [NSString stringWithUTF8String:title];
    [win setContentSize:NSMakeSize(w, h)];
    BendView* view = [[BendView alloc] initWithFrame:win.contentLayoutRect];
    view->draw_size = CGSizeMake(w, h);
    view->points = CGSizeMake(w, h);
    view->per_point = 1;
    view->most = NSMakeSize(FLT_MAX, FLT_MAX);
#ifdef CID(Window.fullscreen)
    view->full_style = win.styleMask;
    view->full_behavior = win.collectionBehavior;
#endif
    view.wantsLayer = YES;
    CAMetalLayer* layer = (CAMetalLayer*)view.layer;
    layer.device = window_dev;
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    layer.framebufferOnly = NO;
    layer.drawableSize = CGSizeMake(w, h);
    layer.contentsGravity = kCAGravityResize;
    layer.backgroundColor = NSColor.blackColor.CGColor;
#ifdef CID(Window.fullscreen)
    layer.magnificationFilter = kCAFilterNearest;
    layer.minificationFilter = kCAFilterNearest;
#endif
    layer.displaySyncEnabled = YES;
    layer.maximumDrawableCount = 2;
    win.contentView = view;
    win.delegate = view;
    [view addTrackingArea:[[NSTrackingArea alloc] initWithRect:NSZeroRect
      options:NSTrackingMouseEnteredAndExited | NSTrackingActiveAlways
        | NSTrackingInVisibleRect owner:view userInfo:nil]];
    [win makeFirstResponder:view];
    [win center];
    [win makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
    *out = (intptr_t)CFBridgingRetain(win);
  }
  return 0;
}

#elif defined(__linux__) && !defined(__ANDROID__)

// The display's refresh period in ns: the rate RandR reports, through a
// libXrandr loaded at run time (a build needs no libxrandr-dev), else
// 60 Hz, as under a display that reports none or has no RandR (asked
// first: libXrandr faults on a server without it). The library stays
// loaded: it hooks the connection's close.
static u64 window_period(Display* dpy) {
  int op, ev, er;
  void* xrr = XQueryExtension(dpy, "RANDR", &op, &ev, &er)
    ? dlopen("libXrandr.so.2", RTLD_LAZY | RTLD_LOCAL) : NULL;
  if (xrr == NULL) {
    return 16666667;
  }
  void* (*info)(Display*, Window) =
    (void* (*)(Display*, Window))dlsym(xrr, "XRRGetScreenInfo");
  short (*rate)(void*) = (short (*)(void*))dlsym(xrr, "XRRConfigCurrentRate");
  void (*done)(void*) = (void (*)(void*))dlsym(xrr, "XRRFreeScreenConfigInfo");
  void* cfg = info && rate && done ? info(dpy, DefaultRootWindow(dpy)) : NULL;
  short hz  = cfg != NULL ? rate(cfg) : 0;
  if (cfg != NULL) {
    done(cfg);
  }
  return hz >= 24 && hz <= 1000 ? 1000000000 / (u64)hz : 16666667;
}

// The input method XMODIFIERS names (as ibus or fcitx), else Xlib's own
// (dead keys and Compose), under the user's locale, or C.UTF-8 if its
// characters are not UTF-8 (Xlib mangles composed text there). Xlib
// takes the locale here; the program's stays as it was. With no method,
// Text comes from the key's symbol.
static void window_ime(BendWin* win) {
  char* was = io_mem(strdup(setlocale(LC_CTYPE, NULL)));
  setlocale(LC_CTYPE, "");
  if (strcmp(nl_langinfo(CODESET), "UTF-8") != 0) {
    setlocale(LC_CTYPE, "C.UTF-8");
  }
  if (XSupportsLocale()) {
    XSetLocaleModifiers("");
    win->im = XOpenIM(win->dpy, NULL, NULL, NULL);
    if (win->im == NULL) {
      XSetLocaleModifiers("@im=none");
      win->im = XOpenIM(win->dpy, NULL, NULL, NULL);
    }
  }
  setlocale(LC_CTYPE, was);
  free(was);
  win->ic = win->im == NULL ? NULL : XCreateIC(win->im, XNInputStyle,
    XIMPreeditNothing | XIMStatusNothing, XNClientWindow, win->win,
    XNFocusWindow, win->win, NULL);
  if (win->ic == NULL && win->im != NULL) {
    XCloseIM(win->im);
    win->im = NULL;
  }
}

// XInput2, through a libXi loaded at run time as libXrandr is: the
// pointers on the window, devices plugged or unplugged on the root. Its opcode, or 0 (no libXi or XInput
// 2.2: core events then stand for the mouse alone).
static WinXIDevice* (*window_xi_query)(Display*, int, int*);
static void         (*window_xi_free)(WinXIDevice*);

static int window_xi(Display* dpy, Window w) {
  int   op, ev, er;
  void* xi = XQueryExtension(dpy, "XInputExtension", &op, &ev, &er)
    ? dlopen("libXi.so.6", RTLD_LAZY | RTLD_LOCAL) : NULL;
  if (xi == NULL) {
    return 0;
  }
  Status (*version)(Display*, int*, int*) =
    (Status (*)(Display*, int*, int*))dlsym(xi, "XIQueryVersion");
  int (*select)(Display*, Window, WinXIMask*, int) =
    (int (*)(Display*, Window, WinXIMask*, int))dlsym(xi, "XISelectEvents");
  window_xi_query = (WinXIDevice* (*)(Display*, int, int*))dlsym(xi,
    "XIQueryDevice");
  window_xi_free = (void (*)(WinXIDevice*))dlsym(xi, "XIFreeDeviceInfo");
  int major = 2;
  int minor = 2;
  if (!version || !select || !window_xi_query || !window_xi_free
    || version(dpy, &major, &minor) != Success || major * 10 + minor < 22) {
    return 0;
  }
  int           evs[] = { XI_ButtonPress, XI_ButtonRelease, XI_Motion,
    XI_Leave, XI_TouchBegin, XI_TouchUpdate, XI_TouchEnd };
  unsigned char on[3]   = { 0 };
  unsigned char plug[2] = { 0 };
  for (u32 i = 0; i < sizeof evs / sizeof *evs; i += 1) {
    XISetMask(on, evs[i]);
  }
  XISetMask(plug, XI_HierarchyChanged);
  WinXIMask m[2] = { { XIAllMasterDevices, sizeof on, on },
    { XIAllDevices, sizeof plug, plug } };
  select(dpy, w, &m[0], 1);
  select(dpy, DefaultRootWindow(dpy), &m[1], 1);
  return op;
}

static u32 window_make(const char* title, u32 w, u32 h, intptr_t* out,
  const char** why) {
  if (w < 1 || h < 1 || w > 16384 || h > 16384) {
    return EINVAL;
  }
  Display* dpy = XOpenDisplay(NULL);
  if (dpy == NULL) {
    *why = "Window.open: no display (build a native binary with bend <file> -o <out> and run it from a desktop session)";
    return ENOTSUP;
  }
  int scr = DefaultScreen(dpy);
  if (DefaultDepth(dpy, scr) < 24) {
    XCloseDisplay(dpy);
    *why = "Window.open: the display has no 24-bit visual";
    return ENOTSUP;
  }
  BendWin* win = io_mem(calloc(1, sizeof *win));
  win->dpy = dpy;
  win->period = window_period(dpy);
  win->width = w;
  win->height = h;
  win->win = XCreateSimpleWindow(dpy, RootWindow(dpy, scr), 0, 0, w, h, 0, 0,
    BlackPixel(dpy, scr));
  window_ime(win);
  long im_evs = 0;
  if (win->ic != NULL) {
    XGetICValues(win->ic, XNFilterEvents, &im_evs, NULL);
  }
  win->del = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
#ifdef CID(Window.fullscreen)
  win->state = XInternAtom(dpy, "_NET_WM_STATE", False);
  win->full = XInternAtom(dpy, "_NET_WM_STATE_FULLSCREEN", False);
  Atom have = XInternAtom(dpy, "_NET_SUPPORTED", False);
  win->full_supported = window_has_value(dpy, DefaultRootWindow(dpy), have,
    XA_ATOM, win->full) && window_renderer(dpy);
#endif
  win->img = XCreateImage(dpy, DefaultVisual(dpy, scr), DefaultDepth(dpy, scr),
    ZPixmap, 0, io_mem(calloc(w * h, 4)), w, h, 32, w * 4);
  win->img->byte_order = LSBFirst;
  window_hints(win, false);
#ifdef CID(Window.fullscreen)
  window_viewport(win);
#endif
  XSetWMProtocols(dpy, win->win, &win->del, 1);
  window_x_title(dpy, win->win, title, strlen(title));
  win->xi = window_xi(dpy, win->win);
  XSelectInput(dpy, win->win, KeyPressMask | KeyReleaseMask | FocusChangeMask
    | im_evs | (win->xi ? 0 : ButtonPressMask | ButtonReleaseMask
      | PointerMotionMask | LeaveWindowMask)
#ifdef CID(Window.fullscreen)
    | PropertyChangeMask | StructureNotifyMask
#endif
    );
  XMapRaised(dpy, win->win);
  XFlush(dpy);
  *out = (intptr_t)win;
  return 0;
}

#elif defined(__ANDROID__)

static u32 window_make(const char* title, u32 w, u32 h, intptr_t* out,
  const char** why) {
  if (w < 1 || h < 1 || w > 16384 || h > 16384) {
    return EINVAL;
  }
  pthread_mutex_lock(&window_lock);
  ANativeWindow* s = window_surface;
  if (s != NULL) {
    ANativeWindow_acquire(s);
  }
  pthread_mutex_unlock(&window_lock);
  if (s == NULL) {
    *why = "Window.open: no Android surface (the hosting app must call bend_win_attach)";
    return ENOTSUP;
  }
  ANativeWindow_setBuffersGeometry(s, 0, 0, WINDOW_FORMAT_RGBA_8888);
  BendWin* win = io_mem(calloc(1, sizeof *win));
  win->win = s;
  win->iw = w;
  win->ih = h;
  win->width = (u32)ANativeWindow_getWidth(s);
  win->height = (u32)ANativeWindow_getHeight(s);
  if (win->width == 0) win->width = w;
  if (win->height == 0) win->height = h;
  win->pix = io_mem(calloc((size_t)w * h, 4));
  win->period = window_period();
  window_view(win);
  pthread_mutex_lock(&window_lock);
  window_live = win;
  pthread_mutex_unlock(&window_lock);
  *out = (intptr_t)win;
  return 0;
}

#elif defined(_WIN32)

static u32 window_vk(WPARAM vk) {
  switch (vk) {
    case VK_ESCAPE: return 27;
    case VK_RETURN: return 13;
    case VK_TAB:    return 9;
    case VK_BACK:   return 127;
    case VK_UP:     return 63232;
    case VK_DOWN:   return 63233;
    case VK_LEFT:   return 63234;
    case VK_RIGHT:  return 63235;
    case VK_INSERT: return 63271;
    case VK_DELETE: return 63272;
    case VK_HOME:   return 63273;
    case VK_END:    return 63275;
    case VK_PRIOR:  return 63276;
    case VK_NEXT:   return 63277;
    case VK_F1: case VK_F2: case VK_F3: case VK_F4: case VK_F5: case VK_F6:
    case VK_F7: case VK_F8: case VK_F9: case VK_F10: case VK_F11: case VK_F12:
      return 63236 + (u32)(vk - VK_F1);
    case VK_SHIFT:   return 65592;
    case VK_CONTROL: return 65595;
    case VK_MENU:    return 65594;
    case VK_CAPITAL: return 65593;
    case VK_LWIN:    return 65591;
    case VK_RWIN:    return 65590;
    default: break;
  }
  if (vk >= 'A' && vk <= 'Z') {
    return (u32)(vk - 'A' + 'a');
  }
  if (vk >= '0' && vk <= '9') {
    return (u32)vk;
  }
  return 65536 + (u32)vk;
}

static void window_text_at(BendWin* win, const char* s, u64 n) {
  u64 at = 0;
  u32 ev[WIN_EV];
  while (window_chunk(s, n, &at, ev)) {
    window_put(&win->q, ev);
  }
}

static void window_char(BendWin* win, wchar_t ch) {
  wchar_t pair[2];
  int n = 1;
  if (ch >= 0xD800 && ch <= 0xDBFF) {
    win->lead = ch;
    return;
  }
  if (ch >= 0xDC00 && ch <= 0xDFFF && win->lead != 0) {
    pair[0] = win->lead;
    pair[1] = ch;
    n = 2;
    win->lead = 0;
  } else {
    win->lead = 0;
    if (ch < 0x20 || ch == 0x7F) {
      return;
    }
    pair[0] = ch;
  }
  char utf[8];
  int k = WideCharToMultiByte(CP_UTF8, 0, pair, n, utf, sizeof utf, NULL, NULL);
  if (k > 0) {
    window_text_at(win, utf, (u64)k);
  }
}

static void window_click(BendWin* win, int x, int y, u32 b, bool down) {
  f32 ix = ((f32)x - (f32)win->vx) * win->sx;
  f32 iy = ((f32)y - (f32)win->vy) * win->sy;
  window_point(&win->q, CID(Press), 0, (WinTool){ WIN_MOUSE }, ix, iy,
    GetTickCount(), b, down);
}

// Committed text from an input method (Chinese, Korean, Japanese, ...).
// Only the result string is emitted: a composition preview would insert
// text the user has not committed yet. Each UTF-16 unit goes through
// window_char, which joins surrogate pairs as the WM_CHAR path does.
static void window_ime(BendWin* win, HWND hwnd, UINT msg, LPARAM lp) {
  HIMC himc = ImmGetContext(hwnd);
  if (himc == NULL) {
    return;
  }
  if (msg == WM_IME_ENDCOMPOSITION
    || (msg == WM_IME_COMPOSITION && ((long)lp & GCS_RESULTSTR) != 0)) {
    int bytes = ImmGetCompositionStringW(himc, GCS_RESULTSTR, NULL, 0);
    if (bytes > 0) {
      wchar_t* s = io_mem(malloc((size_t)bytes + sizeof(wchar_t)));
      ImmGetCompositionStringW(himc, GCS_RESULTSTR, s, bytes);
      s[bytes / (int)sizeof(wchar_t)] = 0;
      for (int i = 0; i < bytes / (int)sizeof(wchar_t); i += 1) {
        window_char(win, s[i]);
      }
      free(s);
    }
  }
  ImmReleaseContext(hwnd, himc);
}

// A test seam: window_events.c points this at a stack value to feed synthetic
// pointer events with a stable timestamp (no real touch screen needed). In a
// program it stays NULL and the pointer API supplies everything.
typedef struct {
  u32 ms;
  u8  type;
  int x, y;             // already in the image's coordinates
  u32 pressure;         // 0..1024
  u32 rotation;
  int tilt_x, tilt_y;
} BendPointerFeed;
static BendPointerFeed* window_feed;

// Touch and pen input, which the legacy WM_MOUSE* messages never carry.
// WM_POINTER messages also arrive for a mouse; those are dropped here so
// the mouse keeps its single lane-0 id. A finger's last Press-up frees its
// slot (window_keep), a pen keeps its slot for its next stroke.
static void window_pointer(BendWin* win, UINT msg, WPARAM wp) {
  u32 pid = LOWORD(wp);
  u8 type;
  f32 x, y;
  u32 pressure = 0, rotation = 0;
  int tilt_x = 0, tilt_y = 0;
  f32 w = 1, h = 1;
  if (window_feed != NULL) {
    type = window_feed->type;
    x = (f32)window_feed->x;
    y = (f32)window_feed->y;
    pressure = window_feed->pressure;
    rotation = window_feed->rotation;
    tilt_x = window_feed->tilt_x;
    tilt_y = window_feed->tilt_y;
  } else {
    POINTER_INFO info;
    if (!GetPointerInfo(pid, &info) || info.pointerType == PT_MOUSE) {
      return;
    }
    type = info.pointerType;
    POINT pt = info.ptPixelLocation;
    ScreenToClient(win->hwnd, &pt);
    x = ((f32)pt.x - (f32)win->vx) * win->sx;
    y = ((f32)pt.y - (f32)win->vy) * win->sy;
    if (type == PT_TOUCH) {
      POINTER_TOUCH_INFO ti;
      if (GetPointerTouchInfo(pid, &ti)) {
        pressure = ti.pressure;
        w = (f32)(ti.rcContact.right - ti.rcContact.left) / win->sx;
        h = (f32)(ti.rcContact.bottom - ti.rcContact.top) / win->sy;
      }
    } else {
      POINTER_PEN_INFO pi;
      if (GetPointerPenInfo(pid, &pi)) {
        pressure = pi.pressure;
        rotation = pi.rotation;
        tilt_x = pi.tiltX;
        tilt_y = pi.tiltY;
      }
    }
  }
  bool touch = type == PT_TOUCH;
  u64 name = 0x80000000ULL | pid;
  WinTool tool;
  memset(&tool, 0, sizeof tool);
  if (touch) {
    tool.tag = WIN_FINGER;
    tool.v[0] = (f32)pressure / 1024.f;
    tool.v[1] = w > 0 ? w : 1;
    tool.v[2] = h > 0 ? h : tool.v[1];
  } else {
    tool.tag = WIN_PEN;
    tool.v[0] = (f32)pressure / 1024.f;
    tool.v[1] = (f32)rotation;
    tool.v[2] = fmaxf(-90, fminf(90, (f32)tilt_x));
    tool.v[3] = fmaxf(-90, fminf(90, (f32)tilt_y));
  }
  bool down = msg == WM_POINTERDOWN;
  u32 slot = window_id(&win->q, name, down || msg == WM_POINTERUPDATE);
  if (slot >= 16) {
    return;
  }
  u32 ms = window_feed != NULL ? window_feed->ms : GetTickCount();
  if (msg == WM_POINTERUP) {
    window_point(&win->q, CID(Press), slot, tool, x, y, ms, 0, false);
  } else if (msg == WM_POINTERUPDATE && !(win->q.down[slot] & 1)) {
    window_point(&win->q, CID(Move), slot, tool, x, y, ms, 0, false);
  } else {
    window_point(&win->q, msg == WM_POINTERUPDATE ? CID(Move) : CID(Press),
      slot, tool, x, y, ms, 0, down);
  }
}

static LRESULT CALLBACK window_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  BendWin* win = (BendWin*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
  if (win == NULL) {
    return DefWindowProcW(hwnd, msg, wp, lp);
  }
  switch (msg) {
    case WM_CLOSE:
      window_push(&win->q, CID(Close), 0, 0, 0, 0);
      return 0;
    case WM_SETFOCUS:
      window_focus(&win->q, true);
      return 0;
    case WM_KILLFOCUS:
      if (win->grab) {
        ClipCursor(NULL);
        ShowCursor(TRUE);
        win->grab = 0;
      }
      window_focus(&win->q, false);
      return 0;
    case WM_CHAR:
      window_char(win, (wchar_t)wp);
      return 0;
    case WM_IME_STARTCOMPOSITION:
    case WM_IME_ENDCOMPOSITION:
      window_ime(win, hwnd, msg, lp);
      return DefWindowProcW(hwnd, msg, wp, lp);
    case WM_IME_COMPOSITION:
      window_ime(win, hwnd, msg, lp);
      return 0;
    case WM_POINTERDOWN:
    case WM_POINTERUP:
    case WM_POINTERUPDATE:
      window_pointer(win, msg, wp);
      return 0;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
      window_push(&win->q, CID(Key), window_vk(wp), 1, 0, 0);
      return 0;
    case WM_KEYUP:
    case WM_SYSKEYUP:
      window_push(&win->q, CID(Key), window_vk(wp), 0, 0, 0);
      return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
    case WM_LBUTTONUP:   case WM_RBUTTONUP:   case WM_MBUTTONUP: {
      u32 b = msg == WM_LBUTTONDOWN || msg == WM_LBUTTONUP ? 0
        : msg == WM_RBUTTONDOWN || msg == WM_RBUTTONUP ? 2 : 1;
      bool down = msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN
        || msg == WM_MBUTTONDOWN;
      window_click(win, (short)LOWORD(lp), (short)HIWORD(lp), b, down);
      return 0;
    }
    case WM_MOUSEMOVE: {
      if (!win->tracked) {
        TRACKMOUSEEVENT te = { sizeof te, TME_LEAVE, hwnd, 0 };
        TrackMouseEvent(&te);
        win->tracked = true;
      }
      int x = (short)LOWORD(lp);
      int y = (short)HIWORD(lp);
      if (win->grab) {
        int cx = (int)win->cw / 2;
        int cy = (int)win->ch / 2;
        win->look_x += (f32)(x - cx) * win->sx;
        win->look_y += (f32)(y - cy) * win->sy;
        if (x != cx || y != cy) {
          POINT p = { cx, cy };
          ClientToScreen(hwnd, &p);
          SetCursorPos(p.x, p.y);
        }
        return 0;
      }
      f32 ix = ((f32)x - (f32)win->vx) * win->sx;
      f32 iy = ((f32)y - (f32)win->vy) * win->sy;
      if (ix < 0 || iy < 0 || ix >= (f32)win->width || iy >= (f32)win->height) {
        if (win->q.down[0] == 0) {
          window_push(&win->q, CID(Leave), 0, 0, 0, 0);
        }
        return 0;
      }
      window_point(&win->q, CID(Move), 0, (WinTool){ WIN_MOUSE }, ix, iy,
        GetTickCount(), 0, false);
      return 0;
    }
    case WM_MOUSELEAVE:
      win->tracked = false;
      if (!win->grab && win->q.down[0] == 0) {
        window_push(&win->q, CID(Leave), 0, 0, 0, 0);
      }
      return 0;
    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL: {
      POINT pt = { (short)LOWORD(lp), (short)HIWORD(lp) };
      ScreenToClient(hwnd, &pt);
      f32 ix = ((f32)pt.x - (f32)win->vx) * win->sx;
      f32 iy = ((f32)pt.y - (f32)win->vy) * win->sy;
      f32 d = (f32)GET_WHEEL_DELTA_WPARAM(wp) / 120.f;
      window_push(&win->q, CID(Scroll), f32_rewrap(ix), f32_rewrap(iy),
        f32_rewrap(msg == WM_MOUSEHWHEEL ? d : 0),
        f32_rewrap(msg == WM_MOUSEWHEEL ? d : 0));
      return 0;
    }
    case WM_DPICHANGED: {
      RECT* r = (RECT*)lp;
      SetWindowPos(hwnd, NULL, r->left, r->top,
        r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
      return 0;
    }
    case WM_SIZE:
      win->cw = LOWORD(lp);
      win->ch = HIWORD(lp);
      window_view(win);
      return 0;
    case WM_PAINT: {
      PAINTSTRUCT ps;
      BeginPaint(hwnd, &ps);
      EndPaint(hwnd, &ps);
      return 0;
    }
    default:
      return DefWindowProcW(hwnd, msg, wp, lp);
  }
}

static u32 window_make(const char* title, u32 w, u32 h, intptr_t* out,
  const char** why) {
  if (w < 1 || h < 1 || w > 16384 || h > 16384) {
    return EINVAL;
  }
  window_dpi_aware();
  static ATOM cls;
  if (cls == 0) {
    WNDCLASSW wc = { 0 };
    wc.lpfnWndProc = window_proc;
    wc.hInstance = GetModuleHandleW(NULL);
    // IDC_ARROW is 32512. The unsuffixed macro follows UNICODE and is
    // the wrong width for LoadCursorW when UNICODE is unset (MinGW).
    wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
    wc.lpszClassName = L"BendWin";
    cls = RegisterClassW(&wc);
    if (cls == 0) {
      *why = "Window.open: RegisterClass failed";
      return ENOTSUP;
    }
  }
  RECT r = { 0, 0, (LONG)w, (LONG)h };
  AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX,
    FALSE);
  int nw = MultiByteToWideChar(CP_UTF8, 0, title, -1, NULL, 0);
  wchar_t* wt = io_mem(malloc((size_t)(nw > 0 ? nw : 1) * sizeof(wchar_t)));
  if (nw > 0) {
    MultiByteToWideChar(CP_UTF8, 0, title, -1, wt, nw);
  } else {
    wt[0] = 0;
  }
  // A desktop session is not always there (a service, a CI runner, a
  // headless sweep). A message-only HWND needs no desktop: the event
  // feeders still drive window_proc through SendMessage, and frames only
  // pump the queue. BEND_HEADLESS forces that path for the gates.
  bool headless = getenv("BEND_HEADLESS") != NULL;
  HWND hwnd = NULL;
  if (!headless) {
    hwnd = CreateWindowExW(0, L"BendWin", wt,
      WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE,
      CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
      NULL, NULL, GetModuleHandleW(NULL), NULL);
  }
  if (hwnd == NULL) {
    headless = true;
    hwnd = CreateWindowExW(0, L"BendWin", wt, 0, 0, 0, w, h,
      HWND_MESSAGE, NULL, GetModuleHandleW(NULL), NULL);
  }
  free(wt);
  if (hwnd == NULL) {
    *why = "Window.open: no display (build a native binary with bend <file> -o <out> and run it from a desktop session)";
    return ENOTSUP;
  }
  BendWin* win = io_mem(calloc(1, sizeof *win));
  win->headless = headless;
  win->hwnd = hwnd;
  win->width = w;
  win->height = h;
  win->cw = w;
  win->ch = h;
  win->pix = io_mem(calloc((size_t)w * h, 4));
  win->period = window_period();
  win->style = GetWindowLongW(hwnd, GWL_STYLE);
  window_view(win);
  SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)win);
  if (!headless) {
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);
  }
  *out = (intptr_t)win;
  return 0;
}

#else

static u32 window_make(const char* title, u32 w, u32 h, intptr_t* out,
  const char** why) {
  *why = "Window.open: no display (build a native binary with bend <file> -o <out> and run it from a desktop session)";
  return ENOTSUP;
}

#endif

Term window_open_run(Env e, Term* f, IoWork* w) {
  uint64_t n = 0;
  char* title = io_cstr(e, f[0], &n);
  intptr_t out;
  const char* why = NULL;
  u32 q = io_nul(title, n) ? EILSEQ
    : window_make(title, (u32)f[1], (u32)f[2], &out, &why);
  free(title);
  if (q != 0) {
    return io_fail(e, q, why);
  }
  return io_done(e, io_hand(out));
}

static void __attribute__((constructor)) window_open_use(void) {
  io_eff(CID(Window.open), window_open_run);
}

#endif

#ifdef CID(Window.frame)

// A frame answers the events pumped since the last one; a constructor of
// one word packs it in its term, as the compiler builds it.
#if defined(__OBJC__) || defined(__linux__) || defined(_WIN32) || defined(__ANDROID__)

static Term window_node(Env e, const u32* ev) {
  if (ev[0] == CID(Text)) {
    const char* s = (const char*)(ev + 1);
    return io_box(e, CID(Text), io_str(e, s, strnlen(s, 16)));
  }
  u32 n = cid_arity(ev[0]);
  if (n <= 1) {
    return term_pak(ev[0], n == 0 ? 0 : ev[1]);
  }
  u64 l = heap_alloc(e, cls_fit(n));
  for (u32 j = 0; j < n; j += 1) {
    e.mem[l + j] = ev[1 + j];
  }
  return term_ctr(ev[0], l);
}

// The queue's events, which it then forgets.
static Term window_list(Env e, WinQueue* q) {
  Term list = term_pak(CID(Nil), 0);
  for (u64 i = q->n; i > 0; i -= 1) {
    list = io_node(e, CID(Con), window_node(e, q->evs + WIN_EV * (i - 1)),
      list);
  }
  q->n = 0;
  return list;
}

#endif

#ifdef __OBJC__

#define WIN_STR_(x) #x
#define WIN_STR(x)  WIN_STR_(x)
#define WIN_DEF(m)  "#define " #m " " WIN_STR(m) "\n"

typedef struct {
  u64 root;
  u32 w;
  u32 h;
  u32 k;
} WinArgs;

static id<MTLCommandQueue>         window_que;
static id<MTLBuffer>               window_buf;
static id<MTLComputePipelineState> window_pso;
static u64                         window_len;

static const char* window_msl =
  "#include <metal_stdlib>\n"
  "using namespace metal;\n"
  WIN_DEF(TAG_CTR)
  WIN_DEF(RFC_BIT)
  WIN_DEF(LOC_MASK)
  "struct Args { ulong root; uint w; uint h; uint k; };\n"
  "ulong node(device const ulong* mem, ulong t) {\n"
  "  return t & RFC_BIT ? mem[t & LOC_MASK] >> 24 : t & LOC_MASK;\n"
  "}\n"
  "kernel void window_dev(device const ulong* mem [[buffer(0)]],\n"
  "  constant Args& a [[buffer(1)]],\n"
  "  texture2d<float, access::write> out [[texture(0)]],\n"
  "  uint2 p [[thread_position_in_grid]]) {\n"
  "  ulong t = a.root;\n"
  "  for (uint i = a.k; ((t >> 56) & 0x7f) == TAG_CTR;) {\n"
  "    uint j = 0;\n"
  "    if (i > 0) {\n"
  "      i -= 1;\n"
  "      j = ((p.y >> i) & 1) * 2 + ((p.x >> i) & 1);\n"
  "    }\n"
  "    t = mem[node(mem, t) + j];\n"
  "  }\n"
  "  float4 c = unpack_unorm4x8_to_float(uint(t & LOC_MASK));\n"
  "  out.write(float4(c.zyx, 1.0), p);\n"
  "}\n";

static void window_pipe(id<MTLDevice> dev) {
  if (window_pso != nil) {
    return;
  }
  window_que = gpu_buf != nil ? gpu_que : [dev newCommandQueue];
  NSError* err = nil;
  id<MTLLibrary> lib = [dev
    newLibraryWithSource:[NSString stringWithUTF8String:window_msl]
    options:nil error:&err];
  if (lib == nil) {
    err_fail(err.localizedDescription.UTF8String);
  }
  window_pso = [dev newComputePipelineStateWithFunction:
    [lib newFunctionWithName:@"window_dev"] error:&err];
  if (window_pso == nil) {
    err_fail(err.localizedDescription.UTF8String);
  }
}

// Waits for done inside the run loop, dispatching the events as they
// come: the window server's work on this thread (a title-bar drag) runs
// while the frame waits, not a frame later.
static void window_wait(bool* done) {
  for (;;) {
    @autoreleasepool {
      NSEvent* ev = [NSApp nextEventMatchingMask:NSEventMaskAny
        untilDate:NSDate.distantPast inMode:NSDefaultRunLoopMode dequeue:YES];
      if (ev != nil) {
        window_send(ev);
      } else if (*done) {
        return;
      } else {
        [NSRunLoop.currentRunLoop runMode:NSDefaultRunLoopMode
          beforeDate:NSDate.distantFuture];
      }
    }
  }
}

static id<MTLBuffer> window_corpus(Env e, id<MTLDevice> dev) {
  if (gpu_buf != nil) {
    return gpu_buf;
  }
  u64 bump = a32_load(a32_at(e.mem, H_BUMP));
  u64 need = ((HEAP_OFF + (bump << PAGE_BITS)) * 8 + 16383) & ~16383ull;
  if (need > window_len) {
    u64 most = [dev maxBufferLength] & ~16383ull;
    if (need > most) {
      err_fail("the frame's memory is past the Metal buffer limit");
    }
    u64 len = window_len * 2 > need ? window_len * 2 : need;
    len = len < most ? len : most;
    window_buf = [dev newBufferWithBytesNoCopy:e.mem length:len
      options:MTLResourceStorageModeShared
        | MTLResourceHazardTrackingModeUntracked deallocator:nil];
    if (window_buf == nil) {
      err_fail("the corpus prefix does not map as a Metal buffer");
    }
    window_len = len;
  }
  return window_buf;
}

static void window_show(Env e, CAMetalLayer* layer, Term image, CGSize size) {
  id<MTLDevice> dev = layer.device;
  window_pipe(dev);
  id<MTLBuffer> buf = window_corpus(e, dev);
  WinArgs args = { image, size.width, size.height, 0 };
  if (!CGSizeEqualToSize(layer.drawableSize, size)) {
    layer.drawableSize = size;
  }
  args.k = cls_fit(args.w > args.h ? args.w : args.h);
  __block bool done = false;
  id<MTLCommandBuffer> cb = [window_que commandBuffer];
  // nextDrawable blocks until the display frees one: on a helper thread
  dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE, 0), ^{
    @autoreleasepool {
      id<CAMetalDrawable> d = [layer nextDrawable];
      if (d != nil) {
        id<MTLComputeCommandEncoder> enc = [cb computeCommandEncoder];
        NSUInteger tw = window_pso.threadExecutionWidth;
        [enc setComputePipelineState:window_pso];
        [enc setBuffer:buf offset:0 atIndex:0];
        [enc setBytes:&args length:sizeof(args) atIndex:1];
        [enc setTexture:d.texture atIndex:0];
        [enc dispatchThreads:MTLSizeMake(args.w, args.h, 1)
          threadsPerThreadgroup:MTLSizeMake(tw,
            window_pso.maxTotalThreadsPerThreadgroup / tw, 1)];
        [enc endEncoding];
        [cb presentDrawable:d];
        [cb commit];
        [cb waitUntilCompleted];
      }
      dispatch_async(dispatch_get_main_queue(), ^{
        done = true;
        CFRunLoopStop(CFRunLoopGetMain());
      });
    }
  });
  window_wait(&done);
  if (cb.error != nil) {
    err_fail(cb.error.localizedDescription.UTF8String);
  }
}

static Term window_frame(Env e, intptr_t at, Term image) {
  BendView* view = (BendView*)((__bridge NSWindow*)(void*)at).contentView;
  io_sync();
#ifdef CID(Window.fullscreen)
  [view fullTick];
#endif
  window_show(e, (CAMetalLayer*)view.layer, image, view->draw_size);
  return window_list(e, &view->q);
}

#elif defined(__linux__) && !defined(__ANDROID__)

// The Mac's key codes: a key's character in lower case (Escape, Return
// and Tab are theirs), the function keys' private-use characters (the
// arrows at 63232), a modifier's 65536 + its key code.
static const u32 window_keys[][2] = {
  { XK_BackSpace, 127 },   { XK_Up,        63232 }, { XK_Down,      63233 },
  { XK_Left,      63234 }, { XK_Right,     63235 }, { XK_Insert,    63271 },
  { XK_Delete,    63272 }, { XK_Home,      63273 }, { XK_End,       63275 },
  { XK_Page_Up,   63276 }, { XK_Page_Down, 63277 }, { XK_Super_R,   65590 },
  { XK_Super_L,   65591 }, { XK_Shift_L,   65592 }, { XK_Caps_Lock, 65593 },
  { XK_Alt_L,     65594 }, { XK_Control_L, 65595 }, { XK_Shift_R,   65596 },
  { XK_Alt_R,     65597 }, { XK_Control_R, 65598 }, { XK_ISO_Left_Tab, 25 },
};

static u32 window_key(XKeyEvent* ev) {
  char   c[8];
  KeySym ks = 0;
  ev->state &= ShiftMask | LockMask;
  int n = XLookupString(ev, c, sizeof c, &ks, NULL);
  for (u32 i = 0; i < sizeof window_keys / sizeof *window_keys; i += 1) {
    if (window_keys[i][0] == ks) {
      return window_keys[i][1];
    }
  }
  if (ks >= XK_F1 && ks <= XK_F12) {
    return 63236 + (u32)(ks - XK_F1);
  }
  if (n == 1) {
    return (u8)c[0] >= 'A' && (u8)c[0] <= 'Z' ? (u8)c[0] + 32 : (u8)c[0];
  }
  return 65536 + ev->keycode;
}

// A key press's text: what the input method commits, else (no method)
// the character of the key's symbol, unless Control is held.
static void window_text(BendWin* win, XKeyEvent* key) {
  char   buf[64];
  char*  s  = buf;
  int    n  = 0;
  KeySym ks = 0;
  Status st = XLookupNone;
  if (win->ic != NULL) {
    n = Xutf8LookupString(win->ic, key, s, sizeof buf, &ks, &st);
    if (st == XBufferOverflow) {
      s = io_mem(malloc(n));
      n = Xutf8LookupString(win->ic, key, s, n, &ks, &st);
    }
    if (st != XLookupChars && st != XLookupBoth) {
      n = 0;
    }
  } else if (!(key->state & ControlMask)) {
    XLookupString(key, buf, sizeof buf, &ks, NULL);
    u32 u = ks <= 0xFF ? (u32)ks
      : (ks & 0xFF000000) == 0x01000000 ? (u32)(ks & 0xFFFFFF) : 0;
    u32 l = u < 0x80 ? 1 : u < 0x800 ? 2 : u < 0x10000 ? 3 : 4;
    buf[0] = l == 1 ? u : (0xF00 >> l) | u >> 6 * (l - 1);
    for (u32 i = 1; i < l; i += 1) {
      buf[i] = 0x80 | (u >> 6 * (l - 1 - i) & 0x3F);
    }
    n = l;
  }
  u64 at = 0;
  u32 ev[WIN_EV];
  while (window_chunk(s, n, &at, ev)) {
    window_put(&win->q, ev);
  }
  if (s != buf) {
    free(s);
  }
}

// A window position (at), or a size or motion, in the image's units:
// fullscreen scales it out of the letterbox.
static void window_px(BendWin* win, f32* x, f32* y, bool at) {
#ifdef CID(Window.fullscreen)
  if (win->full_now && win->source) {
    *x = (*x - (at ? (f32)win->vx : 0)) * win->sx;
    *y = (*y - (at ? (f32)win->vy : 0)) * win->sy;
  }
#endif
}

// Fullscreen, the bars are off the image: a pointer there with no button
// held is off the window, as one past its edge. A grab holds the mouse in
// the window, bars and all, between warps: nothing is off.
static bool window_off(BendWin* win, u32 id, f32 x, f32 y) {
#ifdef CID(Window.fullscreen)
  return win->full_now && win->source && !win->grab
    && (id >= 16 || win->q.down[id] == 0)
    && (x < 0 || y < 0 || x >= win->img->width || y >= win->img->height);
#else
  return false;
#endif
}

// The frame's grabbed motion, as one Look in the image's units.
static void window_look_push(BendWin* win, f32 dx, f32 dy) {
  window_px(win, &dx, &dy, false);
  window_push(&win->q, CID(Look), f32_rewrap(dx), f32_rewrap(dy), 0, 0);
}

// A grabbed motion to (x, y): its move from the last position, counted past
// the warp back to the centre, not the warp itself. Motion queued before a
// grab or resize reset the basis is dropped.
static void window_look(BendWin* win, unsigned long serial, int x, int y,
  f32* dx, f32* dy) {
  if (serial < win->warp_floor) {
    return;
  }
  if (win->warp_serial && serial >= win->warp_serial) {
    win->warp_serial = 0;
    win->mouse_x = win->width / 2;
    win->mouse_y = win->height / 2;
  }
  *dx += x - win->mouse_x;
  *dy += y - win->mouse_y;
  win->mouse_x = x;
  win->mouse_y = y;
}

// X buttons: 1 to 3 left, middle, right; 4 to 7 the wheel (up, down, left,
// right; a notch is 1, up and left positive); 8 and 9 back, forward.
static void window_button(BendWin* win, u32 id, WinTool t, f32 x, f32 y,
  u32 ms, u32 b, bool down, bool eraser) {
  f32 s = b % 2 ? -1 : 1;
  if (b >= 4 && b <= 7 && down) {
    window_push(&win->q, CID(Scroll), f32_rewrap(x), f32_rewrap(y),
      f32_rewrap(b > 5 ? s : 0), f32_rewrap(b > 5 ? 0 : s));
  } else if (b <= 3 || b == 8 || b == 9) {
    window_point(&win->q, CID(Press), id, t, x, y, ms,
      eraser && b == 1 ? 5 : b <= 3 ? b - 1 : b - 5, down);
  }
}

// Off the window, a pointer leaves unless a button holds it; a grab
// elsewhere takes only a held one, which is lost (its release then goes
// there).
static void window_leave(BendWin* win, u32 id, int mode) {
  bool held = id < 16 && win->q.down[id] != 0;
  bool took = mode == NotifyGrab || mode == XINotifyPassiveGrab;
  if (held == took) {
    window_push(&win->q, held ? CID(Lost) : CID(Leave), id, 0, 0, 0);
  }
}

static const struct {
  const char* label;
  int         ax;
} window_axes[] = {
  { "Abs Pressure", WIN_FORCE }, { "Abs MT Pressure", WIN_FORCE },
  { "Abs Tilt X", WIN_TILT_X }, { "Abs Tilt Y", WIN_TILT_Y },
  { "Abs MT Touch Major", WIN_MAJOR }, { "Abs MT Touch Minor", WIN_MINOR },
};

// A device as first met: a touch screen if it has a direct touch class, a
// mouse if another (a touchpad), a pen if a force (its eraser is its own
// device, by name), else a mouse. A finger's size is in the screen's width
// over its position's range. The table empties when full, or when devices
// come or go.
static WinDev* window_dev(BendWin* win, int id) {
  for (u32 i = 0; i < win->nd; i += 1) {
    if (win->devs[i].id == id) {
      return &win->devs[i];
    }
  }
  win->nd = win->nd == 8 ? 0 : win->nd;
  WinDev* d = &win->devs[win->nd++];
  *d = (WinDev){ .id = id, .ax = { -1, -1, -1, -1, -1 } };
  int          n     = 0;
  int          touch = 0;
  WinXIDevice* info  = window_xi_query(win->dpy, id, &n);
  for (int k = 0; info != NULL && k < info->num_classes; k += 1) {
    WinXIClass* c = info->classes[k];
    char*       s = c->type == XIValuatorClass && c->label != None
      ? XGetAtomName(win->dpy, c->label) : NULL;
    touch = c->type == XITouchClass ? c->number : touch;
    for (u32 j = 0; s != NULL && j < sizeof window_axes / sizeof *window_axes;
      j += 1) {
      if (strcmp(s, window_axes[j].label) == 0) {
        d->ax[window_axes[j].ax] = c->number;
        d->lo[window_axes[j].ax] = c->min;
        d->hi[window_axes[j].ax] = c->max;
      }
    }
    if (s != NULL && strcmp(s, "Abs MT Position X") == 0 && c->max > c->min) {
      d->px = DisplayWidth(win->dpy, DefaultScreen(win->dpy))
        / (c->max - c->min);
    }
    if (s != NULL) {
      XFree(s);
    }
  }
  d->tool   = touch == XIDirectTouch ? WIN_FINGER
    : touch || d->ax[WIN_FORCE] < 0 ? WIN_MOUSE : WIN_PEN;
  d->eraser = d->tool == WIN_PEN && info != NULL
    && (strstr(info->name, "eraser") || strstr(info->name, "Eraser"));
  if (info != NULL) {
    window_xi_free(info);
  }
  return d;
}

static void window_vals(WinDev* d, const WinXIVals* v) {
  const double* p = v->values;
  for (int k = 0; k < v->len * 8; k += 1) {
    if (v->mask[k >> 3] >> (k & 7) & 1) {
      for (u32 j = 0; j < WIN_AXES; j += 1) {
        d->at[j] = d->ax[j] == k ? *p : d->at[j];
      }
      p += 1;
    }
  }
}

// Axis a's value (from 0 to 1 if norm), else none if it has no valuator.
static f32 window_axis(const WinDev* d, int a, bool norm, f32 none) {
  return d->ax[a] < 0 || (norm && d->hi[a] <= d->lo[a]) ? none
    : (f32)(norm ? (d->at[a] - d->lo[a]) / (d->hi[a] - d->lo[a]) : d->at[a]);
}

static WinTool window_tool(const WinDev* d, bool down) {
  f32 force = down ? window_axis(d, WIN_FORCE, true, 0.5f) : 0;
  if (d->tool == WIN_FINGER) {
    f32 w = (f32)d->px * window_axis(d, WIN_MAJOR, false, 0);
    f32 h = (f32)d->px * window_axis(d, WIN_MINOR, false, 0);
    return (WinTool){ WIN_FINGER, { force, w > 0 ? w : 1,
      h > 0 ? h : w > 0 ? w : 1 } };
  }
  if (d->tool == WIN_PEN) {
    return (WinTool){ WIN_PEN, { force, 0,
      fmaxf(-90, fminf(90, window_axis(d, WIN_TILT_X, false, 0))),
      fmaxf(-90, fminf(90, window_axis(d, WIN_TILT_Y, false, 0))), 0 } };
  }
  return (WinTool){ WIN_MOUSE };
}

// Each finger of a touch screen is its own pointer (its pointer events,
// which repeat them, are dropped), a pen one per device. Under the window's
// grab a motion only adds to the look (dx, dy), as a core one does.
static void window_xi_event(BendWin* win, XGenericEventCookie* c, f32* dx,
  f32* dy) {
  const WinXIEvent* xe = c->data;
  int               t  = c->evtype;
  if (t == XI_HierarchyChanged) {
    win->nd = 0;
    return;
  }
  f32 x = (f32)xe->h.event_x;
  f32 y = (f32)xe->h.event_y;
  window_px(win, &x, &y, true);
  WinDev* d     = window_dev(win, xe->h.sourceid);
  u64     name  = (u64)(u32)d->id << 32;
  bool    touch = t >= XI_TouchBegin && t <= XI_TouchEnd;
  if (touch && d->tool == WIN_FINGER) {
    window_vals(d, &xe->vals);
    WinTool tool = window_tool(d, t != XI_TouchEnd);
    window_px(win, &tool.v[1], &tool.v[2], false);
    if (t != XI_TouchBegin || !window_off(win, 16, x, y)) {
      window_point(&win->q, t == XI_TouchUpdate ? CID(Move) : CID(Press),
        window_id(&win->q, name | (u32)xe->h.detail, t == XI_TouchBegin),
        tool, x, y, (u32)xe->h.time, 0, t == XI_TouchBegin);
    }
  }
  if (touch || d->tool == WIN_FINGER) {
    return;
  }
  // a pen takes an id on the image, not on the bars
  u32 id = d->tool == WIN_MOUSE ? 0 : window_id(&win->q, name | 0xFFFFFFFF,
    false);
  if (t == XI_Leave) {
    window_leave(win, id, xe->flags);
    return;
  }
  if (t == XI_Motion && win->grab) {
    window_look(win, xe->h.serial, (int)xe->h.event_x, (int)xe->h.event_y, dx,
      dy);
    return;
  }
  window_vals(d, &xe->vals);
  if (window_off(win, id, x, y)) {
    if (t == XI_Motion) {
      window_leave(win, id, NotifyNormal);
    }
    return;
  }
  id = id < 16 || d->tool == WIN_MOUSE ? id
    : window_id(&win->q, name | 0xFFFFFFFF, true);
  bool    pressed = t == XI_ButtonPress
    || (t != XI_ButtonRelease && id < 16 && win->q.down[id] != 0);
  WinTool tool    = window_tool(d, pressed);
  if (t == XI_Motion) {
    window_point(&win->q, CID(Move), id, tool, x, y, (u32)xe->h.time, 0,
      false);
  } else {
    window_button(win, id, tool, x, y, (u32)xe->h.time, xe->h.detail,
      t == XI_ButtonPress, d->eraser);
  }
}

static void window_pump(BendWin* win) {
  u32 pw = win->width;
  u32 ph = win->height;
  int cx = pw / 2;
  int cy = ph / 2;
  f32 dx = 0, dy = 0;
  while (XPending(win->dpy) > 0) {
    XEvent ev;
    XNextEvent(win->dpy, &ev);
    XKeyEvent key  = ev.xkey;
    bool      took = XFilterEvent(&ev, None);
    if (ev.type == ConfigureNotify) {
      if (pw != ev.xconfigure.width || ph != ev.xconfigure.height) {
        win->width = pw = ev.xconfigure.width;
        win->height = ph = ev.xconfigure.height;
        cx = pw / 2;
        cy = ph / 2;
        dx = dy = 0;
        if (win->grab) {
          window_warp(win, cx, cy, true);
        }
#ifdef CID(Window.fullscreen)
        window_viewport(win);
#endif
      }
#ifdef CID(Window.fullscreen)
    } else if (ev.type == PropertyNotify && ev.xproperty.atom == win->state) {
      bool full = window_has_value(win->dpy, win->win, win->state, XA_ATOM,
        win->full);
      if (full == win->full_want) {
        win->full_wait = win->full_sent = false;
      }
      if (!win->full_wait) {
        win->full_want = full;
      }
      if (win->full_now != full) {
        win->full_now = full;
        if (full) {
          window_surface(win);
        }
        window_hints(win, full || win->full_want);
        window_viewport(win);
      }
    } else if (ev.type == MapNotify || ev.type == UnmapNotify) {
      // a request waits for the window to show, and goes again (its clock
      // with it) if the window hid before the window manager answered
      win->mapped = ev.type == MapNotify;
      win->full_sent &= win->mapped;
      window_full_request(win);
#endif
    } else if (ev.type == KeyPress || ev.type == KeyRelease) {
      // Each key is a Key, even one the input method took (the event as
      // it came: Xlib's own method rewrites it). A method may hand a key
      // back at its time, the same Key, or bring text on key code 0.
      u32 code = key.keycode << 1 | (ev.type == KeyPress);
      if (key.keycode != 0
        && (took || key.time != win->kt || code != win->kc)) {
        window_push(&win->q, CID(Key), window_key(&key), ev.type == KeyPress,
          0, 0);
      }
      if (took) {
        win->kt = key.time;
        win->kc = code;
      } else if (ev.type == KeyPress) {
        window_text(win, &ev.xkey);
      }
    } else if (ev.type == ButtonPress || ev.type == ButtonRelease) {
      f32 x = ev.xbutton.x, y = ev.xbutton.y;
      window_px(win, &x, &y, true);
      if (!window_off(win, 0, x, y)) {
        window_button(win, 0, (WinTool){ WIN_MOUSE }, x, y,
          (u32)ev.xbutton.time, ev.xbutton.button, ev.type == ButtonPress,
          false);
      }
    } else if (ev.type == MotionNotify) {
      f32 x = ev.xmotion.x, y = ev.xmotion.y;
      window_px(win, &x, &y, true);
      if (win->grab) {
        window_look(win, ev.xmotion.serial, ev.xmotion.x, ev.xmotion.y, &dx,
          &dy);
      } else if (window_off(win, 0, x, y)) {
        window_leave(win, 0, NotifyNormal);
      } else {
        window_point(&win->q, CID(Move), 0, (WinTool){ WIN_MOUSE }, x, y,
          (u32)ev.xmotion.time, 0, false);
      }
    } else if (ev.type == LeaveNotify) {
      window_leave(win, 0, ev.xcrossing.mode);
    } else if (ev.type == GenericEvent && ev.xcookie.extension == win->xi
      && XGetEventData(win->dpy, &ev.xcookie)) {
      window_xi_event(win, &ev.xcookie, &dx, &dy);
      XFreeEventData(win->dpy, &ev.xcookie);
    } else if (ev.type == FocusIn || ev.type == FocusOut) {
      bool on = ev.type == FocusIn;
      if (win->ic != NULL && on) {
        XSetICFocus(win->ic);
      } else if (win->ic != NULL) {
        XUnsetICFocus(win->ic);
      }
      if (!on) {
        XUngrabPointer(win->dpy, CurrentTime);
        win->grab = 0;
      }
      bool follows = ev.xfocus.detail == NotifyPointer
        || ev.xfocus.detail == NotifyInferior;
      if (!follows) {
        window_focus(&win->q, on);
      }
    } else if (ev.type == ClientMessage
      && (Atom)ev.xclient.data.l[0] == win->del) {
      window_push(&win->q, CID(Close), 0, 0, 0, 0);
    }
  }
#ifdef CID(Window.fullscreen)
  if (win->full_wait && win->full_sent && io_tick() >= win->full_due) {
    win->full_now = window_has_value(win->dpy, win->win, win->state, XA_ATOM,
      win->full);
    win->full_wait = win->full_sent = false;
    win->full_want = win->full_now;
    window_hints(win, win->full_now);
    window_viewport(win);
  }
#endif
  // grabbed, the frame's motion is one look, in the image's units
  if (win->grab && (dx != 0 || dy != 0)) {
    window_look_push(win, dx, dy);
  }
  if (win->grab && (win->mouse_x != cx || win->mouse_y != cy)) {
    window_warp(win, cx, cy, false);
  }
}

#if BEND_CUDA
static CUfunction  window_pso;
static CUdeviceptr window_buf;
static u64         window_len;
#endif

// The s x s square of t at (x, y) of the frame: a Qua by quarters,
// else the color window_pix reads at its corner.
static void window_sq(u64* H, u32* pix, u32 w, u32 h, Term t, u32 s, u32 x,
  u32 y) {
  if (x >= w || y >= h) {
    return;
  }
  if (s > 1 && term_tag(t) == TAG_CTR) {
    u64 l = term_peek(H, t);
    s /= 2;
    for (u32 j = 0; j < 4; j += 1) {
      window_sq(H, pix, w, h, H[l + j], s, x + j % 2 * s, y + j / 2 * s);
    }
    return;
  }
  u32 c = window_pix(H, t, 0, 0, 0);
  for (u32 i = y; i < h && i < y + s; i += 1) {
    for (u32 j = x; j < w && j < x + s; j += 1) {
      pix[i * w + j] = c;
    }
  }
}

// The frame's pixels: window_dev on the device while the corpus is
// there (the tree's pages never leave it), else window_sq from the root.
static void window_fill(Env e, u32* pix, u32 w, u32 h, Term image, u32 k) {
#if BEND_CUDA
  if (io_gpu && gpu_managed) {
    u64*   H    = e.mem;
    u64    len  = (u64)w * h * 4;
    void*  args[] = { &H, &image, &w, &h, &k, &window_buf };
    if (window_pso == NULL && cuModuleGetFunction(&window_pso, gpu_lib,
      "window_dev") != CUDA_SUCCESS) {
      err_fail("cannot load the window kernel");
    }
    if (len > window_len) {
      if (window_buf != 0) {
        cuMemFree(window_buf);
      }
      if (cuMemAlloc(&window_buf, len) != CUDA_SUCCESS) {
        err_fail("the frame's device buffer failed");
      }
      window_len = len;
    }
    if (cuLaunchKernel(window_pso, (w + 31) / 32, (h + 7) / 8, 1, 32, 8, 1, 0,
      NULL, args, NULL) != CUDA_SUCCESS
      || cuMemcpyDtoH(pix, window_buf, len) != CUDA_SUCCESS) {
      err_fail("the frame's device fill failed");
    }
    return;
  }
#endif
  window_sq(e.mem, pix, w, h, image, 1u << k, 0, 0);
}

// A frame waits for the display's next tick, as the Mac's display sync.
static void window_pace(u64 period) {
  static u64 due;
  u64 now = io_tick();
  if (due > now) {
    struct timespec ts = { 0, (long)(due - now) };
    nanosleep(&ts, NULL);
  }
  due = (due > now ? due : now) + period;
}

static void window_show(Env e, BendWin* win, Term image) {
  u32 w = win->img->width;
  u32 h = win->img->height;
  u32 k = cls_fit(w > h ? w : h);
  window_fill(e, (u32*)win->img->data, w, h, image, k);
  window_pace(win->period);
#ifdef CID(Window.fullscreen)
  if (win->full_now && win->source) {
    XPutImage(win->dpy, win->pix, DefaultGC(win->dpy, DefaultScreen(win->dpy)),
      win->img, 0, 0, 0, 0, w, h);
    window_render.composite(win->dpy, BEND_RENDER_SRC, win->source, None, win->target,
      0, 0, 0, 0, win->vx, win->vy, win->vw, win->vh);
  } else
#endif
  {
    XPutImage(win->dpy, win->win, DefaultGC(win->dpy, DefaultScreen(win->dpy)),
      win->img, 0, 0, 0, 0, w, h);
  }
  XFlush(win->dpy);
}

static Term window_frame(Env e, intptr_t at, Term image) {
  BendWin* win = (BendWin*)at;
  io_sync();
  window_pump(win);
  window_show(e, win, image);
  return window_list(e, &win->q);
}

#elif defined(__ANDROID__)

// one event the app forwarded, in the queue's terms
static void window_host_do(BendWin* win, const WinHostEv* h) {
  u32 ms = (u32)(io_tick() / 1000000ull);
  switch (h->kind) {
    case WIN_H_TOUCH: {
      f32 x = ((f32)h->x - (f32)win->vx) * win->sx;
      f32 y = ((f32)h->y - (f32)win->vy) * win->sy;
      WinTool tool;
      memset(&tool, 0, sizeof tool);
      tool.tag = WIN_FINGER;
      tool.v[0] = h->pressure;
      tool.v[1] = tool.v[2] = 1;
      bool live = h->action != 2 && h->action != 3;
      u32 slot = h->id == 0 ? 0 : window_id(&win->q, 0x80000000ULL | h->id, live);
      if (slot >= 16) {
        return;
      }
      if (h->action == 1) {
        window_point(&win->q, CID(Move), slot, tool, x, y, ms, 0, false);
      } else if (h->action == 3) {
        window_push(&win->q, CID(Lost), slot, 0, 0, 0);
      } else {
        window_point(&win->q, CID(Press), slot, tool, x, y, ms, 0, h->action == 0);
      }
      return;
    }
    case WIN_H_KEY:
      window_push(&win->q, CID(Key), h->code, h->down ? 1 : 0, 0, 0);
      return;
    case WIN_H_TEXT: {
      u64 n = strnlen(h->text, 16);
      u64 at = 0;
      u32 ev[WIN_EV];
      while (window_chunk(h->text, n, &at, ev)) {
        window_put(&win->q, ev);
      }
      return;
    }
    case WIN_H_FOCUS:
      window_focus(&win->q, h->down);
      return;
    case WIN_H_CLOSE:
      window_push(&win->q, CID(Close), 0, 0, 0, 0);
      return;
  }
}

static void window_pump(BendWin* win) {
  int sw = ANativeWindow_getWidth(win->win);
  int sh = ANativeWindow_getHeight(win->win);
  if (sw > 0 && sh > 0 && ((u32)sw != win->width || (u32)sh != win->height)) {
    win->width = (u32)sw;
    win->height = (u32)sh;
    window_view(win);
  }
  pthread_mutex_lock(&window_lock);
  for (u32 i = 0; i < window_host_n; i += 1) {
    window_host_do(win, &window_host[i]);
  }
  window_host_n = 0;
  pthread_mutex_unlock(&window_lock);
}

// the s x s square of tm at (x, y) of the frame: a Qua by quarters, else the
// color window_pix reads at its corner
static void window_sq(u64* H, u32* pix, u32 w, u32 h, Term tm, u32 s, u32 x,
  u32 y) {
  if (x >= w || y >= h) {
    return;
  }
  if (s > 1 && term_tag(tm) == TAG_CTR) {
    u64 l = term_peek(H, tm);
    s /= 2;
    for (u32 j = 0; j < 4; j += 1) {
      window_sq(H, pix, w, h, H[l + j], s, x + j % 2 * s, y + j / 2 * s);
    }
    return;
  }
  u32 c = window_pix(H, tm, 0, 0, 0);
  for (u32 i = y; i < h && i < y + s; i += 1) {
    for (u32 j = x; j < w && j < x + s; j += 1) {
      pix[i * w + j] = c;
    }
  }
}

static void window_fill(Env e, u32* pix, u32 w, u32 h, Term image, u32 k) {
  window_sq(e.mem, pix, w, h, image, 1u << k, 0, 0);
}

// a frame waits for the display's next tick
static void window_pace(u64 period) {
  static u64 due;
  u64 now = io_tick();
  if (due > now) {
    struct timespec ts = { 0, (long)(due - now) };
    nanosleep(&ts, NULL);
  }
  due = (due > now ? due : now) + period;
}

static void window_show(Env e, BendWin* win, Term image) {
  u32 w = win->iw;
  u32 h = win->ih;
  u32 k = cls_fit(w > h ? w : h);
  window_fill(e, win->pix, w, h, image, k);
  window_pace(win->period);
  ANativeWindow_Buffer buf;
  if (ANativeWindow_lock(win->win, &buf, NULL) != 0) {
    return;
  }
  u8* bits = (u8*)buf.bits;
  for (u32 y = 0; y < (u32)buf.height; y += 1) {
    u32* row = (u32*)(bits + (size_t)y * (size_t)buf.stride * 4);
    for (u32 x = 0; x < (u32)buf.width; x += 1) {
      u32 c = 0xFF000000u;
      if ((int)x >= win->vx && (int)y >= win->vy
        && (int)x < win->vx + win->vw && (int)y < win->vy + win->vh) {
        u32 ix = (u32)((int)x - win->vx) * w / (u32)win->vw;
        u32 iy = (u32)((int)y - win->vy) * h / (u32)win->vh;
        c = win->pix[iy * w + ix];
      }
      // ARGB to RGBA_8888 memory: R G B A bytes
      u32 a = (c >> 24) & 255u;
      row[x] = ((a ? a : 255u) << 24) | (c & 0xFF00u) | ((c & 0xFFu) << 16)
        | ((c >> 16) & 0xFFu);
    }
  }
  ANativeWindow_unlockAndPost(win->win);
}

static Term window_frame(Env e, intptr_t at, Term image) {
  BendWin* win = (BendWin*)at;
  io_sync();
  window_pump(win);
  window_show(e, win, image);
  return window_list(e, &win->q);
}

#elif defined(_WIN32)

static void window_pump(BendWin* win) {
  MSG msg;
  win->look_x = 0;
  win->look_y = 0;
  while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  if (win->grab && (win->look_x != 0 || win->look_y != 0)) {
    window_push(&win->q, CID(Look), f32_rewrap(win->look_x), f32_rewrap(win->look_y),
      0, 0);
  }
}

#if BEND_CUDA
static CUfunction  window_pso_win;
static CUdeviceptr window_buf_win;
static u64         window_len_win;
#endif

static void window_sq(u64* H, u32* pix, u32 w, u32 h, Term tm, u32 s, u32 x,
  u32 y) {
  if (x >= w || y >= h) {
    return;
  }
  if (s > 1 && term_tag(tm) == TAG_CTR) {
    u64 l = term_peek(H, tm);
    s /= 2;
    for (u32 j = 0; j < 4; j += 1) {
      window_sq(H, pix, w, h, H[l + j], s, x + j % 2 * s, y + j / 2 * s);
    }
    return;
  }
  u32 c = window_pix(H, tm, 0, 0, 0);
  for (u32 i = y; i < h && i < y + s; i += 1) {
    for (u32 j = x; j < w && j < x + s; j += 1) {
      pix[i * w + j] = c;
    }
  }
}

static void window_fill(Env e, u32* pix, u32 w, u32 h, Term image, u32 k) {
#if BEND_CUDA
  if (io_gpu && gpu_managed) {
    u64*   H    = e.mem;
    u64    len  = (u64)w * h * 4;
    void*  args[] = { &H, &image, &w, &h, &k, &window_buf_win };
    if (window_pso_win == NULL && cuModuleGetFunction(&window_pso_win, gpu_lib,
      "window_dev") != CUDA_SUCCESS) {
      err_fail("cannot load the window kernel");
    }
    if (len > window_len_win) {
      if (window_buf_win != 0) {
        cuMemFree(window_buf_win);
      }
      if (cuMemAlloc(&window_buf_win, len) != CUDA_SUCCESS) {
        err_fail("the frame's device buffer failed");
      }
      window_len_win = len;
    }
    if (cuLaunchKernel(window_pso_win, (w + 31) / 32, (h + 7) / 8, 1, 32, 8, 1,
      0, NULL, args, NULL) != CUDA_SUCCESS
      || cuMemcpyDtoH(pix, window_buf_win, len) != CUDA_SUCCESS) {
      err_fail("the frame's device fill failed");
    }
    return;
  }
#endif
  window_sq(e.mem, pix, w, h, image, 1u << k, 0, 0);
}

static void window_pace(u64 period) {
  static u64 due;
  u64 now = io_tick();
  if (due > now) {
    struct timespec ts = { 0, (long)(due - now) };
    nanosleep(&ts, NULL);
  }
  due = (due > now ? due : now) + period;
}

static void window_show(Env e, BendWin* win, Term image) {
  if (win->headless) {
    return;
  }
  u32 w = win->width;
  u32 h = win->height;
  u32 k = cls_fit(w > h ? w : h);
  window_fill(e, win->pix, w, h, image, k);
  for (u32 i = 0; i < w * h; i += 1) {
    u32 c = win->pix[i];
    win->pix[i] = (c & 0xFF00) | ((c & 0xFF) << 16) | ((c >> 16) & 0xFF);
  }
  window_pace(win->period);
  BITMAPINFO bi = { 0 };
  bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bi.bmiHeader.biWidth = (LONG)w;
  bi.bmiHeader.biHeight = -(LONG)h;
  bi.bmiHeader.biPlanes = 1;
  bi.bmiHeader.biBitCount = 32;
  bi.bmiHeader.biCompression = BI_RGB;
  HDC dc = GetDC(win->hwnd);
  if (win->full_now) {
    RECT rc;
    GetClientRect(win->hwnd, &rc);
    FillRect(dc, &rc, (HBRUSH)GetStockObject(BLACK_BRUSH));
  }
  StretchDIBits(dc, win->vx, win->vy, win->vw, win->vh, 0, 0, (int)w, (int)h,
    win->pix, &bi, DIB_RGB_COLORS, SRCCOPY);
  ReleaseDC(win->hwnd, dc);
}

static Term window_frame(Env e, intptr_t at, Term image) {
  BendWin* win = (BendWin*)at;
  io_sync();
  window_pump(win);
  window_show(e, win, image);
  return window_list(e, &win->q);
}

#else

static Term window_frame(Env e, intptr_t at, Term image) {
  return term_pak(CID(Nil), 0);
}

#endif

Term window_frame_run(Env e, Term* f, IoWork* w) {
  Term events = window_frame(e, (intptr_t)io_hand_v(f[0]), f[1]);
  return io_tup(e, f[0], io_tup(e, f[1], events));
}

static void __attribute__((constructor)) window_frame_use(void) {
  io_eff(CID(Window.frame), window_frame_run);
}

#endif

#ifdef CID(Window.set_title)

#ifdef __OBJC__

static void window_set_title(intptr_t at, const char* text, u64 n) {
  NSWindow* win = (__bridge NSWindow*)(void*)at;
  win.title = [[NSString alloc] initWithBytes:text length:n
    encoding:NSUTF8StringEncoding];
}

#elif defined(__linux__) && !defined(__ANDROID__)

static void window_set_title(intptr_t at, const char* text, u64 n) {
  BendWin* win = (BendWin*)at;
  window_x_title(win->dpy, win->win, text, n);
  XFlush(win->dpy);
}

#elif defined(_WIN32)

static void window_set_title(intptr_t at, const char* text, u64 n) {
  BendWin* win = (BendWin*)at;
  int nw = MultiByteToWideChar(CP_UTF8, 0, text, (int)n, NULL, 0);
  wchar_t* wt = io_mem(malloc((size_t)((nw > 0 ? nw : 0) + 1) * sizeof(wchar_t)));
  if (nw > 0) {
    MultiByteToWideChar(CP_UTF8, 0, text, (int)n, wt, nw);
  }
  wt[nw > 0 ? nw : 0] = 0;
  SetWindowTextW(win->hwnd, wt);
  free(wt);
}

#else

static void window_set_title(intptr_t at, const char* text, u64 n) {
}

#endif

Term window_set_title_run(Env e, Term* f, IoWork* w) {
  u64   n    = 0;
  char* text = io_cstr(e, f[1], &n);
  window_set_title((intptr_t)io_hand_v(f[0]), text, n);
  free(text);
  return f[0];
}

static void __attribute__((constructor)) window_set_title_use(void) {
  io_eff(CID(Window.set_title), window_set_title_run);
}

#endif

#ifdef CID(Window.copy)

#ifdef __OBJC__

// The general pasteboard is cleared and given the text as its string.
static u32 window_copy(const char* text, u64 n, const char** why) {
  @autoreleasepool {
    NSString* s = [[NSString alloc] initWithBytes:text length:n
      encoding:NSUTF8StringEncoding];
    NSPasteboard* board = NSPasteboard.generalPasteboard;
    [board clearContents];
    if (s == nil || ![board setString:s forType:NSPasteboardTypeString]) {
      *why = "Window.copy: the clipboard did not take the text";
      return EIO;
    }
    return 0;
  }
}

#else

static u32 window_copy(const char* text, u64 n, const char** why) {
  *why = "Window.copy: only the Mac's window writes the clipboard";
  return ENOTSUP;
}

#endif

Term window_copy_run(Env e, Term* f, IoWork* w) {
  u64   n    = 0;
  char* text = io_cstr(e, f[1], &n);
  const char* why = NULL;
  u32 q = window_copy(text, n, &why);
  free(text);
  return io_tup(e, f[0], q ? io_fail(e, q, why)
    : io_done(e, term_pak(CID(Unit), 0)));
}

static void __attribute__((constructor)) window_copy_use(void) {
  io_eff(CID(Window.copy), window_copy_run);
}

#endif

#ifdef CID(Window.fullscreen)

#ifdef __OBJC__

static u32 window_fullscreen(intptr_t at, bool on, const char** why) {
  NSWindow* win = (__bridge NSWindow*)(void*)at;
  if (!win.isVisible || win.isMiniaturized || win.screen == nil) {
    *why = "Window.fullscreen: window is not on screen";
    return EAGAIN;
  }
  [win.contentView setValue:@(on) forKey:@"fullscreen"];
  return 0;
}

#elif defined(__linux__) && !defined(__ANDROID__)

static u32 window_fullscreen(intptr_t at, bool on, const char** why) {
  BendWin* win = (BendWin*)at;
  if (!win->full_supported) {
    *why = "Window.fullscreen: desktop has no EWMH/XRender fullscreen support";
    return ENOTSUP;
  }
  if (on && !window_surface(win)) {
    *why = "Window.fullscreen: XRender has no format for this display";
    return ENOTSUP;
  }
  if (win->full_wait ? win->full_want == on : win->full_now == on) {
    return 0;
  }
  win->full_want = on;
  if (!win->full_sent && win->full_now == on) {
    win->full_wait = false;
    window_hints(win, on);
    return 0;
  }
  win->full_wait = true;
  window_hints(win, true);
  window_full_request(win);
  return 0;
}

#elif defined(__ANDROID__)

// The surface is the app's; its size is the display's.
static u32 window_fullscreen(intptr_t at, bool on, const char** why) {
  return 0;
}

#elif defined(_WIN32)

static u32 window_fullscreen(intptr_t at, bool on, const char** why) {
  BendWin* win = (BendWin*)at;
  if (win->headless) {
    win->full_now = on;
    window_view(win);
    return 0;
  }
  if (!IsWindow(win->hwnd) || !IsWindowVisible(win->hwnd)) {
    *why = "Window.fullscreen: window is not on screen";
    return EAGAIN;
  }
  if (win->full_now == on) {
    return 0;
  }
  if (on) {
    win->place.length = sizeof win->place;
    GetWindowPlacement(win->hwnd, &win->place);
    win->style = GetWindowLongW(win->hwnd, GWL_STYLE);
    HMONITOR mon = MonitorFromWindow(win->hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = { sizeof mi };
    if (!GetMonitorInfoW(mon, &mi)) {
      *why = "Window.fullscreen: no monitor";
      return ENOTSUP;
    }
    SetWindowLongW(win->hwnd, GWL_STYLE,
      (win->style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
    SetWindowPos(win->hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
      mi.rcMonitor.right - mi.rcMonitor.left,
      mi.rcMonitor.bottom - mi.rcMonitor.top,
      SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    win->full_now = true;
  } else {
    SetWindowLongW(win->hwnd, GWL_STYLE, win->style);
    SetWindowPlacement(win->hwnd, &win->place);
    SetWindowPos(win->hwnd, NULL, 0, 0, 0, 0,
      SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    win->full_now = false;
  }
  window_view(win);
  return 0;
}

#elif defined(__ANDROID__)

// The surface is the app's; its size is the display's.
static u32 window_fullscreen(intptr_t at, bool on, const char** why) {
  return 0;
}

#else

static u32 window_fullscreen(intptr_t at, bool on, const char** why) {
  *why = "Window.fullscreen: native window support is unavailable";
  return ENOTSUP;
}

#endif

Term window_fullscreen_run(Env e, Term* f, IoWork* w) {
  const char* why = NULL;
  u32 q = window_fullscreen((intptr_t)io_hand_v(f[0]),
    term_aux(f[1]) == CID(True), &why);
  Term result = q ? io_fail(e, q, why)
    : io_done(e, term_pak(CID(Unit), 0));
  return io_tup(e, f[0], result);
}

static void __attribute__((constructor)) window_fullscreen_use(void) {
  io_eff(CID(Window.fullscreen), window_fullscreen_run);
}

#endif

#ifdef CID(Window.scale)

#ifdef __OBJC__

// On, the image takes the display's pixels: the window's size in points
// times the screen's backing scale, unless that passes Metal's 16384. A
// program may ask every frame: an unchanged size keeps the drawables.
static u32 window_scale(intptr_t at, bool on) {
  NSWindow* win  = (__bridge NSWindow*)(void*)at;
  BendView* view = (BendView*)win.contentView;
  CGSize    pt   = view->points;
  u32       s    = on ? (u32)fmax(1, lround(win.backingScaleFactor)) : 1;
  if (pt.width * s > 16384 || pt.height * s > 16384) {
    s = 1;
  }
  view->per_point = s;
  view->draw_size = CGSizeMake(pt.width * s, pt.height * s);
  CAMetalLayer* layer = (CAMetalLayer*)view.layer;
  if (!CGSizeEqualToSize(layer.drawableSize, view->draw_size)) {
    layer.drawableSize = view->draw_size;
  }
  return s;
}

#else

// X11 has no backing scale: a window's pixels are the display's.
static u32 window_scale(intptr_t at, bool on) {
  return 1;
}

#endif

Term window_scale_run(Env e, Term* f, IoWork* w) {
  u32 s = window_scale((intptr_t)io_hand_v(f[0]), term_aux(f[1]) == CID(True));
  return io_tup(e, f[0], (Term)s);
}

static void __attribute__((constructor)) window_scale_use(void) {
  io_eff(CID(Window.scale), window_scale_run);
}

#endif

#ifdef CID(Window.paste)

#ifdef __OBJC__

// The general pasteboard's text as UTF-8: at most max bytes, less the bytes
// of a character the cut would split. Only the first max UTF-16 units are
// converted (they are never more bytes than units), less half a pair.
static Term window_paste(Env e, u64 max) {
  @autoreleasepool {
    NSString* text = [NSPasteboard.generalPasteboard
      stringForType:NSPasteboardTypeString];
    if (text == nil) {
      return io_fail(e, ENOENT, "Window.paste: the clipboard holds no text");
    }
    if (text.length > max) {
      u64 units = max;
      if (units > 0
        && CFStringIsSurrogateHighCharacter([text characterAtIndex:units - 1])) {
        units -= 1;
      }
      text = [text substringToIndex:units];
    }
    NSData* data = [text dataUsingEncoding:NSUTF8StringEncoding
      allowLossyConversion:YES];
    const uint8_t* p = data.bytes;
    u64            n = data.length;
    if (n > max) {
      n = max;
      while (n > 0 && (p[n] & 0xC0) == 0x80) {
        n -= 1;
      }
    }
    return io_done(e, io_str(e, (const char*)p, n));
  }
}

#else

static Term window_paste(Env e, u64 max) {
  return io_fail(e, ENOTSUP, "Window.paste: only the Mac's window reads the clipboard");
}

#endif

Term window_paste_run(Env e, Term* f, IoWork* w) {
  return io_tup(e, f[0], window_paste(e, (u32)f[1]));
}

static void __attribute__((constructor)) window_paste_use(void) {
  io_eff(CID(Window.paste), window_paste_run);
}

#endif

#ifdef CID(Window.grab)

#ifdef __OBJC__

static void window_grab(intptr_t at, bool on) {
  NSWindow* win = (__bridge NSWindow*)(void*)at;
  [win.contentView setValue:@(on) forKey:@"grab"];
}

#elif defined(__linux__) && !defined(__ANDROID__)

// The pointer is confined to the window under a blank cursor and warped
// to its centre, where each frame puts it back; only a focused window
// takes it.
static void window_grab(intptr_t at, bool on) {
  BendWin* win = (BendWin*)at;
  Window   focus;
  int      revert;
  XGetInputFocus(win->dpy, &focus, &revert);
  if (on && !win->grab && focus == win->win) {
    char   zero = 0;
    XColor none = { 0 };
    Pixmap pix  = XCreateBitmapFromData(win->dpy, win->win, &zero, 1, 1);
    Cursor cur  = XCreatePixmapCursor(win->dpy, pix, pix, &none, &none, 0, 0);
    win->grab = XGrabPointer(win->dpy, win->win, True, PointerMotionMask
      | ButtonPressMask | ButtonReleaseMask, GrabModeAsync, GrabModeAsync,
      win->win, cur, CurrentTime) == GrabSuccess;
    XFreeCursor(win->dpy, cur);
    XFreePixmap(win->dpy, pix);
    if (win->grab) {
      window_warp(win, win->width / 2, win->height / 2, true);
    }
  } else if (!on && win->grab) {
    XUngrabPointer(win->dpy, CurrentTime);
    win->grab = 0;
  }
  XFlush(win->dpy);
}

#elif defined(_WIN32)

static void window_grab(intptr_t at, bool on) {
  BendWin* win = (BendWin*)at;
  if (on && !win->grab) {
    RECT r;
    GetClientRect(win->hwnd, &r);
    POINT a = { r.left, r.top };
    POINT b = { r.right, r.bottom };
    ClientToScreen(win->hwnd, &a);
    ClientToScreen(win->hwnd, &b);
    RECT clip = { a.x, a.y, b.x, b.y };
    ClipCursor(&clip);
    ShowCursor(FALSE);
    POINT c = { (LONG)win->cw / 2, (LONG)win->ch / 2 };
    ClientToScreen(win->hwnd, &c);
    SetCursorPos(c.x, c.y);
    win->grab = 1;
  } else if (!on && win->grab) {
    ClipCursor(NULL);
    ShowCursor(TRUE);
    win->grab = 0;
  }
}

#else

static void window_grab(intptr_t at, bool on) {
}

#endif

Term window_grab_run(Env e, Term* f, IoWork* w) {
  window_grab((intptr_t)io_hand_v(f[0]), term_aux(f[1]) == CID(True));
  return f[0];
}

static void __attribute__((constructor)) window_grab_use(void) {
  io_eff(CID(Window.grab), window_grab_run);
}

#endif

#ifdef CID(Window.limits)

#ifdef __OBJC__

// Sizes in points. A maximum is held so that the image, at the display's
// scale, stays within Metal's 16384 a side. Equal limits keep the window
// fixed, as Window.open makes it.
static void window_limits(intptr_t at, u32 lw, u32 lh, u32 hw, u32 hh) {
  NSWindow* win  = (__bridge NSWindow*)(void*)at;
  BendView* view = (BendView*)win.contentView;
  CGFloat   top  = 16384 / fmax(1, round(win.backingScaleFactor));
  CGFloat   aw   = fmax(1, fmin(lw, top)), ah = fmax(1, fmin(lh, top));
  CGFloat   bw   = fmax(aw, fmin(hw, top)), bh = fmax(ah, fmin(hh, top));
  view->least = NSMakeSize(aw, ah);
  view->most  = NSMakeSize(bw, bh);
  view->loose = aw != bw || ah != bh;
  [view fit];
}

#else

// X11's window keeps the size it opened with.
static void window_limits(intptr_t at, u32 lw, u32 lh, u32 hw, u32 hh) {
}

#endif

Term window_limits_run(Env e, Term* f, IoWork* w) {
  window_limits((intptr_t)io_hand_v(f[0]), (u32)f[1], (u32)f[2], (u32)f[3], (u32)f[4]);
  return f[0];
}

static void __attribute__((constructor)) window_limits_use(void) {
  io_eff(CID(Window.limits), window_limits_run);
}

#endif

#ifdef CID(Window.size)

// The image's size, in its pixels.
#ifdef __OBJC__

static void window_size(intptr_t at, u32* w, u32* h) {
  BendView* view = (BendView*)((__bridge NSWindow*)(void*)at).contentView;
  *w = (u32)view->draw_size.width;
  *h = (u32)view->draw_size.height;
}

#elif defined(__linux__)

static void window_size(intptr_t at, u32* w, u32* h) {
  BendWin* win = (BendWin*)at;
  *w = win->img->width;
  *h = win->img->height;
}

#else

static void window_size(intptr_t at, u32* w, u32* h) {
  *w = 0;
  *h = 0;
}

#endif

Term window_size_run(Env e, Term* f, IoWork* w) {
  u32 iw, ih;
  window_size((intptr_t)io_hand_v(f[0]), &iw, &ih);
  return io_tup(e, f[0], io_tup(e, (Term)iw, (Term)ih));
}

static void __attribute__((constructor)) window_size_use(void) {
  io_eff(CID(Window.size), window_size_run);
}

#endif

#ifdef CID(Window.zoom)

#ifdef __OBJC__

// The title bar's double click, as the system's settings say: Maximize
// (the default) and Fill zoom, the second time back to the size before;
// Minimize minimizes; None does nothing. Fill has no public call of its
// own, so it zooms as Maximize does. A fixed window has no zoom, and one
// in fullscreen, or on its way in or out, is left as it is.
static void window_zoom(intptr_t at) {
  NSWindow*       win  = (__bridge NSWindow*)(void*)at;
  BendView*       view = (BendView*)win.contentView;
  NSUserDefaults* def  = NSUserDefaults.standardUserDefaults;
  NSString*       act  = [def stringForKey:@"AppleActionOnDoubleClick"];
  if (act == nil) {
    act = [def boolForKey:@"AppleMiniaturizeOnDoubleClick"] ? @"Minimize" : @"Maximize";
  }
  if (win.styleMask & NSWindowStyleMaskFullScreen) {
    return;
  }
#ifdef CID(Window.fullscreen)
  if (view->full_busy) {
    return;
  }
#endif
  if ([act isEqualToString:@"Minimize"]) {
    [win miniaturize:nil];
  } else if (([act isEqualToString:@"Maximize"] || [act isEqualToString:@"Fill"])
    && view->loose) {
    [win zoom:nil];
  }
}

#else

// X11 leaves the title bar to the window manager.
static void window_zoom(intptr_t at) {
}

#endif

Term window_zoom_run(Env e, Term* f, IoWork* w) {
  window_zoom((intptr_t)io_hand_v(f[0]));
  return f[0];
}

static void __attribute__((constructor)) window_zoom_use(void) {
  io_eff(CID(Window.zoom), window_zoom_run);
}

#endif

#ifdef CID(Window.click_time)

#ifdef __OBJC__

// The system's double click: the most ms from a press to the next.
static u32 window_click_time(void) {
  return (u32)lround(NSEvent.doubleClickInterval * 1000);
}

#else

// GTK's default; X11 itself sets none.
static u32 window_click_time(void) {
  return 400;
}

#endif

Term window_click_time_run(Env e, Term* f, IoWork* w) {
  return io_tup(e, f[0], (Term)window_click_time());
}

static void __attribute__((constructor)) window_click_time_use(void) {
  io_eff(CID(Window.click_time), window_click_time_run);
}

#endif

#ifdef CID(Window.close)

#ifdef __OBJC__

static void window_close(intptr_t at) {
  NSWindow* win = CFBridgingRelease((void*)at);
  [win.contentView setValue:@NO forKey:@"grab"];
#ifdef CID(Window.fullscreen)
  // it leaves fullscreen first, after any transition under way; one AppKit
  // never finishes (the display slept) waits 5 s at most
  BendView* view = (BendView*)win.contentView;
  u64       end  = io_tick() + 5000000000ull;
  [view setFullscreen:NO];
  while ((view->full_busy || view->full_dirty) && io_tick() < end) {
    @autoreleasepool {
      NSEvent* ev = [NSApp nextEventMatchingMask:NSEventMaskAny
        untilDate:NSDate.distantPast inMode:NSDefaultRunLoopMode dequeue:YES];
      if (ev != nil) {
        window_send(ev);
      } else {
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.01, true);
      }
      [view fullTick];
    }
  }
#endif
  win.delegate = nil;
  [win close];
}

#elif defined(__linux__) && !defined(__ANDROID__)

static void window_close(intptr_t at) {
  BendWin* win = (BendWin*)at;
  if (win->ic != NULL) {
    XDestroyIC(win->ic);
    XCloseIM(win->im);
  }
  XDestroyImage(win->img);
#ifdef CID(Window.fullscreen)
  if (win->source) {
    window_render.destroy(win->dpy, win->source);
    window_render.destroy(win->dpy, win->target);
    XFreePixmap(win->dpy, win->pix);
  }
#endif
  XCloseDisplay(win->dpy);
  free(win->q.evs);
  free(win);
}

#elif defined(__ANDROID__)

static void window_close(intptr_t at) {
  BendWin* win = (BendWin*)at;
  pthread_mutex_lock(&window_lock);
  if (window_live == win) {
    window_live = NULL;
  }
  pthread_mutex_unlock(&window_lock);
  if (win->win != NULL) {
    ANativeWindow_release(win->win);
  }
  free(win->pix);
  free(win->q.evs);
  free(win);
}

#elif defined(_WIN32)

static void window_close(intptr_t at) {
  BendWin* win = (BendWin*)at;
  if (win->grab) {
    ClipCursor(NULL);
    ShowCursor(TRUE);
  }
  DestroyWindow(win->hwnd);
  free(win->pix);
  free(win->q.evs);
  free(win);
}

#else

static void window_close(intptr_t at) {
}

#endif

Term window_close_run(Env e, Term* f, IoWork* w) {
  window_close((intptr_t)io_hand_v(f[0]));
  return term_pak(CID(Unit), 0);
}

static void __attribute__((constructor)) window_close_use(void) {
  io_eff(CID(Window.close), window_close_run);
}

#endif
