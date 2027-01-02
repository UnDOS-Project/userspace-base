#include <undoscrt/string.h>
#include <windows.h>
#include <undoscrt/heap.h>
#include <undoscrt/process.h>

#include "private/backend.h"
#include "private/ui_internal.h"

/* kernel32 threads and synchronisation over the PROC syscalls. A thread
   handle and an event handle are kernel handles: WaitForSingleObject and
   CloseHandle work on both. The SDK's window tables are not locked, so only
   the thread that created a window may use it; other threads should post
   messages to it. */

typedef struct ThreadStart {
  LPTHREAD_START_ROUTINE routine;
  LPVOID parameter;
} ThreadStart;

static BOOL ok(uint32_t status) {
  if (status == UI_STATUS_OK) return TRUE;
  ui_core_failure(status, ui_core_error_from_status(status));
  return FALSE;
}

/* The kernel enters here with a zero return address and the block as the
   only argument; the routine's result becomes the thread's exit code. */
static void thread_start(ThreadStart *start) {
  const LPTHREAD_START_ROUTINE routine = start->routine;
  const LPVOID parameter = start->parameter;
  crt_free(start);
  ExitThread(routine(parameter));
}

HANDLE CreateThread(LPSECURITY_ATTRIBUTES attributes, SIZE_T stackSize,
                    LPTHREAD_START_ROUTINE routine, LPVOID parameter,
                    DWORD flags, LPDWORD threadId) {
  (void)attributes;
  if (threadId) *threadId = 0;
  if (!routine || stackSize > 0x400000u) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return 0;
  }
  if (flags & CREATE_SUSPENDED) {
    ui_core_failure(UI_STATUS_UNSUPPORTED, ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
  }
  ThreadStart *start = (ThreadStart *)crt_malloc(sizeof(ThreadStart));
  if (!start) {
    ui_core_failure(UI_STATUS_OUT_OF_MEMORY, ERROR_NOT_ENOUGH_MEMORY);
    return 0;
  }
  start->routine = routine;
  start->parameter = parameter;
  uint32_t handle = 0, id = 0;
  if (!ok(ui_backend_create_thread((uintptr_t)&thread_start,
                                   (uintptr_t)start, (uint32_t)stackSize,
                                   &handle, &id))) {
    crt_free(start);
    return 0;
  }
  if (threadId) *threadId = id;
  return (HANDLE)handle;
}

void ExitThread(DWORD code) {
  crt_thread_exit();
  ui_backend_exit_thread(code);
}

BOOL GetExitCodeThread(HANDLE thread, LPDWORD code) {
  if (!code) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return FALSE;
  }
  if (thread == GetCurrentThread()) {
    *code = STILL_ACTIVE;
    return TRUE;
  }
  uint32_t value = 0;
  const uint32_t status = ui_backend_thread_exit_code(thread, &value);
  if (status == UI_STATUS_OK) {
    *code = value;
    return TRUE;
  }
  if (status == UI_STATUS_RETRY) {
    *code = STILL_ACTIVE;
    return TRUE;
  }
  return ok(status);
}

HANDLE GetCurrentThread(void) { return (HANDLE)-2; }

BOOL SetThreadPriority(HANDLE thread, int priority) {
  return ok(ui_backend_set_thread_priority(thread, priority));
}

int GetThreadPriority(HANDLE thread) {
  int32_t priority = 0;
  return ok(ui_backend_thread_priority(thread, &priority)) ? priority : THREAD_PRIORITY_ERROR_RETURN;
}

DWORD GetCurrentThreadId(void) { return ui_backend_current_thread_id(); }

/* Named mutexes are kernel objects that other programs can open. Unnamed
   mutexes and all semaphores are SDK objects: a count under a guard, plus an
   auto-reset event that is signalled while the count may be available. Their
   handles carry a tag that kernel handles, which are small, never have. */
#define SYNC_TAG 0x53590000u
#define SYNC_LIMIT 128u
#define WAIT_SLICE_MS 10u

typedef struct SyncObject {
  BOOL used, mutex;
  LONG count, maximum; /* mutex: count is 1 when free */
  DWORD owner;
  LONG depth;
  uint32_t event;
} SyncObject;

static SyncObject syncObjects[SYNC_LIMIT];
static LONG volatile syncGuard;

static void sync_enter(void) {
  while (UndosInterlockedExchange(&syncGuard, 1)) ui_backend_sleep(1);
}
static void sync_leave(void) { (void)UndosInterlockedExchange(&syncGuard, 0); }

static BOOL is_sync(HANDLE handle) { return (handle & 0xFFFF0000u) == SYNC_TAG; }

/* Call with the guard held. */
static SyncObject *sync_object(HANDLE handle) {
  const uint32_t index = (uint32_t)(handle & 0xFFFFu);
  return is_sync(handle) && index < SYNC_LIMIT && syncObjects[index].used ? &syncObjects[index] : NULL;
}

static HANDLE sync_create(BOOL mutex, LONG count, LONG maximum, LPCSTR name) {
  if (name) {
    ui_core_failure(UI_STATUS_UNSUPPORTED, ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
  }
  uint32_t event = 0;
  if (!ok(ui_backend_create_event(FALSE, count > 0, &event))) return 0;
  sync_enter();
  for (uint32_t i = 0; i < SYNC_LIMIT; ++i) {
    SyncObject *object = &syncObjects[i];
    if (object->used) continue;
    *object = (SyncObject){.used = TRUE, .mutex = mutex, .count = count, .maximum = maximum, .event = event};
    if (mutex && !count) {
      object->owner = GetCurrentThreadId();
      object->depth = 1;
    }
    sync_leave();
    return (HANDLE)(SYNC_TAG | i);
  }
  sync_leave();
  (void)ui_backend_close_handle(event);
  ui_core_failure(UI_STATUS_OUT_OF_MEMORY, ERROR_NOT_ENOUGH_MEMORY);
  return 0;
}

/* Takes the object if it is free, without waiting. Returns the kernel event
   to wait on through `event` when it is not. */
static uint32_t sync_try(HANDLE handle, uint32_t *event) {
  uint32_t status = UI_STATUS_TIMEOUT;
  sync_enter();
  SyncObject *object = sync_object(handle);
  if (!object) status = UI_STATUS_INVALID_ARGUMENT;
  else {
    *event = object->event;
    if (object->mutex && object->depth && object->owner == GetCurrentThreadId()) {
      ++object->depth;
      status = UI_STATUS_OK;
    } else if (object->count > 0) {
      if (object->mutex) {
        object->owner = GetCurrentThreadId();
        object->depth = 1;
      }
      /* Wake the next waiter: one signal may cover several released counts. */
      if (--object->count > 0) (void)ui_backend_set_event(object->event);
      status = UI_STATUS_OK;
    }
  }
  sync_leave();
  return status;
}

static uint32_t try_wait(HANDLE handle) {
  uint32_t event = 0;
  if (handle == GetCurrentThread()) return UI_STATUS_TIMEOUT;
  return is_sync(handle) ? sync_try(handle, &event) : ui_backend_wait_object((uint32_t)handle, 0);
}

/* Undoes a successful try_wait. Setting a thread's or a process's handle
   fails, which is right: waiting does not change them. */
static void undo_wait(HANDLE handle) {
  if (!is_sync(handle)) {
    if (ui_backend_set_event((uint32_t)handle) != UI_STATUS_OK)
      (void)ui_backend_release_mutex((uint32_t)handle);
    return;
  }
  sync_enter();
  SyncObject *object = sync_object(handle);
  if (object && (!object->mutex || !--object->depth)) {
    ++object->count;
    (void)ui_backend_set_event(object->event);
  }
  sync_leave();
}

/* Milliseconds left of a wait that began at `start`. */
static DWORD remaining(DWORD start, DWORD milliseconds) {
  if (milliseconds == INFINITE) return INFINITE;
  const DWORD elapsed = ui_backend_tick_ms() - start;
  return elapsed < milliseconds ? milliseconds - elapsed : 0;
}

static uint32_t sync_wait(HANDLE handle, DWORD milliseconds) {
  const DWORD start = ui_backend_tick_ms();
  for (;;) {
    uint32_t event = 0;
    uint32_t status = sync_try(handle, &event);
    const DWORD left = remaining(start, milliseconds);
    if (status != UI_STATUS_TIMEOUT || !left) return status;
    status = ui_backend_wait_object(event, left);
    if (status != UI_STATUS_OK && status != UI_STATUS_TIMEOUT) return status;
    if (status == UI_STATUS_TIMEOUT) return sync_try(handle, &event);
  }
}

static BOOL mutex_name(LPCSTR name) {
  if (name && *name && strlen(name) < 64) return TRUE;
  ui_core_failure(UI_STATUS_INVALID_ARGUMENT,
                  name && *name ? ERROR_FILENAME_EXCED_RANGE : ERROR_INVALID_PARAMETER);
  return FALSE;
}

HANDLE CreateMutex(LPSECURITY_ATTRIBUTES attributes, BOOL initialOwner, LPCSTR name) {
  (void)attributes;
  if (name && *name) {
    uint32_t handle = 0, existed = 0;
    if (!mutex_name(name) || !ok(ui_backend_create_mutex(name, initialOwner != FALSE, &handle, &existed)))
      return 0;
    /* Programs tell by this whether they are the first. */
    SetLastError(existed ? ERROR_ALREADY_EXISTS : ERROR_SUCCESS);
    return (HANDLE)handle;
  }
  name = NULL;
  return sync_create(TRUE, initialOwner ? 0 : 1, 1, name);
}

HANDLE OpenMutex(DWORD access, BOOL inherit, LPCSTR name) {
  (void)access;
  (void)inherit;
  uint32_t handle = 0;
  if (!mutex_name(name)) return 0;
  const uint32_t status = ui_backend_open_mutex(name, &handle);
  if (status == UI_STATUS_NOT_FOUND) {
    ui_core_failure(status, ERROR_FILE_NOT_FOUND);
    return 0;
  }
  return ok(status) ? (HANDLE)handle : 0;
}

HANDLE CreateSemaphore(LPSECURITY_ATTRIBUTES attributes, LONG initialCount, LONG maximumCount, LPCSTR name) {
  (void)attributes;
  if (initialCount < 0 || maximumCount <= 0 || initialCount > maximumCount) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return 0;
  }
  return sync_create(FALSE, initialCount, maximumCount, name);
}

static BOOL sync_release(HANDLE handle, BOOL mutex, LONG count, LONG *previous) {
  DWORD error = 0;
  sync_enter();
  SyncObject *object = sync_object(handle);
  if (!object || object->mutex != mutex) error = ERROR_INVALID_HANDLE;
  else if (mutex) {
    if (!object->depth || object->owner != GetCurrentThreadId()) error = ERROR_NOT_OWNER;
    else if (!--object->depth) object->count = 1;
  } else if (count <= 0) error = ERROR_INVALID_PARAMETER;
  else if (count > object->maximum - object->count) error = ERROR_TOO_MANY_POSTS;
  else {
    if (previous) *previous = object->count;
    object->count += count;
  }
  if (!error && object->count > 0) (void)ui_backend_set_event(object->event);
  sync_leave();
  if (!error) return TRUE;
  ui_core_failure(UI_STATUS_INVALID_ARGUMENT, error);
  return FALSE;
}

BOOL ReleaseMutex(HANDLE mutex) {
  if (is_sync(mutex)) return sync_release(mutex, TRUE, 1, NULL);
  const uint32_t status = ui_backend_release_mutex((uint32_t)mutex);
  if (status == UI_STATUS_OK) return TRUE;
  ui_core_failure(status, status == UI_STATUS_ACCESS_DENIED ? ERROR_NOT_OWNER : ERROR_INVALID_HANDLE);
  return FALSE;
}
BOOL ReleaseSemaphore(HANDLE semaphore, LONG count, LONG *previousCount) {
  return sync_release(semaphore, FALSE, count, previousCount);
}

static BOOL sync_close(HANDLE handle) {
  sync_enter();
  SyncObject *object = sync_object(handle);
  const uint32_t event = object ? object->event : 0;
  if (object) object->used = FALSE;
  sync_leave();
  if (object) return ok(ui_backend_close_handle(event));
  ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_HANDLE);
  return FALSE;
}

DWORD WaitForMultipleObjects(DWORD count, const HANDLE *handles, BOOL waitAll, DWORD milliseconds) {
  if (!count || count > MAXIMUM_WAIT_OBJECTS || !handles) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_PARAMETER);
    return WAIT_FAILED;
  }
  if (count == 1) return WaitForSingleObject(handles[0], milliseconds);
  const DWORD start = ui_backend_tick_ms();
  BOOL abandoned = FALSE;
  for (;;) {
    DWORD taken = 0;
    for (DWORD i = 0; i < count; ++i) {
      const uint32_t status = try_wait(handles[i]);
      if (status == UI_STATUS_OK || status == UI_STATUS_ABANDONED) {
        if (!waitAll) return (status == UI_STATUS_OK ? WAIT_OBJECT_0 : WAIT_ABANDONED_0) + i;
        if (status == UI_STATUS_ABANDONED) abandoned = TRUE;
        ++taken;
        continue;
      }
      if (status != UI_STATUS_TIMEOUT) {
        if (waitAll) while (taken) undo_wait(handles[--taken]);
        (void)ok(status);
        return WAIT_FAILED;
      }
      if (waitAll) break;
    }
    if (waitAll && taken == count) return abandoned ? WAIT_ABANDONED_0 : WAIT_OBJECT_0;
    /* Not all are ready: hold none of them while waiting. */
    while (taken) undo_wait(handles[--taken]);
    const DWORD left = remaining(start, milliseconds);
    if (!left) return WAIT_TIMEOUT;
    ui_backend_sleep(left < WAIT_SLICE_MS ? left : WAIT_SLICE_MS);
  }
}

DWORD WaitForSingleObject(HANDLE handle, DWORD milliseconds) {
  if (handle == GetCurrentThread()) {
    /* A thread cannot see its own end. */
    do ui_backend_sleep(milliseconds);
    while (milliseconds == INFINITE);
    return WAIT_TIMEOUT;
  }
  const uint32_t status = is_sync(handle) ? sync_wait(handle, milliseconds)
                                          : ui_backend_wait_object(handle, milliseconds);
  if (status == UI_STATUS_OK) return WAIT_OBJECT_0;
  if (status == UI_STATUS_TIMEOUT) return WAIT_TIMEOUT;
  if (status == UI_STATUS_ABANDONED) return WAIT_ABANDONED;
  (void)ok(status);
  return WAIT_FAILED;
}

void Sleep(DWORD milliseconds) { ui_backend_sleep(milliseconds); }

HANDLE CreateEvent(LPSECURITY_ATTRIBUTES attributes, BOOL manualReset,
                   BOOL initialState, LPCSTR name) {
  (void)attributes;
  if (name) {
    ui_core_failure(UI_STATUS_UNSUPPORTED, ERROR_CALL_NOT_IMPLEMENTED);
    return 0;
  }
  uint32_t handle = 0;
  if (!ok(ui_backend_create_event(manualReset != FALSE, initialState != FALSE, &handle)))
    return 0;
  return (HANDLE)handle;
}

BOOL SetEvent(HANDLE event) { return ok(ui_backend_set_event(event)); }
BOOL ResetEvent(HANDLE event) { return ok(ui_backend_reset_event(event)); }

BOOL CloseHandle(HANDLE handle) {
  if (!handle || handle == INVALID_HANDLE_VALUE) {
    ui_core_failure(UI_STATUS_INVALID_ARGUMENT, ERROR_INVALID_HANDLE);
    return FALSE;
  }
  if (handle == GetCurrentThread()) return TRUE;
  if (is_sync(handle)) return sync_close(handle);
  return ok(ui_backend_close_handle(handle));
}

/* Interlocked operations. The SDK targets a plain 386 (-march=i386), which
   has no CMPXCHG or XADD; only XCHG is atomic there. On i386 every
   interlocked update therefore runs under a tiny XCHG spin lock (sleeping
   while contended, so it is safe on one CPU with preemption). Other targets
   use the compiler's atomics. */
#if defined(__i386__)
static volatile LONG interlock_guard;
static void interlock_enter(void) {
  while (__atomic_exchange_n(&interlock_guard, 1, __ATOMIC_ACQUIRE)) Sleep(1);
}
static void interlock_leave(void) { __atomic_store_n(&interlock_guard, 0, __ATOMIC_RELEASE); }
LONG UndosInterlockedAdd(LONG volatile *target, LONG delta) {
  interlock_enter();
  LONG value = *target + delta;
  *target = value;
  interlock_leave();
  return value;
}
LONG UndosInterlockedExchange(LONG volatile *target, LONG value) {
  interlock_enter();
  LONG old = *target;
  *target = value;
  interlock_leave();
  return old;
}
LONG UndosInterlockedCompareExchange(LONG volatile *target, LONG value, LONG comparand) {
  interlock_enter();
  LONG old = *target;
  if (old == comparand) *target = value;
  interlock_leave();
  return old;
}
#else
LONG UndosInterlockedAdd(LONG volatile *target, LONG delta) {
  return __atomic_add_fetch(target, delta, __ATOMIC_SEQ_CST);
}
LONG UndosInterlockedExchange(LONG volatile *target, LONG value) {
  return __atomic_exchange_n(target, value, __ATOMIC_SEQ_CST);
}
LONG UndosInterlockedCompareExchange(LONG volatile *target, LONG value, LONG comparand) {
  __atomic_compare_exchange_n(target, &comparand, value, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
  return comparand;
}
#endif

/* Critical sections: LockCount starts at -1 and counts waiters; contended
   threads sleep on an auto-reset event created with the section. */
void InitializeCriticalSection(LPCRITICAL_SECTION section) {
  section->LockCount = -1;
  section->RecursionCount = 0;
  section->OwningThread = 0;
  uint32_t event = 0;
  section->LockSemaphore =
      ui_backend_create_event(FALSE, FALSE, &event) == UI_STATUS_OK ? (HANDLE)event : 0;
}

void DeleteCriticalSection(LPCRITICAL_SECTION section) {
  if (section->LockSemaphore) (void)ui_backend_close_handle(section->LockSemaphore);
  section->LockSemaphore = 0;
}

void EnterCriticalSection(LPCRITICAL_SECTION section) {
  const DWORD self = GetCurrentThreadId();
  if (section->OwningThread == self && section->RecursionCount) {
    ++section->RecursionCount;
    (void)UndosInterlockedAdd(&section->LockCount, 1);
    return;
  }
  if (UndosInterlockedAdd(&section->LockCount, 1) != 0) {
    if (section->LockSemaphore)
      (void)ui_backend_wait_object(section->LockSemaphore, INFINITE);
  }
  section->OwningThread = self;
  section->RecursionCount = 1;
}

BOOL TryEnterCriticalSection(LPCRITICAL_SECTION section) {
  const DWORD self = GetCurrentThreadId();
  if (section->OwningThread == self && section->RecursionCount) {
    ++section->RecursionCount;
    (void)UndosInterlockedAdd(&section->LockCount, 1);
    return TRUE;
  }
  if (UndosInterlockedCompareExchange(&section->LockCount, 0, -1) != -1)
    return FALSE;
  section->OwningThread = self;
  section->RecursionCount = 1;
  return TRUE;
}

void LeaveCriticalSection(LPCRITICAL_SECTION section) {
  if (--section->RecursionCount > 0) {
    (void)UndosInterlockedAdd(&section->LockCount, -1);
    return;
  }
  section->OwningThread = 0;
  if (UndosInterlockedAdd(&section->LockCount, -1) >= 0 &&
      section->LockSemaphore)
    (void)ui_backend_set_event(section->LockSemaphore);
}
