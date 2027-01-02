#include "private/backend.h"
#include "private/font_mapping.h"
#include <undos/abi.h>
#include <undoscrt/process.h>
#include <userspace.h>

static uint32_t native_window_style(uint32_t style) {
  uint32_t native = 0;
  if (style & UI_WINDOW_VISIBLE) native |= WindowStyle_Visible;
  if (style & UI_WINDOW_CAPTION) native |= WindowStyle_Caption;
  if (style & UI_WINDOW_BORDER) native |= WindowStyle_Border;
  if (style & UI_WINDOW_CHILD) native |= WindowStyle_Child;
  return native;
}

static uint32_t public_window_style(uint32_t native) {
  uint32_t style = 0;
  if (native & WindowStyle_Visible) style |= UI_WINDOW_VISIBLE;
  if (native & WindowStyle_Caption) style |= UI_WINDOW_CAPTION;
  if (native & WindowStyle_Border) style |= UI_WINDOW_BORDER;
  if (native & WindowStyle_Child) style |= UI_WINDOW_CHILD;
  return style;
}

static int native_window_long(uint32_t index, enum WindowLongIndex *native) {
  switch (index) {
    case UI_WINDOW_PROC: *native = WindowLongIndex_WndProc; return 1;
    case UI_WINDOW_USERDATA: *native = WindowLongIndex_UserData; return 1;
    case UI_WINDOW_STYLE: *native = WindowLongIndex_Style; return 1;
    case UI_WINDOW_PARENT: *native = WindowLongIndex_Parent; return 1;
    default: return 0;
  }
}

static int native_show_command(uint32_t command, enum ShowCommand *native) {
  switch (command) {
    case UI_SHOW_HIDE: *native = ShowCommand_Hide; return 1;
    case UI_SHOW_SHOW: *native = ShowCommand_Show; return 1;
    case UI_SHOW_MINIMIZE: *native = ShowCommand_Minimize; return 1;
    case UI_SHOW_MAXIMIZE: *native = ShowCommand_Maximize; return 1;
    case UI_SHOW_RESTORE: *native = ShowCommand_Restore; return 1;
    default: return 0;
  }
}

uint32_t ui_backend_register_class(const char *name, uintptr_t procedure,
                                  uint32_t background, uint32_t *atom) {
  *atom = 0;
  return UD_SYS_RegisterClassV1(name, procedure, background);
}

uint32_t ui_backend_create_window(const char *className, const char *title,
                                  uint32_t style, int32_t x, int32_t y,
                                  int32_t width, int32_t height,
                                  uint32_t parent, uint32_t userData,
                                  uint32_t *window) {
  uint32_t result = 0;
  uint32_t status = UD_SYS_CreateWindowV1(className, title,
      (enum WindowStyle)native_window_style(style), x, y, width, height,
      parent, userData, &result);
  if (status == SyscallReturnCode_OKAY) *window = result;
  return status;
}

uint32_t ui_backend_destroy_window(uint32_t window) {
  return UD_SYS_DestroyWindowV1(window);
}

uint32_t ui_backend_show_window(uint32_t window, uint32_t command) {
  enum ShowCommand native;
  if (!native_show_command(command, &native))
    return SyscallReturnCode_INVALID_ARGUMENT;
  return UD_SYS_ShowWindowV1(window, native);
}

uint32_t ui_backend_move_window(uint32_t window, int32_t x, int32_t y,
                                int32_t width, int32_t height) {
  return UD_SYS_MoveWindowV1(window, x, y, width, height);
}

uint32_t ui_backend_invalidate(uint32_t window, const UiRect *rect,
                               uint32_t erase) {
  struct Rect native = {0};
  if (rect) {
    native.left = rect->left;
    native.top = rect->top;
    native.right = rect->right;
    native.bottom = rect->bottom;
  }
  return UD_SYS_InvalidateRectV1(window, &native, rect == 0, erase);
}

uint32_t ui_backend_get_rect(uint32_t window, uint32_t client, UiRect *rect) {
  struct Rect native = {0};
  uint32_t status = client ? UD_SYS_GetClientRectV1(window, &native)
                           : UD_SYS_GetWindowRectV1(window, &native);
  if (status == SyscallReturnCode_OKAY) {
    rect->left = native.left;
    rect->top = native.top;
    rect->right = native.right;
    rect->bottom = native.bottom;
  }
  return status;
}

uint32_t ui_backend_get_window_long(uint32_t window, uint32_t index,
                                    uintptr_t *value) {
  enum WindowLongIndex nativeIndex;
  if (!native_window_long(index, &nativeIndex))
    return SyscallReturnCode_INVALID_ARGUMENT;
  uintptr_t result = 0;
  uint32_t status = UD_SYS_GetWindowLongPtrV1(window, nativeIndex, &result);
  if (status == SyscallReturnCode_OKAY) {
    if (index == UI_WINDOW_STYLE) result = public_window_style((uint32_t)result);
    *value = result;
  }
  return status;
}

uint32_t ui_backend_set_window_long(uint32_t window, uint32_t index,
                                    uintptr_t value, uintptr_t *previous) {
  enum WindowLongIndex nativeIndex;
  if (!native_window_long(index, &nativeIndex))
    return SyscallReturnCode_INVALID_ARGUMENT;
  uintptr_t nativeValue = index == UI_WINDOW_STYLE
      ? native_window_style((uint32_t)value) : value;
  uintptr_t result = 0;
  uint32_t status = UD_SYS_SetWindowLongPtrV1(window, nativeIndex, nativeValue,
                                               &result);
  if (status == SyscallReturnCode_OKAY) {
    if (index == UI_WINDOW_STYLE) result = public_window_style((uint32_t)result);
    *previous = result;
  }
  return status;
}

uint32_t ui_backend_set_window_text(uint32_t window, const char *text) {
  return UD_SYS_SetWindowTextV1(window, text);
}

uint32_t ui_backend_create_menu(uint32_t popup, uint32_t *menu) {
  uint32_t result = 0;
  uint32_t status = UD_SYS_CreateMenuV1(popup, &result);
  if (status == SyscallReturnCode_OKAY) *menu = result;
  return status;
}

uint32_t ui_backend_destroy_menu(uint32_t menu) {
  return UD_SYS_DestroyMenuV1(menu);
}

uint32_t ui_backend_append_menu(uint32_t menu, uint32_t flags, uint32_t item,
                                const char *text) {
  uint32_t native = MenuItemFlags_String;
  if (flags & UI_MENU_GRAYED) native |= MenuItemFlags_Grayed;
  if (flags & UI_MENU_DISABLED) native |= MenuItemFlags_Disabled;
  if (flags & UI_MENU_CHECKED) native |= MenuItemFlags_Checked;
  if (flags & UI_MENU_POPUP) native |= MenuItemFlags_Popup;
  if (flags & UI_MENU_SEPARATOR) native |= MenuItemFlags_Separator;
  return UD_SYS_AppendMenuV1(menu, (enum MenuItemFlags)native, item, text);
}

uint32_t ui_backend_set_menu(uint32_t window, uint32_t menu) {
  return UD_SYS_SetMenuV1(window, menu);
}

uint32_t ui_backend_modify_menu_state(uint32_t menu, uint32_t item,
                                      uint32_t byPosition, uint32_t mask,
                                      uint32_t flags, uint32_t *previous,
                                      uint32_t *itemId) {
  uint32_t oldFlags = 0, identifier = 0;
  uint32_t status = UD_SYS_ModifyMenuStateV1(menu, item, byPosition, mask,
                                             flags, &oldFlags, &identifier);
  if (status == SyscallReturnCode_OKAY) {
    *previous = oldFlags;
    *itemId = identifier;
  }
  return status;
}

uint32_t ui_backend_get_menu(uint32_t window, uint32_t *menu) {
  uint32_t result = 0;
  uint32_t status = UD_SYS_GetMenuV1(window, &result);
  if (status == SyscallReturnCode_OKAY) *menu = result;
  return status;
}

static void copy_message(UiMessage *to, const struct Msg *from) {
  to->hwnd = from->hwnd;
  to->message = from->message;
  to->wParam = from->wParam;
  to->lParam = from->lParam;
  to->time = from->time;
  to->modifiers = from->keyState;
}

uint32_t ui_backend_get_message(UiMessage *message) {
  struct Msg result = {0};
  uint32_t status = UD_SYS_GetMessageV1(&result);
  if (status == SyscallReturnCode_OKAY) copy_message(message, &result);
  return status;
}

uint32_t ui_backend_peek_message(UiMessage *message, uint32_t remove) {
  struct Msg result = {0};
  uint32_t status = UD_SYS_PeekMessageV1(&result, remove);
  if (status == SyscallReturnCode_OKAY) copy_message(message, &result);
  return status;
}

uint32_t ui_backend_wait_message(uint32_t timeoutMs) {
  return UD_SYS_WaitMessageV1(timeoutMs);
}

uint32_t ui_backend_post_message(uint32_t window, uint32_t message,
                                 uint32_t wParam, uint32_t lParam) {
  return UD_SYS_PostMessageV1(window, message, wParam, lParam);
}

uint32_t ui_backend_set_focus(uint32_t window) {
  return UD_SYS_SetFocusV1(window);
}

uint32_t ui_backend_remove_menu_item(uint32_t menu, uint32_t item,
                                     uint32_t byPosition, uint32_t *itemId) {
  uint32_t identifier = 0;
  uint32_t status = UD_SYS_RemoveMenuItemV1(menu, item, byPosition, &identifier);
  if (status == SyscallReturnCode_OKAY) *itemId = identifier;
  return status;
}

uint32_t ui_backend_set_capture(uint32_t window) {
  return UD_SYS_SetCaptureV1(window);
}

uint32_t ui_backend_release_capture(void) { return UD_SYS_ReleaseCaptureV1(0); }

uint32_t ui_backend_set_cursor_pos(int32_t x, int32_t y) {
  return UD_SYS_SetCursorPosV1(x, y);
}

uint32_t ui_backend_get_cursor_pos(int32_t *x, int32_t *y) {
  int32_t nativeX = 0, nativeY = 0;
  uint32_t status = UD_SYS_GetCursorPosV1(&nativeX, &nativeY);
  if (status == SyscallReturnCode_OKAY) {
    *x = nativeX;
    *y = nativeY;
  }
  return status;
}

uint32_t ui_backend_clip_cursor(const UiRect *rect) {
  struct Rect native = {0};
  if (rect) {
    native.left = rect->left;
    native.top = rect->top;
    native.right = rect->right;
    native.bottom = rect->bottom;
  }
  return UD_SYS_ClipCursorV1(&native, rect == 0);
}

uint32_t ui_backend_get_clip_cursor(UiRect *rect) {
  struct Rect native = {0};
  uint32_t status = UD_SYS_GetClipCursorV1(&native);
  if (status == SyscallReturnCode_OKAY) {
    rect->left = native.left;
    rect->top = native.top;
    rect->right = native.right;
    rect->bottom = native.bottom;
  }
  return status;
}

uint32_t ui_backend_show_cursor(uint32_t show, int32_t *count) {
  int32_t result = 0;
  uint32_t status = UD_SYS_ShowCursorV1(show, &result);
  if (status == SyscallReturnCode_OKAY) *count = result;
  return status;
}

uint32_t ui_backend_set_cursor_shape(uint32_t mode, uint32_t hotX,
                                     uint32_t hotY, uint32_t width,
                                     uint32_t height, const uint8_t *andMask,
                                     const uint8_t *xorMask, uint32_t planeBytes) {
  return UD_SYS_SetCursorShapeV1(mode, hotX, hotY, width, height,
                                 andMask, planeBytes, xorMask, planeBytes);
}

uint32_t ui_backend_tick_ms(void) {
  uint32_t ms = 0;
  if (UD_SYS_GetTickCountV1(&ms) != SyscallReturnCode_OKAY) return 0;
  return ms;
}

void ui_backend_sleep(uint32_t ms) {
  if (!ms) {
    (void)UD_SYS_YieldThreadV1();
    return;
  }
  static HANDLE never;
  if (!never && UD_SYS_CreateEventV1(EventFlags_ManualReset, &never) != SyscallReturnCode_OKAY)
    never = 0;
  if (never) (void)UD_SYS_WaitForObjectV1(never, ms);
}

uint32_t ui_backend_file_open(const char *path, uint32_t *handle) {
  HANDLE opened = 0;
  uint32_t status = UD_SYS_OpenV1(path, FileOpenMode_Read, &opened);
  if (status == SyscallReturnCode_OKAY) *handle = opened;
  return status;
}

uint32_t ui_backend_file_open_rename(const char *path, uint32_t *handle) {
  HANDLE opened = 0;
  uint32_t status = UD_SYS_OpenV1(path, FileOpenMode_Rename, &opened);
  if (status == SyscallReturnCode_OKAY) *handle = opened;
  return status;
}

uint32_t ui_backend_file_open_metadata(const char *path, uint32_t *handle) {
  HANDLE opened = 0;
  uint32_t status = UD_SYS_OpenV1(path, FileOpenMode_SetBasicInformation, &opened);
  if (status == SyscallReturnCode_OKAY) *handle = opened;
  return status;
}

uint32_t ui_backend_file_create(const char *path, uint32_t *handle) {
  HANDLE opened = 0;
  uint32_t status = UD_SYS_OpenV1(path, FileOpenMode_Write | FileOpenMode_Create |
                                            FileOpenMode_Exclusive, &opened);
  if (status == SyscallReturnCode_OKAY) *handle = opened;
  return status;
}

uint32_t ui_backend_file_open_mode(const char *path, uint32_t mode, uint32_t *handle) {
  HANDLE opened = 0;
  const uint32_t flags = (mode & UI_FILE_READ ? FileOpenMode_Read : 0) |
                         (mode & UI_FILE_WRITE ? FileOpenMode_Write : 0) |
                         (mode & UI_FILE_CREATE ? FileOpenMode_Create : 0) |
                         (mode & UI_FILE_EXCLUSIVE ? FileOpenMode_Exclusive : 0);
  uint32_t status = UD_SYS_OpenV1(path, flags, &opened);
  if (status == SyscallReturnCode_OKAY) *handle = opened;
  return status;
}

uint32_t ui_backend_file_seek(uint32_t handle, int64_t offset, uint32_t origin, uint64_t *position) {
  return UD_SYS_SeekV1(handle, offset, (enum FileSeekOrigin)origin, position);
}

uint32_t ui_backend_file_set_end(uint32_t handle, uint64_t end) {
  return UD_SYS_SetEndOfFileByHandleV1(handle, end);
}

uint32_t ui_backend_file_read(uint32_t handle, void *buffer, uint32_t *size) {
  return UD_SYS_ReadV1(handle, buffer, size);
}

_Static_assert(UI_SERIAL_CONFIGURE == IoControlCode_SerialConfigure &&
               UI_SERIAL_GET_STATUS == IoControlCode_SerialGetStatus &&
               UI_SERIAL_PURGE == IoControlCode_SerialPurge &&
               UI_SERIAL_FLOW_XON_XOFF == SerialFlowMode_XonXoff, "serial control codes");
_Static_assert(sizeof(UiSerialConfig) == sizeof(struct IoctlSerialConfig) &&
               sizeof(UiSerialStatus) == sizeof(struct IoctlSerialStatus) &&
               sizeof(struct IoctlSerialTimeouts) == 20, "serial payloads");

uint32_t ui_backend_device_control(uint32_t handle, uint32_t code, const void *input,
                                   uint32_t input_size, void *output, uint32_t *output_size) {
  uint32_t length = output_size ? *output_size : 0;
  const uint32_t status = UD_SYS_ControlV1(handle, code, input, input_size, output, &length);
  if (output_size) *output_size = length;
  return status;
}

uint32_t ui_backend_file_write(uint32_t handle, const void *buffer, uint32_t size,
                               uint32_t *written) {
  return UD_SYS_WriteV1(handle, buffer, size, written);
}

uint32_t ui_backend_file_sync(uint32_t handle) { return UD_SYS_SyncV1(handle); }

uint32_t ui_backend_file_close(uint32_t handle) { return UD_SYS_CloseV1(handle); }

/* Zero is a valid kernel handle, but Win32 programs read it as failure. An
   event that is never closed occupies it, so that a handle made next is not
   zero. */
static void occupy_zero_handle(void) {
  HANDLE event = 0;
  if (UD_SYS_CreateEventV1(0, &event) == SyscallReturnCode_OKAY && event) (void)UD_SYS_CloseV1(event);
}

uint32_t ui_backend_create_thread(uintptr_t entry, uintptr_t parameter, uint32_t stackSize,
                                  uint32_t *handle, uint32_t *threadId) {
  occupy_zero_handle();
  HANDLE created = 0;
  uint32_t id = 0;
  uint32_t status = UD_SYS_CreateThreadV1(entry, parameter, stackSize, &created, &id);
  if (status == SyscallReturnCode_OKAY) {
    *handle = created;
    *threadId = id;
  }
  return status;
}

void ui_backend_exit_thread(uint32_t code) {
  (void)UD_SYS_ExitThreadV1(code);
  for (;;) {
  }
}

uint32_t ui_backend_thread_exit_code(uint32_t handle, uint32_t *code) {
  return UD_SYS_GetExitCodeThreadV1(handle, code);
}

uint32_t ui_backend_set_thread_priority(uint32_t handle, int32_t priority) {
  return UD_SYS_SetThreadPriorityV1(handle, priority);
}

uint32_t ui_backend_thread_priority(uint32_t handle, int32_t *priority) {
  return UD_SYS_GetThreadPriorityV1(handle, priority);
}

uint32_t ui_backend_current_thread_id(void) {
  uint32_t id = 0;
  (void)UD_SYS_GetCurrentThreadIdV1(&id);
  return id;
}

uint32_t ui_backend_wait_object(uint32_t handle, uint32_t timeoutMs) {
  return UD_SYS_WaitForObjectV1(handle, timeoutMs);
}

_Static_assert(UI_STATUS_ABANDONED == SyscallReturnCode_ABANDONED, "abandoned status");

uint32_t ui_backend_create_mutex(const char *name, uint32_t initialOwner, uint32_t *handle, uint32_t *existed) {
  HANDLE created = 0;
  occupy_zero_handle();
  uint32_t status = UD_SYS_CreateMutexV1(name, initialOwner, &created, existed);
  if (status == SyscallReturnCode_OKAY) *handle = created;
  return status;
}
uint32_t ui_backend_open_mutex(const char *name, uint32_t *handle) {
  HANDLE opened = 0;
  occupy_zero_handle();
  uint32_t status = UD_SYS_OpenMutexV1(name, &opened);
  if (status == SyscallReturnCode_OKAY) *handle = opened;
  return status;
}
uint32_t ui_backend_release_mutex(uint32_t handle) { return UD_SYS_ReleaseMutexV1(handle); }

int ui_backend_module(uint32_t index, UiModule *module) {
  const UnDOSModuleTableV1 *table = crt_module_table();
  if (!table || index >= table->count) return 0;
  const UnDOSModuleV1 *from = (const UnDOSModuleV1 *)table->modules + index;
  *module = (UiModule){from->base, from->bias, (const char *)from->path, (const UiSymbol *)from->symbols,
                       from->symbol_count, (const char *)from->strings, from->strings_size};
  return 1;
}

_Static_assert(UI_LOAD_OK == UNDOS_LOAD_OKAY && UI_LOAD_BUSY == UNDOS_LOAD_BUSY, "loader results differ");

uint32_t ui_backend_load_module(const char *path, uintptr_t *base) {
  const UnDOSModuleTableV1 *table = crt_module_table();
  uint32_t address = 0;
  const uint32_t result = ((uint32_t (*)(const char *, uint32_t *))table->load)(path, &address);
  *base = address;
  return result;
}
uint32_t ui_backend_unload_module(uintptr_t base) {
  return ((uint32_t (*)(uint32_t))crt_module_table()->unload)(base);
}

uint32_t ui_backend_current_process_id(void) {
  uint32_t id = 0;
  (void)UD_SYS_GetCurrentProcessIdV1(&id);
  return id;
}
void ui_backend_exit_process(uint32_t code) { crt_immediate_exit((int)code); }
uint32_t ui_backend_terminate_process(uint32_t handle, uint32_t code) {
  return UD_SYS_TerminateProcessV1(handle, code);
}

uint32_t ui_backend_processor_count(void) {
  struct TaskSnapshotHeaderV1 header = {0};
  uint32_t cpus = 0, processes = 0, names = 0, needCpus = 0, needProcesses = 0, needNames = 0;
  uint32_t gotCpus = 0, gotProcesses = 0, gotNames = 0;
  const uint32_t status = UD_SYS_GetTaskSnapshotV1(1, NULL, &cpus, NULL, &processes, NULL, &names, &header,
      &needCpus, &needProcesses, &needNames, &gotCpus, &gotProcesses, &gotNames);
  return status == SyscallReturnCode_OKAY && needCpus ? needCpus : 1;
}

/* Which of these EFLAGS bits can be changed: a 386 has no AC (bit 18), and
   the ID bit (21) tells whether there is a CPUID instruction. */
static uint32_t changeable_flags(uint32_t bits) {
  uint32_t before, after;
  __asm__ volatile("pushfl; popl %0; movl %0, %1; xorl %2, %1; pushl %1; popfl;"
                   "pushfl; popl %1; pushl %0; popfl"
                   : "=&r"(before), "=&r"(after) : "r"(bits) : "cc", "memory");
  return (before ^ after) & bits;
}
uint32_t ui_backend_processor_signature(void) {
  if (!changeable_flags(1u << 18)) return 3u << 8;
  if (!changeable_flags(1u << 21)) return 4u << 8;
  uint32_t eax = 1, ebx, ecx = 0, edx;
  __asm__ volatile("cpuid" : "+a"(eax), "=b"(ebx), "+c"(ecx), "=d"(edx));
  return eax;
}

uint32_t ui_backend_find_window(const char *className, const char *title, uint32_t *window) {
  return UD_SYS_FindWindowV1(className ? className : "", title ? title : "", title != NULL, window);
}

uint32_t ui_backend_create_event(uint32_t manualReset, uint32_t initialState, uint32_t *handle) {
  HANDLE created = 0;
  uint32_t flags = (manualReset ? EventFlags_ManualReset : 0) |
                   (initialState ? EventFlags_InitialState : 0);
  occupy_zero_handle();
  uint32_t status = UD_SYS_CreateEventV1(flags, &created);
  if (status == SyscallReturnCode_OKAY) *handle = created;
  return status;
}

uint32_t ui_backend_set_event(uint32_t handle) { return UD_SYS_SetEventV1(handle); }
uint32_t ui_backend_reset_event(uint32_t handle) { return UD_SYS_ResetEventV1(handle); }
uint32_t ui_backend_close_handle(uint32_t handle) { return UD_SYS_CloseV1(handle); }

static void file_info(const struct FileInformation *in, UiFileInfo *out) {
  out->size = in->size;
  out->attributes = in->attributes;
  out->creationTime = in->creationTime;
  out->lastAccessTime = in->lastAccessTime;
  out->lastWriteTime = in->lastWriteTime;
}

uint32_t ui_backend_file_read_directory(uint32_t handle, uint32_t index,
                                        char *name, uint32_t capacity,
                                        UiFileInfo *info, uint32_t *found) {
  struct FileInformation wire = {0};
  uint32_t length = capacity, present = 0;
  uint32_t status =
      UD_SYS_ReadDirectoryV1(handle, index, name, &length, &wire, &present);
  if (status != SyscallReturnCode_OKAY) return status;
  file_info(&wire, info);
  *found = present;
  return status;
}

uint32_t ui_backend_file_information(uint32_t handle, UiFileInfo *info) {
  struct FileInformation wire = {0};
  uint32_t status = UD_SYS_GetFileInformationV1(handle, &wire);
  if (status != SyscallReturnCode_OKAY) return status;
  file_info(&wire, info);
  return status;
}

uint32_t ui_backend_file_set_attributes(const char *path, uint32_t attributes) {
  uint32_t handle = 0;
  uint32_t status = ui_backend_file_open_metadata(path, &handle);
  if (status != SyscallReturnCode_OKAY) return status;
  const UiBasicFileInfo info = {attributes, 0, 0, 0};
  status = ui_backend_file_set_basic(handle, 1, &info);
  const uint32_t closed = ui_backend_file_close(handle);
  return status == SyscallReturnCode_OKAY ? closed : status;
}

uint32_t ui_backend_file_set_basic(uint32_t handle, uint32_t fields, const UiBasicFileInfo *info) {
  const struct BasicFileInformation wire = {
      info->attributes, info->creationTime, info->lastAccessTime, info->lastWriteTime};
  return UD_SYS_SetBasicFileInformationByHandleV1(handle, (enum FileBasicField)fields, &wire);
}

uint32_t ui_backend_file_move(uint32_t source, uint32_t destination, const char *name, uint32_t flags) {
  return UD_SYS_MoveFileV1(source, destination, name, (enum FileMoveFlags)flags);
}

uint32_t ui_backend_query_mount(uint32_t index, char *name, uint32_t capacity,
                                uint32_t *found) {
  uint32_t length = capacity, present = 0;
  uint32_t status = UD_SYS_QueryMountV1(index, name, &length, &present);
  if (status == SyscallReturnCode_OKAY) *found = present;
  return status;
}

uint32_t ui_backend_volume_information(const char *mountPoint, char *label,
                                       uint32_t labelCapacity, char *fileSystem,
                                       uint32_t fileSystemCapacity,
                                       uint32_t *serial, uint32_t *maxComponent,
                                       uint32_t *flags) {
  enum VolumeFlags wire = (enum VolumeFlags)0;
  uint32_t pathLength = 0, labelLength = labelCapacity, fileSystemLength = fileSystemCapacity;
  HANDLE mount = 0;
  uint32_t status = UD_SYS_OpenV1(mountPoint, FileOpenMode_Read | FileOpenMode_Mount, &mount);
  if (status != SyscallReturnCode_OKAY) return status;
  status = UD_SYS_GetVolumeInformationV1(
      mount, NULL, &pathLength, label, &labelLength, fileSystem, &fileSystemLength, serial,
      maxComponent, &wire);
  const uint32_t closed = UD_SYS_CloseV1(mount);
  if (status != SyscallReturnCode_OKAY) return status;
  if (closed != SyscallReturnCode_OKAY) return closed;
  *flags = ((uint32_t)wire & VolumeFlags_ReadOnly ? UI_VOLUME_READ_ONLY : 0) |
           ((uint32_t)wire & VolumeFlags_CasePreserved ? UI_VOLUME_CASE_PRESERVED : 0);
  return status;
}

uint32_t ui_backend_file_operate(uint32_t operation, const char *source,
                                 const char *destination) {
  (void)destination;
  switch (operation) {
    case UI_FILE_DELETE: {
      HANDLE file = 0;
      uint32_t status = UD_SYS_OpenV1(source, FileOpenMode_Delete, &file);
      if (status != SyscallReturnCode_OKAY) return status;
      status = ui_backend_file_delete(file);
      const uint32_t closed = UD_SYS_CloseV1(file);
      return status == SyscallReturnCode_OKAY ? closed : status;
    }
    case UI_FILE_MKDIR: {
      HANDLE directory = 0;
      uint32_t status = UD_SYS_OpenV1(source, FileOpenMode_Write | FileOpenMode_CreateDirectory, &directory);
      if (status != SyscallReturnCode_OKAY) return status;
      return UD_SYS_CloseV1(directory);
    }
    default: return SyscallReturnCode_INVALID_ARGUMENT;
  }
}

uint32_t ui_backend_file_delete(uint32_t handle) {
  return UD_SYS_DeleteFileByHandleV1(handle);
}

uint32_t ui_backend_create_process(const char *path, const char *arguments) {
  HANDLE process = 0;
  uint32_t status = UD_SYS_CreateProcessV1(path, arguments, ProcessFlags_None,
                                           NULL, 0,
                                           &process);
  if (status == SyscallReturnCode_OKAY) (void)UD_SYS_CloseV1(process);
  return status;
}

uint32_t ui_backend_create_display_dc(uint32_t *dc) {
  HANDLER result = 0;
  uint32_t status = UD_SYS_CreateDCV1("", "", DCInitFlags_Primary, &result);
  if (status == SyscallReturnCode_OKAY) *dc = result;
  return status;
}

uint32_t ui_backend_get_display_size(uint32_t dc, uint32_t *width,
                                     uint32_t *height) {
  struct DeviceCaps caps = {0};
  uint32_t status = UD_SYS_GetDeviceCapsV1(dc, &caps);
  if (status == SyscallReturnCode_OKAY) {
    *width = caps.width;
    *height = caps.height;
  }
  return status;
}

uint32_t ui_backend_delete_dc(uint32_t dc) {
  return UD_SYS_DeleteDCV1(dc);
}

uint32_t ui_backend_begin_paint(uint32_t window, uint32_t *dc,
                                UiPaintInfo *paint) {
  uint32_t result = 0;
  struct PaintInfo info = {0};
  uint32_t status = UD_SYS_BeginPaintV1(window, &result, &info);
  if (status == SyscallReturnCode_OKAY) {
    *dc = result;
    paint->rcPaint.left = info.rcPaint.left;
    paint->rcPaint.top = info.rcPaint.top;
    paint->rcPaint.right = info.rcPaint.right;
    paint->rcPaint.bottom = info.rcPaint.bottom;
    paint->erased = info.erased;
  }
  return status;
}

uint32_t ui_backend_end_paint(uint32_t window, uint32_t dc) {
  return UD_SYS_EndPaintV1(window, dc);
}

uint32_t ui_backend_get_dc(uint32_t window, uint32_t *dc) {
  return UD_SYS_GetDCV1(window, dc);
}

uint32_t ui_backend_release_dc(uint32_t window, uint32_t dc) {
  return UD_SYS_ReleaseDCV1(window, dc);
}

uint32_t ui_backend_set_draw_colors(HANDLER dc, uint32_t foreground,
                                    uint32_t background, uint32_t opaque) {
  return UD_SYS_SetDrawColorsV1(dc, foreground, background, opaque);
}

uint32_t ui_backend_fill_rectangle(uint32_t dc, int32_t left, int32_t top,
                                   int32_t right, int32_t bottom) {
  return UD_SYS_RectangleV1(dc, left, top, right, bottom);
}

uint32_t ui_backend_move_to(uint32_t dc, int32_t x, int32_t y) {
  return UD_SYS_MoveToV1(dc, x, y);
}

uint32_t ui_backend_line_to(uint32_t dc, int32_t x, int32_t y) {
  return UD_SYS_LineToV1(dc, x, y);
}

uint32_t ui_backend_create_memory_dc(uint32_t *dc) {
  HANDLER result = 0;
  uint32_t status = UD_SYS_CreateDCV1("", "", DCInitFlags_Memory, &result);
  if (status == SyscallReturnCode_OKAY) *dc = result;
  return status;
}

uint32_t ui_backend_create_bitmap(uint32_t width, uint32_t height,
                                  const uint8_t *pixels, uint32_t length,
                                  uint32_t *bitmap) {
  uint32_t result = 0;
  uint32_t status = UD_SYS_CreateBitmapV1(width, height, PixelFormat_ARGB32,
                                          pixels, pixels ? length : 0, &result);
  if (status == SyscallReturnCode_OKAY) *bitmap = result;
  return status;
}

uint32_t ui_backend_create_dib_section(uint32_t width, uint32_t height,
                                       uint32_t topDown,
                                       const uint32_t *palette,
                                       uint32_t *bitmap, void **bits) {
  uint32_t result = 0;
  uintptr_t address = 0;
  uint32_t status = UD_SYS_CreateDIBSectionV1(width, height, topDown, palette,
                                               256, &result, &address);
  if (status == SyscallReturnCode_OKAY) {
    *bitmap = result;
    *bits = (void *)address;
  }
  return status;
}

uint32_t ui_backend_set_dib_color_table(uint32_t dc, uint32_t start,
                                        const uint32_t *colors,
                                        uint32_t entries, uint32_t *written) {
  return UD_SYS_SetDIBColorTableV1(dc, start, colors, entries, written);
}

uint32_t ui_backend_realize_palette(uint32_t window, const uint32_t *colors,
                                    uint32_t entries, uint32_t background,
                                    uint32_t *mapped) {
  return UD_SYS_RealizePaletteV1(window, colors, entries, background, mapped);
}

uint32_t ui_backend_set_system_palette_use(uint32_t window, uint32_t use,
                                           uint32_t *previous) {
  return UD_SYS_SetSystemPaletteUseV1(window, use, previous);
}

uint32_t ui_backend_get_system_palette_use(uint32_t *use) {
  return UD_SYS_GetSystemPaletteUseV1(use);
}

uint32_t ui_backend_get_device_caps(uint32_t dc, UiDeviceCaps *out) {
  struct DeviceCaps caps = {0};
  const uint32_t status = UD_SYS_GetDeviceCapsV1(dc, &caps);
  if (status == SyscallReturnCode_OKAY) {
    out->width = caps.width;
    out->height = caps.height;
    out->bitsPerPixel = caps.colorDepth;
    out->paletteSize = caps.paletteSize;
    out->reservedColors = caps.reservedColors;
  }
  return status;
}

uint32_t ui_backend_set_bitmap_bits(uint32_t bitmap, const uint8_t *pixels,
                                    uint32_t length) {
  return UD_SYS_SetBitmapBitsV1(bitmap, pixels, length);
}

uint32_t ui_backend_get_bitmap_bits(uint32_t bitmap, uint8_t *pixels,
                                    uint32_t length) {
  uint32_t size = length;
  return UD_SYS_GetBitmapBitsV1(bitmap, pixels, &size);
}

uint32_t ui_backend_select_bitmap(uint32_t dc, uint32_t bitmap) {
  return UD_SYS_SelectObjectV1(dc, bitmap);
}

uint32_t ui_backend_delete_bitmap(uint32_t bitmap) {
  return UD_SYS_DeleteObjectV1(bitmap);
}

uint32_t ui_backend_bit_blt(uint32_t dst, int32_t x, int32_t y, uint32_t width,
                            uint32_t height, uint32_t src, int32_t srcX,
                            int32_t srcY) {
  return UD_SYS_BitBltV1(dst, x, y, width, height, src, srcX, srcY,
                         RasterOp_SRCCOPY);
}

uint32_t ui_backend_stretch_blt(uint32_t dst, int32_t x, int32_t y,
                                uint32_t dstWidth, uint32_t dstHeight,
                                uint32_t src, int32_t srcX, int32_t srcY,
                                uint32_t srcWidth, uint32_t srcHeight,
                                uint32_t mode) {
  return UD_SYS_StretchBltV1(dst, x, y, dstWidth, dstHeight, src, srcX, srcY,
                             srcWidth, srcHeight,
                             (enum StretchBltMode)mode, RasterOp_SRCCOPY);
}

uint32_t ui_backend_acquire_font(uint32_t source, uint32_t fallback,
                                 FONT_HANDLE *font, uint32_t *generation) {
  FONT_HANDLE result = 0;
  uint32_t version = 0;
  enum FontSource nativeSource;
  enum GlyphFallbackPolicy nativeFallback;
  if (!ui_map_font_source(source, &nativeSource) ||
      !ui_map_glyph_fallback(fallback, &nativeFallback))
    return SyscallReturnCode_INVALID_ARGUMENT;
  uint32_t status = UD_SYS_AcquireFontV1(nativeSource, nativeFallback,
                                          &result, &version);
  if (status == SyscallReturnCode_OKAY) {
    *font = result;
    *generation = version;
  }
  return status;
}

uint32_t ui_backend_close_font(FONT_HANDLE font) {
  return UD_SYS_CloseFontV1(font);
}

uint32_t ui_backend_get_font_descriptor(uint32_t font, UiFontDescriptor *descriptor) {
  struct FontDescriptor native = {0};
  uint32_t status = UD_SYS_GetFontDescriptorV1(font, &native);
  if (status != SyscallReturnCode_OKAY) return status;
  if ((native.source != FontSource_AcquireSystemDefault &&
       native.source != FontSource_AcquireBuiltinBitmap) ||
      (native.fallback != GlyphFallbackPolicy_FallbackFaceNotdef &&
       native.fallback != GlyphFallbackPolicy_FallbackBitmapForUnmapped) ||
      (native.format.style != TextStyle_StyleRegular &&
       native.format.style != TextStyle_StyleBold) ||
      (native.format.layout != TextLayoutMode_LayoutProportional &&
       native.format.layout != TextLayoutMode_LayoutUniformGrid) ||
      (native.format.repertoire != TextRepertoire_RepertoireBasic &&
       native.format.repertoire != TextRepertoire_RepertoireTerminal))
    return SyscallReturnCode_INVALID_ARGUMENT;
  descriptor->source = native.source == FontSource_AcquireSystemDefault
                           ? UNDOS_FONT_SYSTEM_DEFAULT : UNDOS_FONT_BUILTIN_BITMAP;
  descriptor->fallback = native.fallback == GlyphFallbackPolicy_FallbackFaceNotdef
                             ? UNDOS_GLYPH_FALLBACK_NOTDEF : UNDOS_GLYPH_FALLBACK_BITMAP;
  descriptor->style = native.format.style == TextStyle_StyleRegular
                          ? UNDOS_TEXT_REGULAR : UNDOS_TEXT_BOLD;
  descriptor->layout = native.format.layout == TextLayoutMode_LayoutProportional
                           ? UNDOS_TEXT_PROPORTIONAL : UNDOS_TEXT_UNIFORM_GRID;
  descriptor->repertoire = native.format.repertoire == TextRepertoire_RepertoireBasic
                               ? UNDOS_TEXT_BASIC : UNDOS_TEXT_TERMINAL;
  descriptor->generation = native.generation;
  return status;
}

uint32_t ui_backend_create_font_indirect(const UiFontDescriptor *descriptor,
                                         uint32_t basis, uint32_t *font,
                                         uint32_t *generation) {
  struct FontDescriptor native = {0};
  if (!ui_map_font_source(descriptor->source, &native.source) ||
      !ui_map_glyph_fallback(descriptor->fallback, &native.fallback) ||
      !ui_map_text_style(descriptor->style, &native.format.style) ||
      !ui_map_text_layout(descriptor->layout, &native.format.layout) ||
      !ui_map_text_repertoire(descriptor->repertoire, &native.format.repertoire))
    return SyscallReturnCode_INVALID_ARGUMENT;
  native.generation = descriptor->generation;
  FONT_HANDLE result = 0;
  uint32_t version = 0;
  uint32_t status = UD_SYS_CreateFontIndirectV1(&native, basis, &result, &version);
  if (status == SyscallReturnCode_OKAY) {
    *font = result;
    *generation = version;
  }
  return status;
}

uint32_t ui_backend_select_font(HANDLER dc, FONT_HANDLE font,
                                FONT_HANDLE *previous) {
  FONT_HANDLE result = 0;
  uint32_t status = UD_SYS_SelectFontV1(dc, font, &result);
  if (status == SyscallReturnCode_OKAY) *previous = result;
  return status;
}

uint32_t ui_backend_set_font_text_format(uint32_t font, uint32_t style,
                                         uint32_t layout,
                                         uint32_t repertoire) {
  enum TextStyle nativeStyle;
  enum TextLayoutMode nativeLayout;
  enum TextRepertoire nativeRepertoire;
  if (!ui_map_text_style(style, &nativeStyle) ||
      !ui_map_text_layout(layout, &nativeLayout) ||
      !ui_map_text_repertoire(repertoire, &nativeRepertoire))
    return SyscallReturnCode_INVALID_ARGUMENT;
  struct TextFormat format = {
      .style = nativeStyle,
      .layout = nativeLayout,
      .repertoire = nativeRepertoire};
  return UD_SYS_SetFontTextFormatV1(font, &format);
}

uint32_t ui_backend_get_font_metrics(uint32_t font, UiTextMetrics *metrics) {
  struct TextMetrics result = {0};
  uint32_t status = UD_SYS_GetFontMetricsV1(font, &result);
  if (status == SyscallReturnCode_OKAY) {
    metrics->generation = result.generation;
    metrics->ascent = result.ascent;
    metrics->descent = result.descent;
    metrics->lineGap = result.lineGap;
    metrics->lineHeight = result.lineHeight;
    metrics->baselineOffset = result.baselineOffset;
    metrics->cellWidth = result.cellWidth;
    metrics->cellHeight = result.cellHeight;
    metrics->inkLeft = result.inkLeft;
    metrics->inkTop = result.inkTop;
    metrics->inkRight = result.inkRight;
    metrics->inkBottom = result.inkBottom;
  }
  return status;
}

uint32_t ui_backend_measure_text(uint32_t font, const char *text,
                                 UiTextExtent *extent) {
  struct TextExtent result = {0};
  uint32_t status = UD_SYS_MeasureTextV1(font, text, &result);
  if (status == SyscallReturnCode_OKAY) {
    extent->generation = result.generation;
    extent->advanceWidth = result.advanceWidth;
    extent->lineHeight = result.lineHeight;
    extent->baselineOffset = result.baselineOffset;
    extent->inkLeft = result.inkLeft;
    extent->inkTop = result.inkTop;
    extent->inkRight = result.inkRight;
    extent->inkBottom = result.inkBottom;
  }
  return status;
}

uint32_t ui_backend_draw_text(uint32_t dc, int32_t x, int32_t y,
                              const char *text) {
  return UD_SYS_DrawTextV1(dc, x, y, text);
}
