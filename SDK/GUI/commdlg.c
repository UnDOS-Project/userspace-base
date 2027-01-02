#include <commdlg.h>
#include <undoscrt/string.h>

#include "private/backend.h"
#include "private/ui_internal.h"

/* GetOpenFileName and GetSaveFileName: one dialog with a name field, a list
   of directories ("[NAME]") and files, and a filter list. */

enum { ID_NAME = 100, ID_LIST, ID_FILTER, ID_FOLDER };
enum { WIDTH = 340, HEIGHT = 300, MARGIN = 10, BUTTON = 70 };

typedef struct FileDialog {
  OPENFILENAME *parameters;
  BOOL save;
  char directory[MAX_PATH];
  char pattern[MAX_PATH];
} FileDialog;

static DWORD dialogError;

DWORD CommDlgExtendedError(void) { return dialogError; }

static const char *last_component(const char *path) {
  const char *name = path;
  for (; *path; ++path)
    if (*path == '/' || *path == '\\') name = path + 1;
  return name;
}

static BOOL is_directory(const char *path) {
  if (!strcmp(path, "/")) return TRUE;
  const DWORD attributes = GetFileAttributes(path);
  return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

static BOOL has_wildcard(const char *text) { return strchr(text, '*') || strchr(text, '?'); }

static BOOL join(const char *directory, const char *name, char *out) {
  if (*name == '/' || *name == '\\') {
    const DWORD length = GetFullPathName(name, MAX_PATH, out, NULL);
    return length && length < MAX_PATH;
  }
  char path[MAX_PATH];
  if (strlen(directory) + strlen(name) + 2 > sizeof(path)) return FALSE;
  (void)lstrcpy(path, directory);
  if (path[strlen(path) - 1] != '/') (void)lstrcat(path, "/");
  (void)lstrcat(path, name);
  const DWORD length = GetFullPathName(path, MAX_PATH, out, NULL);
  return length && length < MAX_PATH;
}

static void add_matches(HWND dialog, const FileDialog *state, const char *pattern, BOOL directories) {
  char path[MAX_PATH], entry[MAX_PATH + 3];
  WIN32_FIND_DATA found;
  if (!join(state->directory, pattern, path)) return;
  HANDLE find = FindFirstFile(path, &found);
  if (find == INVALID_HANDLE_VALUE) return;
  HWND list = GetDlgItem(dialog, ID_LIST);
  do {
    const BOOL directory = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    if (directory != directories || !strcmp(found.cFileName, ".") || !strcmp(found.cFileName, "..") ||
        (found.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN)) continue;
    (void)wsprintf(entry, directory ? "[%s]" : "%s", found.cFileName);
    if (SendMessage(list, LB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)(uintptr_t)entry) == LB_ERR)
      (void)SendMessage(list, LB_ADDSTRING, 0, (LPARAM)(uintptr_t)entry);
  } while (FindNextFile(find, &found));
  (void)FindClose(find);
}

static void fill(HWND dialog, const FileDialog *state) {
  HWND list = GetDlgItem(dialog, ID_LIST);
  (void)SendMessage(list, LB_RESETCONTENT, 0, 0);
  if (strcmp(state->directory, "/") != 0) (void)SendMessage(list, LB_ADDSTRING, 0, (LPARAM)(uintptr_t)"[..]");
  add_matches(dialog, state, "*", TRUE);
  const char *cursor = state->pattern;
  while (*cursor) { /* "*.KSC;*.TXT" */
    char one[MAX_PATH];
    size_t length = 0;
    while (*cursor == ' ' || *cursor == ';') ++cursor;
    while (*cursor && *cursor != ';') one[length++] = *cursor++;
    one[length] = '\0';
    if (length) add_matches(dialog, state, one, FALSE);
  }
  (void)SetDlgItemText(dialog, ID_FOLDER, state->directory);
  (void)InvalidateRect(list, NULL, TRUE);
}

static void complain(HWND dialog, const char *format, const char *path) {
  char text[MAX_PATH + 64];
  (void)wsprintf(text, format, path);
  (void)MessageBox(dialog, text, "File", MB_OK | MB_ICONEXCLAMATION);
}

static BOOL short_name(const char *name) {
  for (const char *c = name; *c; ++c)
    if (strchr(" \"*+,:;<=>?[]|", *c)) return FALSE;
  const char *dot = strchr(name, '.');
  const size_t base = dot ? (size_t)(dot - name) : strlen(name);
  return base >= 1 && base <= 8 && (!dot || (strlen(dot + 1) <= 3 && !strchr(dot + 1, '.')));
}

/* TRUE when the path in `path` is acceptable as the result. */
static BOOL check(HWND dialog, const FileDialog *state, const char *path) {
  const DWORD flags = state->parameters->Flags;
  char parent[MAX_PATH];
  (void)lstrcpy(parent, path);
  char *name = parent + (last_component(path) - path);
  if (name > parent + 1) name[-1] = '\0';
  else *name = '\0';
  const BOOL present = GetFileAttributes(path) != INVALID_FILE_ATTRIBUTES;
  if (!present && (flags & (OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST)) && !is_directory(parent)) {
    complain(dialog, "The folder %s does not exist.", parent);
    return FALSE;
  }
  if (!present && (flags & OFN_FILEMUSTEXIST)) {
    complain(dialog, "%s does not exist.", path);
    return FALSE;
  }
  if (!present && state->save && !(flags & OFN_NOVALIDATE) && !short_name(last_component(path))) {
    complain(dialog, "%s is not a valid name.\nUse up to 8 characters and a 3 character extension.",
             last_component(path));
    return FALSE;
  }
  if (present && state->save && (flags & OFN_OVERWRITEPROMPT)) {
    char text[MAX_PATH + 64];
    (void)wsprintf(text, "%s already exists.\nReplace it?", path);
    return MessageBox(dialog, text, "File", MB_YESNO | MB_ICONQUESTION) == IDYES;
  }
  return TRUE;
}

static void finish(HWND dialog, FileDialog *state, const char *path) {
  OPENFILENAME *out = state->parameters;
  const char *name = last_component(path);
  const char *dot = strchr(name, '.');
  if (strlen(path) >= out->nMaxFile) {
    dialogError = FNERR_BUFFERTOOSMALL;
    (void)EndDialog(dialog, FALSE);
    return;
  }
  (void)lstrcpy(out->lpstrFile, path);
  out->nFileOffset = (WORD)(name - path);
  out->nFileExtension = dot ? (WORD)(dot + 1 - path) : 0;
  if (out->lpstrFileTitle && out->nMaxFileTitle)
    (void)lstrcpyn(out->lpstrFileTitle, name, (int)out->nMaxFileTitle);
  const LRESULT filter = SendMessage(GetDlgItem(dialog, ID_FILTER), CB_GETCURSEL, 0, 0);
  if (filter >= 0) out->nFilterIndex = (DWORD)filter + 1;
  (void)EndDialog(dialog, TRUE);
}

static void accept(HWND dialog, FileDialog *state) {
  char text[MAX_PATH], path[MAX_PATH];
  if (!GetDlgItemText(dialog, ID_NAME, text, sizeof(text))) return;
  if (has_wildcard(text)) {
    (void)lstrcpy(state->pattern, text);
    fill(dialog, state);
    return;
  }
  if (!join(state->directory, text, path)) {
    complain(dialog, "%s is not a valid path.", text);
    return;
  }
  if (is_directory(path)) {
    (void)lstrcpy(state->directory, path);
    (void)SetDlgItemText(dialog, ID_NAME, "");
    fill(dialog, state);
    return;
  }
  const char *extension = state->parameters->lpstrDefExt;
  if (extension && *extension && !strchr(last_component(path), '.') &&
      strlen(path) + strlen(extension) + 2 <= sizeof(path)) {
    (void)lstrcat(path, ".");
    (void)lstrcat(path, extension);
  }
  if (check(dialog, state, path)) finish(dialog, state, path);
}

/* Puts the list selection into the name field. */
static void pick(HWND dialog) {
  char text[MAX_PATH + 3];
  HWND list = GetDlgItem(dialog, ID_LIST);
  const LRESULT index = SendMessage(list, LB_GETCURSEL, 0, 0);
  if (index < 0 || SendMessage(list, LB_GETTEXT, (WPARAM)index, (LPARAM)(uintptr_t)text) < 0) return;
  const size_t length = strlen(text);
  if (text[0] == '[' && length > 2) {
    text[length - 1] = '\0';
    (void)SetDlgItemText(dialog, ID_NAME, text + 1);
  } else (void)SetDlgItemText(dialog, ID_NAME, text);
}

/* The pattern of entry `index` in "Name\0pattern\0...\0\0". */
static const char *filter_pattern(const char *filter, LRESULT index) {
  while (filter && *filter) {
    const char *pattern = filter + strlen(filter) + 1;
    if (!index--) return pattern;
    filter = pattern + strlen(pattern) + 1;
  }
  return "*";
}

static HWND item(HWND dialog, LPCSTR type, LPCSTR text, DWORD style, int x, int y, int width,
                 int height, int id) {
  return CreateWindow(type, text, WS_CHILD | WS_VISIBLE | style, x, y, width, height, dialog,
                      (HMENU)(uintptr_t)id, NULL, NULL);
}

static BOOL start(HWND dialog, FileDialog *state) {
  const OPENFILENAME *in = state->parameters;
  const int line = 24, wide = WIDTH - 2 * MARGIN, left = wide - BUTTON - MARGIN;
  const int x = (GetSystemMetrics(SM_CXSCREEN) - WIDTH) / 2, y = (GetSystemMetrics(SM_CYSCREEN) - HEIGHT) / 2;
  (void)MoveWindow(dialog, x > 0 ? x : 0, y > 0 ? y : 0, WIDTH, HEIGHT, TRUE);
  (void)SetWindowText(dialog, in->lpstrTitle ? in->lpstrTitle : state->save ? "Save As" : "Open");
  const int listTop = MARGIN + 2 * line + 8, listHeight = 140;
  HWND name = item(dialog, WC_EDIT, "", WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, MARGIN, MARGIN, left, line, ID_NAME);
  HWND list = item(dialog, WC_LISTBOX, "", WS_BORDER | WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_SORT,
                   MARGIN, listTop, left, listHeight, ID_LIST);
  HWND filter = item(dialog, WC_COMBOBOX, "", CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, MARGIN,
                     listTop + listHeight + 8, left, 100, ID_FILTER);
  if (!name || !list || !filter ||
      !item(dialog, WC_STATIC, "", SS_LEFT, MARGIN, MARGIN + line + 6, left, line - 4, ID_FOLDER) ||
      !item(dialog, WC_BUTTON, "OK", BS_DEFPUSHBUTTON | WS_TABSTOP, MARGIN + left + MARGIN, MARGIN, BUTTON, line, IDOK) ||
      !item(dialog, WC_BUTTON, "Cancel", BS_PUSHBUTTON | WS_TABSTOP, MARGIN + left + MARGIN,
            MARGIN + line + 8, BUTTON, line, IDCANCEL)) return FALSE;
  (void)SendMessage(name, EM_LIMITTEXT, MAX_PATH - 1, 0);

  int filters = 0;
  for (const char *cursor = in->lpstrFilter; cursor && *cursor; ++filters) {
    (void)SendMessage(filter, CB_ADDSTRING, 0, (LPARAM)(uintptr_t)cursor);
    cursor += strlen(cursor) + 1;
    cursor += strlen(cursor) + 1;
  }
  if (!filters) (void)SendMessage(filter, CB_ADDSTRING, 0, (LPARAM)(uintptr_t)"All files");
  int selected = (int)in->nFilterIndex - 1;
  if (selected < 0 || selected >= filters) selected = 0;
  (void)SendMessage(filter, CB_SETCURSEL, (WPARAM)selected, 0);
  (void)lstrcpyn(state->pattern, filter_pattern(in->lpstrFilter, selected), sizeof(state->pattern));

  char path[MAX_PATH];
  if (in->lpstrInitialDir && *in->lpstrInitialDir &&
      GetFullPathName(in->lpstrInitialDir, sizeof(path), path, NULL) < sizeof(path) && is_directory(path))
    (void)lstrcpy(state->directory, path);
  else if (GetCurrentDirectory(sizeof(state->directory), state->directory) >= sizeof(state->directory))
    (void)lstrcpy(state->directory, "/");
  if (in->lpstrFile[0] && join(state->directory, in->lpstrFile, path)) {
    const char *file = last_component(path);
    (void)SetDlgItemText(dialog, ID_NAME, file);
    if (file > path + 1) path[file - path - 1] = '\0';
    else path[1] = '\0';
    if (is_directory(path)) (void)lstrcpy(state->directory, path);
  }
  fill(dialog, state);
  (void)SendMessage(name, EM_SETSEL, 0, -1);
  (void)SetFocus(name);
  return TRUE;
}

static INT_PTR CALLBACK file_dialog_proc(HWND dialog, UINT message, WPARAM wParam, LPARAM lParam) {
  if (message == WM_INITDIALOG) {
    FileDialog *state = (FileDialog *)(uintptr_t)lParam;
    (void)SetWindowLongPtr(dialog, DWLP_USER, (LONG_PTR)(uintptr_t)state);
    if (!start(dialog, state)) {
      dialogError = CDERR_INITIALIZATION;
      (void)EndDialog(dialog, FALSE);
    }
    return FALSE; /* the focus is set */
  }
  FileDialog *state = (FileDialog *)(uintptr_t)GetWindowLongPtr(dialog, DWLP_USER);
  if (message != WM_COMMAND || !state) return FALSE;
  const UINT code = HIWORD(wParam);
  switch (LOWORD(wParam)) {
    case IDOK: accept(dialog, state); return TRUE;
    case IDCANCEL: (void)EndDialog(dialog, FALSE); return TRUE;
    case ID_LIST:
      if (code == LBN_SELCHANGE || code == LBN_DBLCLK) pick(dialog);
      if (code == LBN_DBLCLK) accept(dialog, state);
      return TRUE;
    case ID_FILTER:
      if (code == CBN_SELCHANGE) {
        const LRESULT index = SendMessage(GetDlgItem(dialog, ID_FILTER), CB_GETCURSEL, 0, 0);
        (void)lstrcpyn(state->pattern, filter_pattern(state->parameters->lpstrFilter, index),
                       sizeof(state->pattern));
        fill(dialog, state);
      }
      return TRUE;
    default: return FALSE;
  }
}

static BOOL run(OPENFILENAME *parameters, BOOL save) {
  dialogError = 0;
  if (!parameters || !parameters->lpstrFile || !parameters->nMaxFile) {
    dialogError = CDERR_INITIALIZATION;
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return FALSE;
  }
  if (parameters->lStructSize != sizeof(*parameters)) {
    dialogError = CDERR_STRUCTSIZE;
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return FALSE;
  }
  if (parameters->Flags & (OFN_ENABLEHOOK | OFN_ENABLETEMPLATE | OFN_ENABLETEMPLATEHANDLE |
                           OFN_ALLOWMULTISELECT)) {
    dialogError = CDERR_INITIALIZATION;
    ui_core_failure(UI_STATUS_UNSUPPORTED, ERROR_CALL_NOT_IMPLEMENTED);
    return FALSE;
  }
  /* No menu, default class, no title, no items. */
  static const struct {
    DLGTEMPLATE header;
    WORD strings[3];
  } empty = {.header = {.style = WS_BORDER | WS_CAPTION | WS_SYSMENU | DS_MODALFRAME, .cx = 170, .cy = 150}};
  FileDialog state = {.parameters = parameters, .save = save};
  const INT_PTR result = DialogBoxIndirectParam(NULL, &empty.header, parameters->hwndOwner,
                                                file_dialog_proc, (LPARAM)(uintptr_t)&state);
  if (result < 0) dialogError = CDERR_INITIALIZATION;
  return result > 0;
}

BOOL GetOpenFileName(LPOPENFILENAME parameters) { return run(parameters, FALSE); }
BOOL GetSaveFileName(LPOPENFILENAME parameters) { return run(parameters, TRUE); }
