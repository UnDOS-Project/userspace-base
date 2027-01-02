#include <windows.h>
#include <undoscrt/string.h>

#include "private/backend.h"
#include "private/controls.h"
#include "private/ui_internal.h"
#include "private/win_internal.h"

/* Rectangle arithmetic, coordinate mapping, SetWindowPos and MessageBox.
   Window rectangles from the kernel are in screen coordinates; the client
   area sits inside a border of equal width on the left, right and bottom,
   with the caption and menu bar on top. */

static BOOL bad_parameter(void) {
  local_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
  return FALSE;
}

BOOL CopyRect(RECT *destination, const RECT *source) {
  if (!destination || !source) return bad_parameter();
  *destination = *source;
  return TRUE;
}

BOOL SetRectEmpty(RECT *rect) {
  if (!rect) return bad_parameter();
  rect->left = rect->top = rect->right = rect->bottom = 0;
  return TRUE;
}

BOOL IsRectEmpty(const RECT *rect) {
  return !rect || rect->right <= rect->left || rect->bottom <= rect->top;
}

BOOL EqualRect(const RECT *a, const RECT *b) {
  if (!a || !b) return FALSE;
  return a->left == b->left && a->top == b->top && a->right == b->right &&
         a->bottom == b->bottom;
}

BOOL PtInRect(const RECT *rect, POINT point) {
  return rect && point.x >= rect->left && point.x < rect->right &&
         point.y >= rect->top && point.y < rect->bottom;
}

BOOL IntersectRect(RECT *destination, const RECT *a, const RECT *b) {
  if (!destination || !a || !b) return bad_parameter();
  RECT result = {a->left > b->left ? a->left : b->left,
                 a->top > b->top ? a->top : b->top,
                 a->right < b->right ? a->right : b->right,
                 a->bottom < b->bottom ? a->bottom : b->bottom};
  if (IsRectEmpty(&result)) {
    SetRectEmpty(destination);
    return FALSE;
  }
  *destination = result;
  return TRUE;
}

BOOL UnionRect(RECT *destination, const RECT *a, const RECT *b) {
  if (!destination || !a || !b) return bad_parameter();
  if (IsRectEmpty(a) && IsRectEmpty(b)) {
    SetRectEmpty(destination);
    return FALSE;
  }
  if (IsRectEmpty(a)) { *destination = *b; return TRUE; }
  if (IsRectEmpty(b)) { *destination = *a; return TRUE; }
  RECT result = {a->left < b->left ? a->left : b->left,
                 a->top < b->top ? a->top : b->top,
                 a->right > b->right ? a->right : b->right,
                 a->bottom > b->bottom ? a->bottom : b->bottom};
  *destination = result;
  return TRUE;
}

int FrameRect(HDC dc, const RECT *rect, HBRUSH brush) {
  if (!rect) return bad_parameter();
  if (IsRectEmpty(rect)) return TRUE;
  RECT edge = {rect->left, rect->top, rect->right, rect->top + 1};
  if (!FillRect(dc, &edge, brush)) return FALSE;
  edge.top = rect->bottom - 1;
  edge.bottom = rect->bottom;
  if (!FillRect(dc, &edge, brush)) return FALSE;
  edge = (RECT){rect->left, rect->top, rect->left + 1, rect->bottom};
  if (!FillRect(dc, &edge, brush)) return FALSE;
  edge.left = rect->right - 1;
  edge.right = rect->right;
  return FillRect(dc, &edge, brush);
}

/* Screen position of the client area's top-left corner. */
static BOOL client_origin(HWND window, POINT *origin) {
  RECT outer, inner;
  if (!GetWindowRect(window, &outer) || !GetClientRect(window, &inner))
    return FALSE;
  const LONG border = ((outer.right - outer.left) - inner.right) / 2;
  origin->x = outer.left + border;
  origin->y = outer.bottom - border - inner.bottom;
  return TRUE;
}

BOOL ClientToScreen(HWND window, POINT *point) {
  if (!point) return bad_parameter();
  POINT origin;
  if (!client_origin(window, &origin)) return FALSE;
  point->x += origin.x;
  point->y += origin.y;
  return TRUE;
}

BOOL ScreenToClient(HWND window, POINT *point) {
  if (!point) return bad_parameter();
  POINT origin;
  if (!client_origin(window, &origin)) return FALSE;
  point->x -= origin.x;
  point->y -= origin.y;
  return TRUE;
}

/* A NULL window stands for the screen. Returns the vertical offset in the
   high word and the horizontal offset in the low word, as Win32 does. */
int MapWindowPoints(HWND from, HWND to, POINT *points, UINT count) {
  if (!points && count) return bad_parameter();
  POINT a = {0, 0}, b = {0, 0};
  SetLastError(ERROR_SUCCESS);
  if (from && !client_origin(from, &a)) return 0;
  if (to && !client_origin(to, &b)) return 0;
  const LONG dx = a.x - b.x;
  const LONG dy = a.y - b.y;
  for (UINT i = 0; i < count; ++i) {
    points[i].x += dx;
    points[i].y += dy;
  }
  return (int)MAKELONG((WORD)(SHORT)dx, (WORD)(SHORT)dy);
}

/* The kernel keeps no window minimized state for the SDK to read, but a
   minimized window is the only kind with a window rectangle and no client
   area. */
BOOL IsIconic(HWND window) {
  RECT outer, inner;
  if (!GetWindowRect(window, &outer) || !GetClientRect(window, &inner))
    return FALSE;
  return !IsRectEmpty(&outer) && IsRectEmpty(&inner);
}

/* Nor does it report a maximized state, but it gives such a window exactly
   the parent's client area or the screen. */
BOOL IsZoomed(HWND window) {
  RECT outer, area;
  if (!GetWindowRect(window, &outer) || IsIconic(window)) return FALSE;
  HWND parent = GetParent(window);
  if (parent) {
    POINT origin = {0, 0};
    if (!GetClientRect(parent, &area) || !ClientToScreen(parent, &origin)) return FALSE;
    (void)OffsetRect(&area, origin.x, origin.y);
  } else {
    (void)SetRect(&area, 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
  }
  return EqualRect(&outer, &area);
}

LRESULT CallWindowProc(WNDPROC procedure, HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
  return (procedure ? procedure : DefWindowProc)(window, message, wParam, lParam);
}

int MulDiv(int value, int numerator, int denominator) {
  if (!denominator) return -1;
  int64_t product = (int64_t)value * numerator;
  int64_t divisor = denominator;
  if (divisor < 0) {
    divisor = -divisor;
    product = -product;
  }
  const int64_t result = (product + (product < 0 ? -divisor / 2 : divisor / 2)) / divisor;
  return result > INT32_MAX || result < -INT32_MAX ? -1 : (int)result;
}

/* The kernel repaints through the queue; WM_PAINT arrives with the next
   GetMessage, so there is nothing to force here. */
BOOL UpdateWindow(HWND window) {
  if (!IsWindow(window)) {
    local_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_WINDOW_HANDLE);
    return FALSE;
  }
  return TRUE;
}

/* Z-order is not exposed by the kernel, so insertAfter is accepted and
   ignored. Position and size are taken relative to the parent's client
   area, as MoveWindow takes them. */
BOOL SetWindowPos(HWND window, HWND insertAfter, int x, int y, int width,
                  int height, UINT flags) {
  (void)insertAfter;
  if (!IsWindow(window)) {
    local_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_WINDOW_HANDLE);
    return FALSE;
  }
  if ((flags & SWP_SHOWWINDOW) && (flags & SWP_HIDEWINDOW)) return bad_parameter();
  if ((flags & (SWP_NOMOVE | SWP_NOSIZE)) != (SWP_NOMOVE | SWP_NOSIZE)) {
    RECT rect;
    if (!GetWindowRect(window, &rect)) return FALSE;
    if (flags & SWP_NOMOVE) {
      POINT corner = {rect.left, rect.top};
      HWND parent = GetParent(window);
      if (parent) ScreenToClient(parent, &corner);
      x = corner.x;
      y = corner.y;
    }
    if (flags & SWP_NOSIZE) {
      width = rect.right - rect.left;
      height = rect.bottom - rect.top;
    }
    if (!MoveWindow(window, x, y, width, height, !(flags & SWP_NOREDRAW)))
      return FALSE;
  }
  if (flags & SWP_SHOWWINDOW) ShowWindow(window, SW_SHOW);
  if (flags & SWP_HIDEWINDOW) ShowWindow(window, SW_HIDE);
  return TRUE;
}

BOOL MessageBeep(UINT type) {
  (void)type;
  return TRUE;
}

/* There is no window DC outside BeginPaint in the kernel yet. */
/* MessageBox builds a DLGTEMPLATE in memory: one static text item and a
   row of buttons, laid out in dialog units. */
#define MB_TEMPLATE_WORDS 2048
#define MB_TEXT_ID 0xFFFF

typedef struct MessageBoxLayout {
  WORD words[MB_TEMPLATE_WORDS];
  size_t used;
  BOOL overflow;
} MessageBoxLayout;

static void put_word(MessageBoxLayout *layout, WORD value) {
  if (layout->used >= MB_TEMPLATE_WORDS) {
    layout->overflow = TRUE;
    return;
  }
  layout->words[layout->used++] = value;
}

static void put_dword(MessageBoxLayout *layout, DWORD value) {
  put_word(layout, LOWORD(value));
  put_word(layout, HIWORD(value));
}

/* UTF-8 to UTF-16; malformed bytes become '?'. */
static void put_text(MessageBoxLayout *layout, const char *text) {
  const unsigned char *p = (const unsigned char *)text;
  while (*p) {
    uint32_t c = *p++;
    int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    if (c >= 0x80 && c < 0xC0) c = '?';
    else if (extra) {
      c &= 0x3Fu >> extra;
      for (; extra && (*p & 0xC0) == 0x80; --extra) c = (c << 6) | (*p++ & 0x3F);
      if (extra) c = '?';
    }
    if (c >= 0x10000) {
      c -= 0x10000;
      put_word(layout, (WORD)(0xD800 + (c >> 10)));
      put_word(layout, (WORD)(0xDC00 + (c & 0x3FF)));
    } else put_word(layout, (WORD)c);
  }
  put_word(layout, 0);
}

static void align_dword(MessageBoxLayout *layout) {
  if (layout->used & 1) put_word(layout, 0);
}

static void put_item(MessageBoxLayout *layout, DWORD style, short x, short y,
                     short cx, short cy, WORD id, WORD classOrdinal,
                     const char *text) {
  align_dword(layout);
  put_dword(layout, style | WS_CHILD | WS_VISIBLE);
  put_dword(layout, 0);
  put_word(layout, (WORD)x);
  put_word(layout, (WORD)y);
  put_word(layout, (WORD)cx);
  put_word(layout, (WORD)cy);
  put_word(layout, id);
  put_word(layout, 0xFFFF);
  put_word(layout, classOrdinal);
  put_text(layout, text);
  put_word(layout, 0);
}

typedef struct MessageBoxButtons {
  int count;
  int ids[3];
  const char *labels[3];
  BOOL cancellable;
} MessageBoxButtons;

static BOOL buttons_for(UINT type, MessageBoxButtons *buttons) {
  static const int ids[][3] = {
      {IDOK}, {IDOK, IDCANCEL}, {IDABORT, IDRETRY, IDIGNORE},
      {IDYES, IDNO, IDCANCEL}, {IDYES, IDNO}, {IDRETRY, IDCANCEL}};
  static const int counts[] = {1, 2, 3, 3, 2, 2};
  const UINT kind = type & MB_TYPEMASK;
  if (kind > MB_RETRYCANCEL) return FALSE;
  buttons->count = counts[kind];
  buttons->cancellable = FALSE;
  for (int i = 0; i < buttons->count; ++i) {
    const int id = ids[kind][i];
    buttons->ids[i] = id;
    if (id == IDCANCEL) buttons->cancellable = TRUE;
    buttons->labels[i] = id == IDOK ? "OK" : id == IDCANCEL ? "Cancel"
        : id == IDABORT ? "&Abort" : id == IDRETRY ? "&Retry"
        : id == IDIGNORE ? "&Ignore" : id == IDYES ? "&Yes" : "&No";
  }
  /* A lone OK button also closes on Esc. */
  if (kind == MB_OK) buttons->cancellable = TRUE;
  return TRUE;
}

typedef struct MessageBoxState {
  MessageBoxButtons buttons;
  int defaultId;
} MessageBoxState;

static INT_PTR CALLBACK message_box_proc(HWND dialog, UINT message,
                                         WPARAM wParam, LPARAM lParam) {
  if (message == WM_INITDIALOG) {
    SetWindowLongPtr(dialog, DWLP_USER, lParam);
    const MessageBoxState *initial = (const MessageBoxState *)lParam;
    HWND button = GetDlgItem(dialog, initial->defaultId);
    if (!button) return TRUE;
    SetFocus(button);
    return FALSE;
  }
  if (message != WM_COMMAND) return FALSE;
  const MessageBoxState *state =
      (const MessageBoxState *)GetWindowLongPtr(dialog, DWLP_USER);
  const int id = LOWORD(wParam);
  for (int i = 0; state && i < state->buttons.count; ++i) {
    if (state->buttons.ids[i] == id) {
      EndDialog(dialog, id);
      return TRUE;
    }
  }
  if (id == IDCANCEL && state && state->buttons.cancellable) {
    EndDialog(dialog, state->buttons.ids[state->buttons.count - 1] == IDCANCEL
                          ? IDCANCEL : state->buttons.ids[0]);
    return TRUE;
  }
  return FALSE;
}

/* Screen size and dialog base units for the MessageBox layout. maxWidth and
   maxHeight are the largest client size, in dialog units, that keeps the
   caption and frame on the screen. */
typedef struct MessageBoxMetrics {
  LONG screenWidth, screenHeight, baseX, baseY;
  int maxWidth, maxHeight;
} MessageBoxMetrics;

static void message_box_metrics(MessageBoxMetrics *metrics) {
  metrics->screenWidth = GetSystemMetrics(SM_CXSCREEN);
  metrics->screenHeight = GetSystemMetrics(SM_CYSCREEN);
  if (metrics->screenWidth <= 0 || metrics->screenHeight <= 0) {
    metrics->screenWidth = 640;
    metrics->screenHeight = 480;
  }
  const LONG units = GetDialogBaseUnits();
  metrics->baseX = LOWORD(units) ? LOWORD(units) : 8;
  metrics->baseY = HIWORD(units) ? HIWORD(units) : 16;
  const LONG width = metrics->screenWidth - 2 * GetSystemMetrics(SM_CXBORDER);
  const LONG height = metrics->screenHeight - GetSystemMetrics(SM_CYCAPTION) -
                      2 * GetSystemMetrics(SM_CYBORDER);
  metrics->maxWidth = width > 0 ? (int)(width * 4 / metrics->baseX) : 1;
  metrics->maxHeight = height > 0 ? (int)(height * 8 / metrics->baseY) : 1;
  if (metrics->maxWidth > 0x7FFF) metrics->maxWidth = 0x7FFF;
  if (metrics->maxHeight > 0x7FFF) metrics->maxHeight = 0x7FFF;
}

/* Pixels to dialog units, rounded up: the dialog maps units to pixels
   rounded down, so the mapped size is never less than the measured size. */
static int pixels_to_units(LONG pixels, LONG base, LONG scale) {
  return (int)((pixels * scale + base - 1) / base);
}

/* Measures the text with the font and flags that the SS_LEFT static control
   paints with. Lines wrap at words and at '\n' when they are wider than 5/8
   of the screen (classic Win32 ratio, unverified). A word that is wider than
   the limit is clipped. The result is in dialog units. */
static void message_box_text_size(const MessageBoxMetrics *metrics,
                                  const char *text, int margin, int *width,
                                  int *height) {
  const LONG marginPixels = margin * metrics->baseX / 4;
  LONG limit = metrics->screenWidth * 5 / 8 - 2 * marginPixels;
  if (limit < 1) limit = 1;
  char shown[UI_CONTROL_TEXT_BYTES];
  ui_copy_text(shown, sizeof(shown), text);
  const DWORD error = GetLastError();
  LONG pixelWidth = limit, pixelHeight = 0;
  BOOL measured = FALSE;
  HDC dc = CreateCompatibleDC(NULL);
  if (dc) {
    RECT rect = {0, 0, limit, 0};
    if (DrawText(dc, shown, -1, &rect, DT_LEFT | DT_WORDBREAK | DT_CALCRECT) >
        0) {
      pixelWidth = rect.right < limit ? rect.right : limit;
      pixelHeight = rect.bottom;
      measured = TRUE;
    }
    (void)DeleteDC(dc);
  }
  if (!measured) {
    /* Estimate with the base units so that the box still shows the text. */
    LONG lines = 1, column = 0, longest = 0;
    for (const char *p = shown; *p; ++p) {
      if (*p == '\n') {
        ++lines;
        column = 0;
      } else if (++column > longest) longest = column;
    }
    lines += longest * metrics->baseX / limit;
    pixelHeight = lines * metrics->baseY;
  }
  SetLastError(error);
  *width = pixels_to_units(pixelWidth, metrics->baseX, 4);
  *height = pixels_to_units(pixelHeight, metrics->baseY, 8);
}

int MessageBox(HWND owner, LPCSTR text, LPCSTR caption, UINT type) {
  MessageBoxState state;
  if (!buttons_for(type, &state.buttons)) {
    bad_parameter();
    return 0;
  }
  if (!text) text = "";
  if (!caption) caption = "Error";
  const int buttonWidth = 40, buttonGap = 6, buttonHeight = 14, margin = 8;
  const int buttonsWidth = state.buttons.count * buttonWidth +
                           (state.buttons.count - 1) * buttonGap;
  MessageBoxMetrics metrics;
  message_box_metrics(&metrics);
  int textWidth, textHeight;
  message_box_text_size(&metrics, text, margin, &textWidth, &textHeight);
  int width = (textWidth > buttonsWidth ? textWidth : buttonsWidth) + 2 * margin;
  int height = margin + textHeight + margin + buttonHeight + margin;
  if (width > metrics.maxWidth) {
    width = metrics.maxWidth;
    if (textWidth > width - 2 * margin)
      textWidth = width - 2 * margin > 1 ? width - 2 * margin : 1;
  }
  if (height > metrics.maxHeight) {
    textHeight = metrics.maxHeight - (3 * margin + buttonHeight);
    if (textHeight < 0) textHeight = 0;
    height = margin + textHeight + margin + buttonHeight + margin;
  }
  UINT defaultIndex = (type & MB_DEFMASK) >> 8;
  if (defaultIndex >= (UINT)state.buttons.count) defaultIndex = 0;
  state.defaultId = state.buttons.ids[defaultIndex];

  MessageBoxLayout *layout = (MessageBoxLayout *)LocalAlloc(LMEM_ZEROINIT, sizeof(MessageBoxLayout));
  if (!layout) return 0;
  put_dword(layout, WS_POPUP | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME);
  put_dword(layout, 0);
  put_word(layout, (WORD)(1 + state.buttons.count));
  put_word(layout, 0);
  put_word(layout, 0);
  put_word(layout, (WORD)width);
  put_word(layout, (WORD)height);
  put_word(layout, 0);
  put_word(layout, 0);
  put_text(layout, caption);
  put_item(layout, SS_LEFT, margin, margin, (short)textWidth, (short)textHeight,
           MB_TEXT_ID, 0x0082, text);
  int x = (width - buttonsWidth) / 2;
  if (x < 0) x = 0;
  for (int i = 0; i < state.buttons.count; ++i) {
    const DWORD style = WS_TABSTOP | ((UINT)i == defaultIndex ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON) |
                        (i == 0 ? WS_GROUP : 0);
    put_item(layout, style, (short)x, (short)(height - margin - buttonHeight),
             (short)buttonWidth, (short)buttonHeight, (WORD)state.buttons.ids[i],
             0x0080, state.buttons.labels[i]);
    x += buttonWidth + buttonGap;
  }
  int result = 0;
  if (layout->overflow) bad_parameter();
  else {
    const INT_PTR chosen = DialogBoxIndirectParam(
        NULL, (LPCDLGTEMPLATE)layout->words, owner, message_box_proc,
        (LPARAM)&state);
    result = chosen > 0 ? (int)chosen : 0;
  }
  LocalFree(layout);
  return result;
}
