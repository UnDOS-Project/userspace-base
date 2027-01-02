#ifndef UNDOS_WINBASE_H
#define UNDOS_WINBASE_H

/* kernel32-style file API and ShellExecute. Included by windows.h.
   UnDOS has a single root: paths are absolute ("/DIR/FILE"), '\\' is
   accepted as a separator, and ':' is not a valid name character. There is no
   GetLogicalDrives; GetDriveType/GetVolumeInformation take mount points. */

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/* HANDLE matches the UnDOS syscall headers (a pointer-sized object handle:
   32-bit on i386, 64-bit on hosted builds); Win32 code treats it as opaque. */
typedef uintptr_t HANDLE;
typedef HANDLE *LPHANDLE, *PHANDLE;
#define INVALID_HANDLE_VALUE ((HANDLE)0xFFFFFFFFu)
#define MAX_PATH 260
#define INVALID_FILE_ATTRIBUTES ((DWORD)-1)

#define ERROR_FILE_NOT_FOUND 2
#define ERROR_PATH_NOT_FOUND 3
#define ERROR_ACCESS_DENIED 5
#define ERROR_NOT_SAME_DEVICE 17
#define ERROR_NO_MORE_FILES 18
#define ERROR_SHARING_VIOLATION 32
#define ERROR_FILE_EXISTS 80
#define ERROR_INVALID_NAME 123
#define ERROR_MOD_NOT_FOUND 126
#define ERROR_PROC_NOT_FOUND 127
#define ERROR_BAD_EXE_FORMAT 193
#define ERROR_DIR_NOT_EMPTY 145
#define ERROR_ALREADY_EXISTS 183
#define ERROR_FILENAME_EXCED_RANGE 206
#define ERROR_DIRECTORY 267
#define ERROR_BAD_LENGTH 24
#define ERROR_NOT_OWNER 288
#define ERROR_TOO_MANY_POSTS 298
#define ERROR_NEGATIVE_SEEK 131

#define FILE_ATTRIBUTE_READONLY 0x00000001
#define FILE_ATTRIBUTE_HIDDEN 0x00000002
#define FILE_ATTRIBUTE_SYSTEM 0x00000004
#define FILE_ATTRIBUTE_DIRECTORY 0x00000010
#define FILE_ATTRIBUTE_ARCHIVE 0x00000020
#define FILE_ATTRIBUTE_NORMAL 0x00000080

#define FILE_CASE_PRESERVED_NAMES 0x00000002
#define FILE_READ_ONLY_VOLUME 0x00080000

#define DRIVE_UNKNOWN 0
#define DRIVE_NO_ROOT_DIR 1
#define DRIVE_REMOVABLE 2
#define DRIVE_FIXED 3
#define DRIVE_REMOTE 4
#define DRIVE_CDROM 5
#define DRIVE_RAMDISK 6

#define MOVEFILE_REPLACE_EXISTING 0x00000001
#define MOVEFILE_COPY_ALLOWED 0x00000002
#define UNDOS_FILE_BASIC_ATTRIBUTES 1u
#define UNDOS_FILE_BASIC_CREATION_TIME 2u
#define UNDOS_FILE_BASIC_LAST_ACCESS_TIME 4u
#define UNDOS_FILE_BASIC_LAST_WRITE_TIME 8u

typedef struct UNDOS_BASIC_FILE_INFORMATION {
  DWORD attributes;
  uint64_t creationTime, lastAccessTime, lastWriteTime;
} UNDOS_BASIC_FILE_INFORMATION;

BOOL SetBasicFileInformationByHandle(HANDLE file, DWORD fields,
                                     const UNDOS_BASIC_FILE_INFORMATION *information);
BOOL FileRenameByHandle(HANDLE sourceFile, HANDLE destinationDirectory,
                        LPCSTR newName, DWORD flags);
BOOL DeleteFileByHandle(HANDLE file);

typedef struct _FILETIME {
  DWORD dwLowDateTime;
  DWORD dwHighDateTime;
} FILETIME, *PFILETIME, *LPFILETIME;

typedef struct _SYSTEMTIME {
  WORD wYear;
  WORD wMonth;
  WORD wDayOfWeek;
  WORD wDay;
  WORD wHour;
  WORD wMinute;
  WORD wSecond;
  WORD wMilliseconds;
} SYSTEMTIME, *PSYSTEMTIME, *LPSYSTEMTIME;

typedef struct _WIN32_FIND_DATAA {
  DWORD dwFileAttributes;
  FILETIME ftCreationTime;
  FILETIME ftLastAccessTime;
  FILETIME ftLastWriteTime;
  DWORD nFileSizeHigh;
  DWORD nFileSizeLow;
  DWORD dwReserved0;
  DWORD dwReserved1;
  char cFileName[MAX_PATH];
  char cAlternateFileName[14];
} WIN32_FIND_DATAA, WIN32_FIND_DATA, *LPWIN32_FIND_DATA;

HANDLE FindFirstFile(LPCSTR pattern, LPWIN32_FIND_DATA data);
BOOL FindNextFile(HANDLE find, LPWIN32_FIND_DATA data);
BOOL FindClose(HANDLE find);
DWORD GetFileAttributes(LPCSTR path);
typedef enum _GET_FILEEX_INFO_LEVELS {
  GetFileExInfoStandard,
  GetFileExMaxInfoLevel
} GET_FILEEX_INFO_LEVELS;
typedef struct _WIN32_FILE_ATTRIBUTE_DATA {
  DWORD dwFileAttributes;
  FILETIME ftCreationTime;
  FILETIME ftLastAccessTime;
  FILETIME ftLastWriteTime;
  DWORD nFileSizeHigh;
  DWORD nFileSizeLow;
} WIN32_FILE_ATTRIBUTE_DATA, *LPWIN32_FILE_ATTRIBUTE_DATA;
BOOL GetFileAttributesEx(LPCSTR path, GET_FILEEX_INFO_LEVELS level, void *result);
BOOL SetFileAttributes(LPCSTR path, DWORD attributes);
BOOL CopyFile(LPCSTR source, LPCSTR destination, BOOL failIfExists);
BOOL MoveFile(LPCSTR source, LPCSTR destination);
BOOL MoveFileEx(LPCSTR source, LPCSTR destination, DWORD flags);
BOOL DeleteFile(LPCSTR path);
BOOL CreateDirectory(LPCSTR path, void *security);
BOOL RemoveDirectory(LPCSTR path);
/* Fills buffer with the mount points ("/\0/MNT/CD\0\0"). Returns the
   length without the final NUL, or the size needed when buffer is too small. */
DWORD GetLogicalDriveStrings(DWORD size, LPSTR buffer);
UINT GetDriveType(LPCSTR root);
BOOL GetVolumeInformation(LPCSTR root, LPSTR volumeName, DWORD volumeSize,
                          DWORD *serial, DWORD *maxComponent, DWORD *flags,
                          LPSTR fileSystemName, DWORD fileSystemSize);
BOOL FileTimeToLocalFileTime(const FILETIME *fileTime, LPFILETIME localTime);
BOOL LocalFileTimeToFileTime(const FILETIME *localTime, LPFILETIME fileTime);
BOOL FileTimeToSystemTime(const FILETIME *fileTime, LPSYSTEMTIME systemTime);
BOOL SystemTimeToFileTime(const SYSTEMTIME *systemTime, LPFILETIME fileTime);
LONG CompareFileTime(const FILETIME *first, const FILETIME *second);
BOOL DosDateTimeToFileTime(WORD date, WORD time, LPFILETIME fileTime);
BOOL FileTimeToDosDateTime(const FILETIME *fileTime, WORD *date, WORD *time);

/* File handles. CreateFile takes file paths and device paths such as
   "/Device/Serial0". Share modes are ignored and FILE_FLAG_OVERLAPPED is
   rejected: all I/O is synchronous. ReadFile returns TRUE with 0 bytes at the
   end of a file. The FAT driver accepts sequential writes to new or emptied
   files only, so a write after SetFilePointer can fail. */
typedef struct _SECURITY_ATTRIBUTES {
  DWORD nLength;
  LPVOID lpSecurityDescriptor;
  BOOL bInheritHandle;
} SECURITY_ATTRIBUTES, *LPSECURITY_ATTRIBUTES;
typedef struct _OVERLAPPED {
  uintptr_t Internal;
  uintptr_t InternalHigh;
  DWORD Offset;
  DWORD OffsetHigh;
  HANDLE hEvent;
} OVERLAPPED, *LPOVERLAPPED;
#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 0x00000001
#define FILE_SHARE_WRITE 0x00000002
#define FILE_SHARE_DELETE 0x00000004
#define CREATE_NEW 1
#define CREATE_ALWAYS 2
#define OPEN_EXISTING 3
#define OPEN_ALWAYS 4
#define TRUNCATE_EXISTING 5
#define FILE_FLAG_OVERLAPPED 0x40000000u
#define FILE_BEGIN 0
#define FILE_CURRENT 1
#define FILE_END 2
#define INVALID_SET_FILE_POINTER ((DWORD)-1)
#define INVALID_FILE_SIZE ((DWORD)-1)
HANDLE CreateFile(LPCSTR path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
                  DWORD disposition, DWORD flags, HANDLE templateFile);
BOOL ReadFile(HANDLE file, LPVOID buffer, DWORD size, LPDWORD read, LPOVERLAPPED overlapped);
BOOL WriteFile(HANDLE file, LPCVOID buffer, DWORD size, LPDWORD written, LPOVERLAPPED overlapped);
DWORD SetFilePointer(HANDLE file, LONG distance, LONG *distanceHigh, DWORD method);
BOOL SetEndOfFile(HANDLE file);
DWORD GetFileSize(HANDLE file, LPDWORD sizeHigh);
BOOL FlushFileBuffers(HANDLE file);

/* Current directory. It lives in the SDK, per process; relative paths and
   "." / ".." components resolve against it. */
DWORD GetCurrentDirectory(DWORD size, LPSTR buffer);
BOOL SetCurrentDirectory(LPCSTR path);
DWORD GetFullPathName(LPCSTR path, DWORD size, LPSTR buffer, LPSTR *filePart);

/* Strings. TCHAR is char, so these are the A forms. */
int lstrlen(LPCSTR text);
LPSTR lstrcpy(LPSTR destination, LPCSTR source);
LPSTR lstrcpyn(LPSTR destination, LPCSTR source, int length);
LPSTR lstrcat(LPSTR destination, LPCSTR source);
int lstrcmp(LPCSTR a, LPCSTR b);
int lstrcmpi(LPCSTR a, LPCSTR b);
int wsprintf(LPSTR buffer, LPCSTR format, ...);
int wvsprintf(LPSTR buffer, LPCSTR format, __builtin_va_list args);
LPSTR CharUpper(LPSTR text);
LPSTR CharLower(LPSTR text);
DWORD CharUpperBuff(LPSTR text, DWORD length);
DWORD CharLowerBuff(LPSTR text, DWORD length);
LPSTR CharNext(LPCSTR text);
LPSTR CharPrev(LPCSTR start, LPCSTR current);
BOOL IsCharAlpha(char c);
BOOL IsCharAlphaNumeric(char c);
BOOL IsCharUpper(char c);
BOOL IsCharLower(char c);

/* Memory. Moveable blocks never move: the handle is the address, and
   Lock returns it unchanged. */
#define LMEM_FIXED 0x0000
#define LMEM_MOVEABLE 0x0002
#define LMEM_ZEROINIT 0x0040
#define LPTR (LMEM_FIXED | LMEM_ZEROINIT)
#define LHND (LMEM_MOVEABLE | LMEM_ZEROINIT)
#define GMEM_FIXED 0x0000
#define GMEM_MOVEABLE 0x0002
#define GMEM_ZEROINIT 0x0040
#define GMEM_DDESHARE 0x2000
#define GMEM_SHARE 0x2000
#define GPTR (GMEM_FIXED | GMEM_ZEROINIT)
#define GHND (GMEM_MOVEABLE | GMEM_ZEROINIT)
#define HEAP_ZERO_MEMORY 0x00000008
HLOCAL LocalAlloc(UINT flags, SIZE_T size);
HLOCAL LocalReAlloc(HLOCAL memory, SIZE_T size, UINT flags);
HLOCAL LocalFree(HLOCAL memory);
LPVOID LocalLock(HLOCAL memory);
BOOL LocalUnlock(HLOCAL memory);
SIZE_T LocalSize(HLOCAL memory);
HLOCAL LocalHandle(LPCVOID memory);
HGLOBAL GlobalAlloc(UINT flags, SIZE_T size);
HGLOBAL GlobalReAlloc(HGLOBAL memory, SIZE_T size, UINT flags);
HGLOBAL GlobalFree(HGLOBAL memory);
LPVOID GlobalLock(HGLOBAL memory);
BOOL GlobalUnlock(HGLOBAL memory);
SIZE_T GlobalSize(HGLOBAL memory);
HGLOBAL GlobalHandle(LPCVOID memory);
HANDLE GetProcessHeap(void);
LPVOID HeapAlloc(HANDLE heap, DWORD flags, SIZE_T size);
LPVOID HeapReAlloc(HANDLE heap, DWORD flags, LPVOID memory, SIZE_T size);
BOOL HeapFree(HANDLE heap, DWORD flags, LPVOID memory);
SIZE_T HeapSize(HANDLE heap, DWORD flags, LPCVOID memory);
#define MoveMemory(destination, source, length) memmove((destination), (source), (length))
#define CopyMemory(destination, source, length) memcpy((destination), (source), (length))
#define FillMemory(destination, length, fill) memset((destination), (fill), (length))
#define ZeroMemory(destination, length) memset((destination), 0, (length))

/* Modules. HINSTANCE and HMODULE are the address a module is loaded at; the
   SDK itself is part of the program, not a module. GetProcAddress finds
   exported symbols by name; ordinals do not exist. LoadLibrary loads an UnDOS
   shared library (.so), which has constructors and destructors, not DllMain. */
typedef HINSTANCE HMODULE;
typedef intptr_t(WINAPI *FARPROC)(void);
HMODULE GetModuleHandle(LPCSTR name); /* NULL: the program */
DWORD GetModuleFileName(HMODULE module, LPSTR path, DWORD size);
FARPROC GetProcAddress(HMODULE module, LPCSTR name);
HMODULE LoadLibrary(LPCSTR name);
BOOL FreeLibrary(HMODULE module);

/* Processes and the system. GetCurrentProcess is a constant that only
   TerminateProcess accepts. TerminateProcess runs no exit code, and buffered
   output is lost. */
DWORD GetCurrentProcessId(void);
HANDLE GetCurrentProcess(void);
BOOL TerminateProcess(HANDLE process, UINT code);
#define PROCESSOR_ARCHITECTURE_INTEL 0
#define PROCESSOR_INTEL_386 386
#define PROCESSOR_INTEL_486 486
#define PROCESSOR_INTEL_PENTIUM 586
typedef struct _SYSTEM_INFO {
  __extension__ union {
    DWORD dwOemId;
    __extension__ struct {
      WORD wProcessorArchitecture;
      WORD wReserved;
    };
  };
  DWORD dwPageSize;
  LPVOID lpMinimumApplicationAddress;
  LPVOID lpMaximumApplicationAddress;
  DWORD dwActiveProcessorMask;
  DWORD dwNumberOfProcessors;
  DWORD dwProcessorType;
  DWORD dwAllocationGranularity;
  WORD wProcessorLevel;
  WORD wProcessorRevision;
} SYSTEM_INFO, *LPSYSTEM_INFO;
void GetSystemInfo(LPSYSTEM_INFO info);

/* Threads and synchronisation. Thread, event and named mutex handles are kernel
   handles; unnamed mutexes and semaphores are SDK objects, private to the
   process. Other programs can open a named mutex, and it is released with
   WAIT_ABANDONED when its owner thread exits; an unnamed one is not.
   WaitForMultipleObjects polls about every 10 ms while nothing is signalled.
   GetLastError is per process, not per thread. */
#define INFINITE 0xFFFFFFFFu
#define WAIT_OBJECT_0 0x00000000u
#define WAIT_ABANDONED 0x00000080u
#define WAIT_ABANDONED_0 WAIT_ABANDONED
#define WAIT_TIMEOUT 0x00000102u
#define WAIT_FAILED 0xFFFFFFFFu
#define STILL_ACTIVE 0x00000103u
#define CREATE_SUSPENDED 0x00000004u
#define MAXIMUM_WAIT_OBJECTS 64
typedef DWORD(WINAPI *LPTHREAD_START_ROUTINE)(LPVOID parameter);
typedef struct _CRITICAL_SECTION {
  LONG LockCount;
  LONG RecursionCount;
  DWORD OwningThread;
  HANDLE LockSemaphore;
} CRITICAL_SECTION, *LPCRITICAL_SECTION, *PCRITICAL_SECTION;
HANDLE CreateThread(LPSECURITY_ATTRIBUTES attributes, SIZE_T stackSize,
                    LPTHREAD_START_ROUTINE routine, LPVOID parameter,
                    DWORD flags, LPDWORD threadId);
void ExitThread(DWORD code) __attribute__((noreturn));
BOOL GetExitCodeThread(HANDLE thread, LPDWORD code);
/* A constant that means the calling thread in whichever thread uses it.
   GetExitCodeThread, the priority calls and the waits accept it; closing it
   has no effect. */
HANDLE GetCurrentThread(void);
#define THREAD_PRIORITY_IDLE (-15)
#define THREAD_PRIORITY_LOWEST (-2)
#define THREAD_PRIORITY_BELOW_NORMAL (-1)
#define THREAD_PRIORITY_NORMAL 0
#define THREAD_PRIORITY_ABOVE_NORMAL 1
#define THREAD_PRIORITY_HIGHEST 2
#define THREAD_PRIORITY_TIME_CRITICAL 15
#define THREAD_PRIORITY_ERROR_RETURN 0x7FFFFFFF
/* A ready thread runs before every lower one in the system. One that has been
   kept waiting for about 500 ms still gets a turn. Other values fail. */
BOOL SetThreadPriority(HANDLE thread, int priority);
int GetThreadPriority(HANDLE thread);
DWORD GetCurrentThreadId(void);
DWORD WaitForSingleObject(HANDLE handle, DWORD milliseconds);
DWORD WaitForMultipleObjects(DWORD count, const HANDLE *handles, BOOL waitAll, DWORD milliseconds);
HANDLE CreateMutex(LPSECURITY_ATTRIBUTES attributes, BOOL initialOwner, LPCSTR name);
#define SYNCHRONIZE 0x00100000u
#define MUTEX_MODIFY_STATE 0x0001u
#define MUTEX_ALL_ACCESS 0x001F0001u
/* The access is not limited by `access`, and `inherit` has no effect. */
HANDLE OpenMutex(DWORD access, BOOL inherit, LPCSTR name);
BOOL ReleaseMutex(HANDLE mutex);
HANDLE CreateSemaphore(LPSECURITY_ATTRIBUTES attributes, LONG initialCount, LONG maximumCount, LPCSTR name);
BOOL ReleaseSemaphore(HANDLE semaphore, LONG count, LONG *previousCount);
/* Sleep(0) gives the CPU to another ready thread, of any priority, and returns
   at once when there is none. */
void Sleep(DWORD milliseconds);
HANDLE CreateEvent(LPSECURITY_ATTRIBUTES attributes, BOOL manualReset,
                   BOOL initialState, LPCSTR name);
BOOL SetEvent(HANDLE event);
BOOL ResetEvent(HANDLE event);
BOOL CloseHandle(HANDLE handle);
void InitializeCriticalSection(LPCRITICAL_SECTION section);
void DeleteCriticalSection(LPCRITICAL_SECTION section);
void EnterCriticalSection(LPCRITICAL_SECTION section);
BOOL TryEnterCriticalSection(LPCRITICAL_SECTION section);
void LeaveCriticalSection(LPCRITICAL_SECTION section);
/* Implemented in the SDK; 386-safe (no CMPXCHG/XADD). */
LONG UndosInterlockedAdd(LONG volatile *target, LONG delta);
LONG UndosInterlockedExchange(LONG volatile *target, LONG value);
LONG UndosInterlockedCompareExchange(LONG volatile *target, LONG value, LONG comparand);
static inline LONG InterlockedIncrement(LONG volatile *value) { return UndosInterlockedAdd(value, 1); }
static inline LONG InterlockedDecrement(LONG volatile *value) { return UndosInterlockedAdd(value, -1); }
static inline LONG InterlockedExchange(LONG volatile *target, LONG value) {
  return UndosInterlockedExchange(target, value);
}
static inline LONG InterlockedCompareExchange(LONG volatile *target, LONG value, LONG comparand) {
  return UndosInterlockedCompareExchange(target, value, comparand);
}

/* value * numerator / denominator, rounded; -1 on overflow or division by 0. */
int MulDiv(int value, int numerator, int denominator);

/* Serial ports: handles from CreateFile("/Device/Serial0", ...). Timeouts
   and line settings belong to the device and outlive the handle. SetCommState
   fails for what the driver cannot do: 1.5 stop bits, mark and space parity,
   DSR/DTR handshaking, one-way flow control and other XON/XOFF characters.
   XonLim, XoffLim, fErrorChar, fNull and fAbortOnError are ignored. */
#define NOPARITY 0
#define ODDPARITY 1
#define EVENPARITY 2
#define MARKPARITY 3
#define SPACEPARITY 4
#define ONESTOPBIT 0
#define ONE5STOPBITS 1
#define TWOSTOPBITS 2
#define DTR_CONTROL_DISABLE 0
#define DTR_CONTROL_ENABLE 1
#define DTR_CONTROL_HANDSHAKE 2
#define RTS_CONTROL_DISABLE 0
#define RTS_CONTROL_ENABLE 1
#define RTS_CONTROL_HANDSHAKE 2
#define RTS_CONTROL_TOGGLE 3
#define SETXOFF 1
#define SETXON 2
#define SETRTS 3
#define CLRRTS 4
#define SETDTR 5
#define CLRDTR 6
#define SETBREAK 8
#define CLRBREAK 9
#define MS_CTS_ON 0x0010u
#define MS_DSR_ON 0x0020u
#define MS_RING_ON 0x0040u
#define MS_RLSD_ON 0x0080u
#define PURGE_TXABORT 0x0001
#define PURGE_RXABORT 0x0002
#define PURGE_TXCLEAR 0x0004
#define PURGE_RXCLEAR 0x0008
#define CE_RXOVER 0x0001
#define CE_OVERRUN 0x0002
#define CE_RXPARITY 0x0004
#define CE_FRAME 0x0008
#define CE_BREAK 0x0010
#define MAXDWORD 0xFFFFFFFFu
typedef struct _DCB {
  DWORD DCBlength;
  DWORD BaudRate;
  DWORD fBinary : 1;
  DWORD fParity : 1;
  DWORD fOutxCtsFlow : 1;
  DWORD fOutxDsrFlow : 1;
  DWORD fDtrControl : 2;
  DWORD fDsrSensitivity : 1;
  DWORD fTXContinueOnXoff : 1;
  DWORD fOutX : 1;
  DWORD fInX : 1;
  DWORD fErrorChar : 1;
  DWORD fNull : 1;
  DWORD fRtsControl : 2;
  DWORD fAbortOnError : 1;
  DWORD fDummy2 : 17;
  WORD wReserved;
  WORD XonLim;
  WORD XoffLim;
  BYTE ByteSize;
  BYTE Parity;
  BYTE StopBits;
  char XonChar;
  char XoffChar;
  char ErrorChar;
  char EofChar;
  char EvtChar;
  WORD wReserved1;
} DCB, *LPDCB;
typedef struct _COMMTIMEOUTS {
  DWORD ReadIntervalTimeout;
  DWORD ReadTotalTimeoutMultiplier;
  DWORD ReadTotalTimeoutConstant;
  DWORD WriteTotalTimeoutMultiplier;
  DWORD WriteTotalTimeoutConstant;
} COMMTIMEOUTS, *LPCOMMTIMEOUTS;
typedef struct _COMSTAT {
  DWORD fCtsHold : 1;
  DWORD fDsrHold : 1;
  DWORD fRlsdHold : 1;
  DWORD fXoffHold : 1;
  DWORD fXoffSent : 1;
  DWORD fEof : 1;
  DWORD fTxim : 1;
  DWORD fReserved : 25;
  DWORD cbInQue;
  DWORD cbOutQue;
} COMSTAT, *LPCOMSTAT;
BOOL GetCommState(HANDLE file, LPDCB dcb);
BOOL SetCommState(HANDLE file, LPDCB dcb);
BOOL GetCommTimeouts(HANDLE file, LPCOMMTIMEOUTS timeouts);
BOOL SetCommTimeouts(HANDLE file, LPCOMMTIMEOUTS timeouts);
/* SETXON and SETXOFF are not supported. */
BOOL EscapeCommFunction(HANDLE file, DWORD function);
BOOL SetCommBreak(HANDLE file);
BOOL ClearCommBreak(HANDLE file);
BOOL GetCommModemStatus(HANDLE file, LPDWORD status);
/* A write in progress ends early on PURGE_TXCLEAR or PURGE_TXABORT. A blocked
   ReadFile is not ended by PURGE_RXABORT; use read timeouts. */
BOOL PurgeComm(HANDLE file, DWORD flags);
BOOL ClearCommError(HANDLE file, LPDWORD errors, LPCOMSTAT status);
/* The queue sizes are fixed; the sizes here are only a recommendation. */
BOOL SetupComm(HANDLE file, DWORD inputQueue, DWORD outputQueue);

/* Shell */
#define SE_ERR_FNF 2
#define SE_ERR_PNF 3
#define SE_ERR_ACCESSDENIED 5
#define SE_ERR_OOM 8
#define SE_ERR_NOASSOC 31
HINSTANCE ShellExecute(HWND window, LPCSTR operation, LPCSTR file,
                       LPCSTR parameters, LPCSTR directory, int show);
HINSTANCE FindExecutable(LPCSTR file, LPCSTR directory, LPSTR result);

/* UnDOS extension: in-memory association table used by ShellExecute and
   FindExecutable in place of the registry/WIN.INI [Extensions] section.
   extension is given without the dot ("TXT"); NULL program removes it. */
BOOL UndosSetAssociation(LPCSTR extension, LPCSTR program);

#ifdef __cplusplus
}
#endif

#endif
