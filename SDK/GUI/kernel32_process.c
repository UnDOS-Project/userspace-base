#include <undoscrt/string.h>
#include <windows.h>

#include "private/backend.h"
#include "private/ui_internal.h"

/* Modules, the process and the system. A module handle is the address the
   module is loaded at, which is also the HINSTANCE of the program. */

static BOOL is_separator(char c) { return c == '/' || c == '\\'; }

static const char *file_name(const char *path) {
  const char *name = path;
  for (; *path; ++path)
    if (is_separator(*path)) name = path + 1;
  return name;
}

static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

/* Ignores ASCII case. `name` may leave out the extension of `file`. */
static BOOL same_file(const char *file, const char *name) {
  while (*name && (lower(*file) == lower(*name) || (is_separator(*file) && is_separator(*name)))) {
    ++file;
    ++name;
  }
  return !*name && (!*file || (*file == '.' && !strchr(file + 1, '.') && !strchr(file, '/')));
}

/* Guards the module list. It is held while constructors and destructors run, so
   they can load and free libraries, but must not wait for a thread that does. */
static CRITICAL_SECTION modulesLock;
static volatile LONG modulesLockState; /* 1 while it is made, then 2 */

static void lock_modules(void) {
  if (modulesLockState != 2) {
    if (InterlockedCompareExchange(&modulesLockState, 1, 0) == 0) {
      InitializeCriticalSection(&modulesLock);
      (void)InterlockedExchange(&modulesLockState, 2);
    }
    while (modulesLockState != 2) Sleep(1);
  }
  EnterCriticalSection(&modulesLock);
}
static void unlock_modules(void) { LeaveCriticalSection(&modulesLock); }

static BOOL find_module(HMODULE handle, UiModule *module) {
  for (uint32_t i = 0; ui_backend_module(i, module); ++i)
    if (!handle || module->base == (uintptr_t)handle) return TRUE;
  ui_core_failure(UI_STATUS_NOT_FOUND, ERROR_MOD_NOT_FOUND);
  return FALSE;
}

HMODULE GetModuleHandle(LPCSTR name) {
  UiModule module;
  HMODULE found = NULL;
  lock_modules();
  if (!name) found = find_module(NULL, &module) ? (HMODULE)module.base : NULL;
  else {
    const BOOL path = *file_name(name) && file_name(name) != name;
    for (uint32_t i = 0; !found && *name && ui_backend_module(i, &module); ++i)
      if (same_file(path ? module.path : file_name(module.path), name)) found = (HMODULE)module.base;
    if (!found) ui_core_failure(UI_STATUS_NOT_FOUND, ERROR_MOD_NOT_FOUND);
  }
  unlock_modules();
  return found;
}

static void load_failure(uint32_t result) {
  switch (result) {
    case UI_LOAD_INVALID_IMAGE: ui_core_failure(UI_STATUS_UNKNOWN, ERROR_BAD_EXE_FORMAT); break;
    case UI_LOAD_UNRESOLVED_SYMBOL: ui_core_failure(UI_STATUS_NOT_FOUND, ERROR_PROC_NOT_FOUND); break;
    case UI_LOAD_NO_RESOURCES: ui_core_failure(UI_STATUS_UNKNOWN, ERROR_NOT_ENOUGH_MEMORY); break;
    case UI_LOAD_BUSY: ui_core_failure(UI_STATUS_ACCESS_DENIED, ERROR_ACCESS_DENIED); break;
    default: ui_core_failure(UI_STATUS_NOT_FOUND, ERROR_MOD_NOT_FOUND); break;
  }
}

/* Tries `file` in `directory`, which is used up to `length`. */
static uint32_t load_from(const char *directory, size_t length, const char *file, uintptr_t *base) {
  char path[MAX_PATH], full[MAX_PATH];
  const size_t size = strlen(file) + 1;
  if (length + 1 + size > sizeof(path)) return UI_LOAD_NOT_FOUND;
  memcpy(path, directory, length);
  path[length] = '/';
  memcpy(path + length + 1, file, size);
  const DWORD used = GetFullPathName(path, sizeof(full), full, NULL);
  return used && used < sizeof(full) ? ui_backend_load_module(full, base) : UI_LOAD_NOT_FOUND;
}

static uint32_t search_library(const char *file, uintptr_t *base) {
  UiModule module;
  for (uint32_t i = 0; ui_backend_module(i, &module); ++i)
    if (same_file(file_name(module.path), file) && strlen(file_name(module.path)) == strlen(file))
      return ui_backend_load_module(module.path, base);
  uint32_t result = UI_LOAD_NOT_FOUND;
  if (ui_backend_module(0, &module))
    result = load_from(module.path, (size_t)(file_name(module.path) - module.path), file, base);
  if (result == UI_LOAD_NOT_FOUND) result = load_from("/System", 7, file, base);
  if (result == UI_LOAD_NOT_FOUND) result = load_from(".", 1, file, base);
  return result;
}

HMODULE LoadLibrary(LPCSTR name) {
  char file[MAX_PATH];
  const size_t length = name ? strlen(name) : 0;
  if (!length || !*file_name(name)) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return NULL;
  }
  if (length + sizeof(".so") > sizeof(file)) {
    load_failure(UI_LOAD_NOT_FOUND);
    return NULL;
  }
  memcpy(file, name, length + 1);
  /* As in Win32, a final period means that there is no extension. */
  if (file[length - 1] == '.') file[length - 1] = 0;
  else if (!strchr(file_name(file), '.')) memcpy(file + length, ".so", sizeof(".so"));

  uintptr_t base = 0;
  uint32_t result = UI_LOAD_NOT_FOUND;
  lock_modules();
  if (file_name(file) == file) result = search_library(file, &base);
  else {
    char full[MAX_PATH];
    const DWORD used = GetFullPathName(file, sizeof(full), full, NULL);
    if (used && used < sizeof(full)) result = ui_backend_load_module(full, &base);
  }
  unlock_modules();
  if (result == UI_LOAD_OK) return (HMODULE)base;
  load_failure(result);
  return NULL;
}

BOOL FreeLibrary(HMODULE handle) {
  lock_modules();
  const uint32_t result = ui_backend_unload_module((uintptr_t)handle);
  unlock_modules();
  if (result == UI_LOAD_OK) return TRUE;
  load_failure(result);
  return FALSE;
}

DWORD GetModuleFileName(HMODULE handle, LPSTR path, DWORD size) {
  UiModule module;
  if (!path) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return 0;
  }
  lock_modules();
  if (!find_module(handle, &module)) {
    unlock_modules();
    return 0;
  }
  const size_t length = strlen(module.path);
  const size_t copied = length < size ? length : size ? size - 1 : 0;
  if (size) {
    memcpy(path, module.path, copied);
    path[copied] = 0;
  }
  unlock_modules();
  if (length < size) return (DWORD)length;
  ui_core_failure(UI_STATUS_INVALID_SIZE, ERROR_INSUFFICIENT_BUFFER);
  return size;
}

FARPROC GetProcAddress(HMODULE handle, LPCSTR name) {
  enum { BIND_LOCAL = 0, VISIBILITY_DEFAULT = 0, VISIBILITY_PROTECTED = 3, SECTION_UNDEFINED = 0 };
  UiModule module;
  lock_modules();
  const BOOL known = find_module(handle, &module);
  unlock_modules();
  /* The caller keeps the module loaded while it uses the handle. */
  if (!known) return NULL;
  /* ELF symbols have no ordinals. */
  for (uint32_t i = 1; !IS_INTRESOURCE(name) && i < module.symbolCount; ++i) {
    const UiSymbol *symbol = &module.symbols[i];
    const int visibility = symbol->other & 3;
    if (symbol->section == SECTION_UNDEFINED || symbol->info >> 4 == BIND_LOCAL ||
        (visibility != VISIBILITY_DEFAULT && visibility != VISIBILITY_PROTECTED) ||
        symbol->name >= module.stringsSize || strcmp(module.strings + symbol->name, name))
      continue;
    return (FARPROC)(module.bias + symbol->value);
  }
  ui_core_failure(UI_STATUS_NOT_FOUND, ERROR_PROC_NOT_FOUND);
  return NULL;
}

DWORD GetCurrentProcessId(void) { return ui_backend_current_process_id(); }
HANDLE GetCurrentProcess(void) { return (HANDLE)-1; }

BOOL TerminateProcess(HANDLE process, UINT code) {
  if (process == GetCurrentProcess()) ui_backend_exit_process(code);
  const uint32_t status = ui_backend_terminate_process((uint32_t)process, code);
  if (status == UI_STATUS_OK) return TRUE;
  ui_core_failure(status, status == UI_STATUS_INVALID_ARGUMENT ? ERROR_INVALID_HANDLE
                                                               : ui_core_error_from_status(status));
  return FALSE;
}

void GetSystemInfo(LPSYSTEM_INFO info) {
  const uint32_t signature = ui_backend_processor_signature();
  const uint32_t family = signature >> 8 & 15, model = signature >> 4 & 15;
  const uint32_t count = ui_backend_processor_count();
  memset(info, 0, sizeof(*info));
  info->wProcessorArchitecture = PROCESSOR_ARCHITECTURE_INTEL;
  info->dwPageSize = 4096;
  info->lpMinimumApplicationAddress = (LPVOID)(uintptr_t)0x00010000u;
  info->lpMaximumApplicationAddress = (LPVOID)(uintptr_t)0xBFFFFFFFu;
  info->dwActiveProcessorMask = count < 32 ? (1u << count) - 1 : 0xFFFFFFFFu;
  info->dwNumberOfProcessors = count;
  info->dwProcessorType = family <= 3 ? PROCESSOR_INTEL_386
                          : family == 4 ? PROCESSOR_INTEL_486 : PROCESSOR_INTEL_PENTIUM;
  info->dwAllocationGranularity = 4096;
  /* Later families are counted on from 15. */
  info->wProcessorLevel = (WORD)(family == 15 ? 15 + (signature >> 20 & 255) : family);
  info->wProcessorRevision =
      (WORD)((model | (family == 6 || family == 15 ? signature >> 12 & 0xF0 : 0)) << 8 | (signature & 15));
}
