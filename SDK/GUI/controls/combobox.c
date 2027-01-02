#include <windows.h>
#include <undoscrt/string.h>

#include "../private/controls.h"

/* COMBOBOX: an EDIT (not for CBS_DROPDOWNLIST) and a LISTBOX. The list of
   CBS_SIMPLE is a child; otherwise it is a top-level window, so that it can
   cover the controls below it. SetFocus raises the window it is given, so an
   open list keeps the focus and passes what is typed to the field. */

#define BUTTON_WIDTH 16
#define FIELD_MARGIN 3

static DWORD kind(HWND window) { return ui_control_style(window) & 3u; }
static HWND list_of(const ControlRecord *control) { return hwnd_from_value(control->list); }
static HWND edit_of(const ControlRecord *control) { return hwnd_from_value(control->edit); }
static LONG field_height(void) { return ui_control_line_height() + 2 * FIELD_MARGIN; }

static int selection(const ControlRecord *control) {
  return (int)SendMessage(list_of(control), LB_GETCURSEL, 0, 0);
}

static void item_text(const ControlRecord *control, int index, char *out) {
  out[0] = '\0';
  if (index >= 0 && SendMessage(list_of(control), LB_GETTEXTLEN, (WPARAM)index, 0) < UI_CONTROL_TEXT_BYTES)
    (void)SendMessage(list_of(control), LB_GETTEXT, (WPARAM)index, (LPARAM)(uintptr_t)out);
}

/* Shows the selected item in the field. */
static void show_selection(HWND window, const ControlRecord *control) {
  if (control->edit) {
    char text[UI_CONTROL_TEXT_BYTES];
    item_text(control, selection(control), text);
    (void)SendMessage(edit_of(control), WM_SETTEXT, 0, (LPARAM)(uintptr_t)text);
  }
  (void)InvalidateRect(window, NULL, TRUE);
}

static HWND field_of(HWND window, const ControlRecord *control) {
  return control->edit ? edit_of(control) : window;
}

static void close_list(HWND window, ControlRecord *control, BOOL accept) {
  if (!control->dropped) return;
  control->dropped = FALSE;
  if (GetFocus() == list_of(control)) {
    control->refocus = TRUE;
    (void)SetFocus(field_of(window, control));
  }
  (void)ShowWindow(list_of(control), SW_HIDE);
  if (!accept && selection(control) != control->before) {
    (void)SendMessage(list_of(control), LB_SETCURSEL, (WPARAM)control->before, 0);
    show_selection(window, control);
  }
  (void)InvalidateRect(window, NULL, TRUE);
  ui_control_notify(window, accept ? CBN_SELENDOK : CBN_SELENDCANCEL);
  ui_control_notify(window, CBN_CLOSEUP);
}

static void list_rect(HWND window, const ControlRecord *control, RECT *rect) {
  RECT field;
  (void)GetWindowRect(window, &field);
  const LONG item = (LONG)SendMessage(list_of(control), LB_GETITEMHEIGHT, 0, 0);
  const LONG count = (LONG)SendMessage(list_of(control), LB_GETCOUNT, 0, 0);
  RECT outer, inner; /* the list's own border */
  (void)GetWindowRect(list_of(control), &outer);
  (void)GetClientRect(list_of(control), &inner);
  LONG height = (count ? count : 1) * item + (outer.bottom - outer.top) - (inner.bottom - inner.top);
  if (height > control->listHeight) height = control->listHeight;
  LONG top = field.bottom;
  if (top + height > GetSystemMetrics(SM_CYSCREEN) && field.top >= height) top = field.top - height;
  (void)SetRect(rect, field.left, top, field.right, top + height);
}

static void open_list(HWND window, ControlRecord *control) {
  if (control->dropped || kind(window) == CBS_SIMPLE) return;
  ui_control_notify(window, CBN_DROPDOWN); /* the program may fill the list here */
  RECT rect;
  list_rect(window, control, &rect);
  control->before = selection(control);
  control->dropped = TRUE;
  (void)MoveWindow(list_of(control), rect.left, rect.top, rect.right - rect.left,
                   rect.bottom - rect.top, TRUE);
  (void)ShowWindow(list_of(control), SW_SHOW);
  (void)SetFocus(list_of(control));
  (void)InvalidateRect(window, NULL, TRUE);
}

/* A selection made by the user rather than by a message. */
static void choose(HWND window, ControlRecord *control, int index) {
  const int count = (int)SendMessage(list_of(control), LB_GETCOUNT, 0, 0);
  if (!count) return;
  if (index >= count) index = count - 1;
  if (index < 0) index = 0;
  if (index == selection(control)) return;
  (void)SendMessage(list_of(control), LB_SETCURSEL, (WPARAM)index, 0);
  show_selection(window, control);
  ui_control_notify(window, CBN_SELCHANGE);
}

void ui_combobox_part_notify(HWND window, HWND part, UINT code) {
  ControlRecord *control = ui_control(window);
  if (!control) return;
  if (hwnd_value(part) == control->edit) {
    switch (code) {
      case EN_CHANGE: ui_control_notify(window, CBN_EDITCHANGE); break;
      case EN_UPDATE: ui_control_notify(window, CBN_EDITUPDATE); break;
      case EN_SETFOCUS:
        if (!control->refocus && !control->dropped) ui_control_notify(window, CBN_SETFOCUS);
        control->refocus = FALSE;
        break;
      case EN_KILLFOCUS:
        if (GetFocus() == list_of(control)) break;
        close_list(window, control, FALSE);
        ui_control_notify(window, CBN_KILLFOCUS);
        break;
      default: break;
    }
    return;
  }
  switch (code) {
    case LBN_SELCHANGE:
      show_selection(window, control);
      close_list(window, control, TRUE);
      ui_control_notify(window, CBN_SELCHANGE);
      break;
    case LBN_DBLCLK:
      if (kind(window) == CBS_SIMPLE) ui_control_notify(window, CBN_DBLCLK);
      break;
    case LBN_KILLFOCUS: {
      const HWND focus = GetFocus();
      if (!control->dropped || focus == window || focus == edit_of(control) || focus == part) break;
      close_list(window, control, FALSE);
      ui_control_notify(window, CBN_KILLFOCUS);
      break;
    }
    default: break;
  }
}

BOOL ui_combobox_key(HWND window, WPARAM key) {
  ControlRecord *control = ui_control(window);
  if (!control) return FALSE;
  const int current = selection(control);
  switch (key) {
    case VK_UP: choose(window, control, current - 1); return TRUE;
    case VK_DOWN: choose(window, control, current + 1); return TRUE;
    case VK_PRIOR: choose(window, control, current - 8); return TRUE;
    case VK_NEXT: choose(window, control, current + 8); return TRUE;
    case VK_F4:
      if (control->dropped) close_list(window, control, TRUE);
      else open_list(window, control);
      return TRUE;
    case VK_RETURN:
    case VK_ESCAPE:
      if (!control->dropped) return FALSE;
      close_list(window, control, key == VK_RETURN);
      return TRUE;
    default: return FALSE;
  }
}

void ui_combobox_list_input(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
  ControlRecord *control = ui_control(window);
  if (control) (void)SendMessage(field_of(window, control), message, wParam, lParam);
}

static void paint(HWND window, ControlRecord *control) {
  PAINTSTRUCT ps;
  HDC dc = BeginPaint(window, &ps);
  if (!dc) return;
  RECT client;
  (void)GetClientRect(window, &client);
  const DWORD type = kind(window);
  if (type != CBS_SIMPLE) {
    const BOOL enabled = IsWindowEnabled(window);
    RECT button = client, field = client;
    field.right = button.left = client.right - BUTTON_WIDTH;
    if (type == CBS_DROPDOWNLIST) {
      const BOOL focused = GetFocus() == window && !control->dropped;
      char text[UI_CONTROL_TEXT_BYTES];
      item_text(control, selection(control), text);
      ui_control_fill(dc, &field, enabled ? COLOR_WINDOW : COLOR_BTNFACE);
      ui_control_frame(dc, &field, COLOR_WINDOWFRAME);
      RECT inner = field;
      (void)InflateRect(&inner, -2, -2);
      if (focused) ui_control_fill(dc, &inner, COLOR_HIGHLIGHT);
      HFONT previous = ui_control_select_font(dc, control);
      SetBkMode(dc, TRANSPARENT);
      SetTextColor(dc, GetSysColor(!enabled ? COLOR_GRAYTEXT
                                            : focused ? COLOR_HIGHLIGHTTEXT : COLOR_WINDOWTEXT));
      (void)TextOut(dc, field.left + FIELD_MARGIN, field.top + FIELD_MARGIN, text, (int)strlen(text));
      if (previous) (void)SelectObject(dc, previous);
    }
    ui_control_fill(dc, &button, COLOR_BTNFACE);
    ui_control_edge(dc, &button, !control->dropped);
    for (int row = 0; row < 4; ++row) { /* down arrow */
      RECT line;
      const LONG x = (button.left + button.right) / 2, y = (button.top + button.bottom) / 2 - 2 + row;
      (void)SetRect(&line, x - 3 + row, y, x + 4 - row, y + 1);
      ui_control_fill(dc, &line, enabled ? COLOR_BTNTEXT : COLOR_GRAYTEXT);
    }
  }
  (void)EndPaint(window, &ps);
}

/* Takes the drop-down height out of the window, and places the parts. */
static void layout(HWND window, ControlRecord *control) {
  RECT rect;
  if (!GetWindowRect(window, &rect)) return;
  const LONG width = rect.right - rect.left, height = rect.bottom - rect.top, field = field_height();
  if (kind(window) == CBS_SIMPLE) {
    (void)MoveWindow(edit_of(control), 0, 0, width, field, TRUE);
    (void)MoveWindow(list_of(control), 0, field, width, height > field ? height - field : 1, TRUE);
    return;
  }
  if (height != field) {
    if (height > field) control->listHeight = height - field;
    POINT corner = {rect.left, rect.top};
    HWND parent = GetParent(window);
    if (parent) (void)ScreenToClient(parent, &corner);
    (void)MoveWindow(window, corner.x, corner.y, width, field, TRUE);
  }
  if (control->edit) (void)MoveWindow(edit_of(control), 0, 0, width - BUTTON_WIDTH, field, TRUE);
}

static LRESULT create(HWND window, ControlRecord *control) {
  const DWORD style = ui_control_style(window), type = style & 3u;
  if (!type) return -1;
  control->listHeight = 8 * ui_control_line_height();
  const DWORD list = LBS_NOTIFY | (style & WS_VSCROLL) | ((style & CBS_SORT) ? LBS_SORT : 0);
  HWND part = CreateWindow(WC_LISTBOX, "",
                           WS_BORDER | (type == CBS_SIMPLE ? WS_CHILD | WS_VISIBLE : 0), 0, 0, 32, 32,
                           type == CBS_SIMPLE ? window : NULL,
                           type == CBS_SIMPLE ? (HMENU)(uintptr_t)1000 : NULL, NULL, NULL);
  ControlRecord *record = part ? ui_control(part) : NULL;
  if (!record) {
    if (part) (void)DestroyWindow(part);
    return -1;
  }
  /* CreateWindow takes control styles for child windows only. */
  window_by_handle(record->handle)->style |= list;
  record->owner = control->handle;
  control->list = record->handle;
  if (type != CBS_DROPDOWNLIST) {
    part = CreateWindow(WC_EDIT, control->text, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
                        0, 0, 32, field_height(), window, (HMENU)(uintptr_t)1001, NULL, NULL);
    record = part ? ui_control(part) : NULL;
    if (!record) return -1; /* WM_DESTROY removes the list */
    record->owner = control->handle;
    control->edit = record->handle;
  }
  layout(window, control);
  return 0;
}

/* List box message with the same parameters, or 0. */
static UINT list_message(UINT message) {
  switch (message) {
    case CB_ADDSTRING: return LB_ADDSTRING;
    case CB_INSERTSTRING: return LB_INSERTSTRING;
    case CB_GETCOUNT: return LB_GETCOUNT;
    case CB_GETCURSEL: return LB_GETCURSEL;
    case CB_GETLBTEXT: return LB_GETTEXT;
    case CB_GETLBTEXTLEN: return LB_GETTEXTLEN;
    case CB_FINDSTRING: return LB_FINDSTRING;
    case CB_FINDSTRINGEXACT: return LB_FINDSTRINGEXACT;
    case CB_GETITEMDATA: return LB_GETITEMDATA;
    case CB_SETITEMDATA: return LB_SETITEMDATA;
    case CB_DELETESTRING: return LB_DELETESTRING;
    case CB_RESETCONTENT: return LB_RESETCONTENT;
    case CB_SELECTSTRING: return LB_SELECTSTRING;
    case CB_SETCURSEL: return LB_SETCURSEL;
    default: return 0;
  }
}

LRESULT CALLBACK ui_combobox_proc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
  ControlRecord *control = ui_control(window);
  if (!control) return DefWindowProc(window, message, wParam, lParam);
  if (message == WM_CREATE) return control->list ? 0 : create(window, control);
  if (!control->list) return DefWindowProc(window, message, wParam, lParam);
  const UINT mapped = list_message(message);
  if (mapped) {
    const LRESULT result = SendMessage(list_of(control), mapped, wParam, lParam);
    if (message == CB_SETCURSEL || message == CB_SELECTSTRING || message == CB_RESETCONTENT ||
        message == CB_DELETESTRING) {
      if (message == CB_DELETESTRING && control->edit) return result;
      if (message == CB_SELECTSTRING && result == LB_ERR) return CB_ERR;
      show_selection(window, control);
    }
    return message == CB_SETCURSEL && result != LB_ERR ? (LRESULT)wParam : result;
  }
  switch (message) {
    case WM_DESTROY: {
      const uint32_t list = control->list;
      control->list = 0;
      if (kind(window) != CBS_SIMPLE) (void)DestroyWindow(hwnd_from_value(list));
      return 0;
    }
    case WM_PAINT: paint(window, control); return 0;
    case WM_SIZE: layout(window, control); return 0;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
      if (!IsWindowEnabled(window)) return 0;
      if (control->dropped) close_list(window, control, FALSE);
      else open_list(window, control);
      return 0;
    case WM_KEYDOWN: (void)ui_combobox_key(window, wParam); return 0;
    case WM_SYSKEYDOWN:
      if (wParam == VK_DOWN || wParam == VK_UP) return ui_combobox_key(window, VK_F4) ? 0 : 1;
      return DefWindowProc(window, message, wParam, lParam);
    case WM_CHAR:
      if (wParam > 0x20 && wParam <= 0xFF) {
        const char start[2] = {(char)wParam, '\0'};
        const int found = (int)SendMessage(list_of(control), LB_FINDSTRING, (WPARAM)selection(control),
                                           (LPARAM)(uintptr_t)start);
        if (found >= 0) choose(window, control, found);
      }
      return 0;
    case WM_SETFOCUS:
      if (control->edit) (void)SetFocus(edit_of(control));
      else {
        if (!control->refocus && !control->dropped) ui_control_notify(window, CBN_SETFOCUS);
        control->refocus = FALSE;
      }
      (void)InvalidateRect(window, NULL, TRUE);
      return 0;
    case WM_KILLFOCUS:
      (void)InvalidateRect(window, NULL, TRUE);
      if (control->edit || GetFocus() == list_of(control)) return 0;
      close_list(window, control, FALSE);
      ui_control_notify(window, CBN_KILLFOCUS);
      return 0;
    case WM_GETDLGCODE:
      return control->dropped ? DLGC_WANTALLKEYS : DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_ENABLE:
      if (control->edit) (void)EnableWindow(edit_of(control), wParam != 0);
      (void)InvalidateRect(window, NULL, TRUE);
      return 0;
    case WM_SETFONT:
      if (control->edit) (void)SendMessage(edit_of(control), message, wParam, lParam);
      (void)SendMessage(list_of(control), message, wParam, lParam);
      return ui_control_text_message(control, message, wParam, lParam);
    case WM_GETFONT: return ui_control_text_message(control, message, wParam, lParam);
    case WM_SETTEXT:
      return control->edit ? SendMessage(edit_of(control), message, wParam, lParam) : CB_ERR;
    case WM_GETTEXT:
    case WM_GETTEXTLENGTH:
      if (control->edit) return SendMessage(edit_of(control), message, wParam, lParam);
      item_text(control, selection(control), control->text);
      return ui_control_text_message(control, message, wParam, lParam);
    case CB_LIMITTEXT:
      if (control->edit) (void)SendMessage(edit_of(control), EM_LIMITTEXT, wParam, 0);
      return TRUE;
    case CB_GETEDITSEL:
      return control->edit ? SendMessage(edit_of(control), EM_GETSEL, wParam, lParam) : CB_ERR;
    case CB_SETEDITSEL:
      if (!control->edit) return CB_ERR;
      (void)SendMessage(edit_of(control), EM_SETSEL, (WPARAM)(SHORT)LOWORD(lParam), (SHORT)HIWORD(lParam));
      return TRUE;
    case CB_SHOWDROPDOWN:
      if (wParam) open_list(window, control);
      else close_list(window, control, TRUE);
      return TRUE;
    case CB_GETDROPPEDSTATE: return control->dropped;
    case CB_GETDROPPEDCONTROLRECT:
      if (!lParam) return FALSE;
      list_rect(window, control, (RECT *)(uintptr_t)lParam);
      return TRUE;
    case CB_GETITEMHEIGHT:
      return (int)wParam == -1 ? field_height() : SendMessage(list_of(control), LB_GETITEMHEIGHT, wParam, 0);
    case CB_SETITEMHEIGHT:
      return (int)wParam == -1 ? CB_ERR
                               : SendMessage(list_of(control), LB_SETITEMHEIGHT, wParam, lParam);
    default: return DefWindowProc(window, message, wParam, lParam);
  }
}
