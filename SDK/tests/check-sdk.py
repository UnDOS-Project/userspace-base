#!/usr/bin/env python3
"""Build installed examples after relocating the SDK, then inspect their ABI."""

import argparse
from contextlib import contextmanager
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile


@contextmanager
def validation_root(path):
    if path is not None:
        root = path.resolve()
        root.mkdir(parents=True, exist_ok=False)
        yield root
        return
    with tempfile.TemporaryDirectory(prefix="undos-sdk-") as directory:
        yield Path(directory)


def run(*args, **kwargs):
    return subprocess.run(args, check=True, **kwargs)


def inspect(path, expected_type, expected_notes=1):
    data = path.read_bytes()
    if data[:7] != b"\x7fELF\x01\x01\x01":
        raise RuntimeError(f"{path}: not little-endian ELF32")
    kind, machine = struct.unpack_from("<HH", data, 16)
    if (kind, machine) != (expected_type, 3):
        raise RuntimeError(f"{path}: wrong ELF type or architecture")
    phoff = struct.unpack_from("<I", data, 28)[0]
    phsize, phcount = struct.unpack_from("<HH", data, 42)
    segments = [
        struct.unpack_from("<8I", data, phoff + i * phsize)
        for i in range(phcount)
    ]
    if any(p[0] in (3, 7) for p in segments):
        raise RuntimeError(f"{path}: unexpected PT_INTERP or PT_TLS")
    if expected_type == 2 and min(p[2] for p in segments if p[0] == 1) < 0x10000:
        raise RuntimeError(f"{path}: application maps below 64 KiB")
    matches = 0
    for segment in segments:
        if segment[0] != 4:
            continue
        offset, limit = segment[1], segment[1] + segment[4]
        while offset < limit:
            namesz, descsz, note_type = struct.unpack_from("<3I", data, offset)
            offset += 12
            name = data[offset:offset + namesz]
            offset += (namesz + 3) & ~3
            descriptor = data[offset:offset + descsz]
            offset += (descsz + 3) & ~3
            if name == b"UnDOS\0":
                if note_type != 1 or descriptor != struct.pack("<2I", 1, 0):
                    raise RuntimeError(f"{path}: incompatible ABI note")
                matches += 1
    if matches != expected_notes:
        raise RuntimeError(f"{path}: expected {expected_notes} ABI notes")
    print(f"ABI verified: {path.name}")


def check_float_abi_cmake(sdk, root):
    source = root / "float abi cmake source"
    source.mkdir()
    (source / "CMakeLists.txt").write_text(
        "cmake_minimum_required(VERSION 3.27)\n"
        "project(FloatAbiProbe LANGUAGES C CXX)\n"
        "find_package(UnDOS CONFIG REQUIRED)\n"
        "add_library(softshared SHARED shared.cpp)\n"
        "target_link_libraries(softshared PRIVATE UnDOS::Shared)\n"
        "add_executable(softapp main.cpp)\n"
        "target_link_libraries(softapp PRIVATE softshared UnDOS::Application)\n")
    (source / "shared.cpp").write_text(
        "static_assert(sizeof(long double) == 12);\n"
        'extern "C" __attribute__((noinline)) double shared_fp(double a, float b) {\n'
        "    return (a + static_cast<double>(b)) * a;\n"
        "}\n"
        'extern "C" __attribute__((noinline)) long double shared_long_fp(long double a, long double b) {\n'
        "    return (a + b) / b;\n"
        "}\n")
    (source / "main.cpp").write_text(
        'extern "C" double shared_fp(double, float);\n'
        'extern "C" long double shared_long_fp(long double, long double);\n'
        "int main() {\n"
        "    volatile double a = 1.25;\n"
        "    volatile float b = 2.5f;\n"
        "    volatile double value = shared_fp(a, b) + a / b + "
        "static_cast<double>(shared_long_fp(a, b));\n"
        "    return static_cast<int>(value) == 0;\n"
        "}\n")
    build = root / "float abi cmake build"
    toolchain = sdk / "share/cmake/UnDOS/UnDOS-toolchain.cmake"
    environment = dict(os.environ, CMAKE_TOOLCHAIN_FILE=str(toolchain))
    run("cmake", "-S", str(source), "-B", str(build),
        "-DCMAKE_BUILD_TYPE=Debug", env=environment)
    result = run("cmake", "--build", str(build), "--parallel", "2", "--verbose",
                 env=environment, capture_output=True, text=True)
    if "-msoft-float" in result.stdout or "-mlong-double-64" in result.stdout:
        raise RuntimeError("CMake build unexpectedly applied floating-point ABI flags")
    inspect(build / "softapp.elf", 2)
    inspect(build / "softshared.so", 3)


def check_drivers(sdk, root, output):
    cc = str(sdk / "bin/i686-undos-gcc")
    cxx = str(sdk / "bin/i686-undos-g++")
    work = root / "driver build"
    work.mkdir()
    source = sdk / "share/undos/examples"
    run(cc, str(source / "hello/main.c"), "-o", str(work / "hello.elf"))
    inspect(work / "hello.elf", 2)
    run(cc, str(source / "terminal/main.c"), "-o", str(work / "ttytest.elf"))
    inspect(work / "ttytest.elf", 2)

    # Non-linking modes must not introduce entry objects, libraries or notes.
    hello = str(source / "hello/main.c")
    run(cc, "-E", hello, "-o", str(work / "hello.i"))
    run(cc, "-S", hello, "-o", str(work / "hello.s"))
    run(cc, "-M", hello, "-MF", str(work / "hello.d"))
    run(cc, "-c", hello, "-o", str(work / "hello.o"))
    undefined = run("i686-elf-nm", "-u", str(work / "hello.o"),
                    capture_output=True, text=True).stdout
    if "crt_start" in undefined or "_start" in undefined:
        raise RuntimeError("Compile-only driver mode injected startup code")
    run(cc, "-r", str(work / "hello.o"), "-o", str(work / "partial.o"))
    run(cc, str(work / "partial.o"), "-o", str(work / "partial.elf"))
    inspect(work / "partial.elf", 2)
    run(cc, "-fsyntax-only", hello)

    # The default drivers retain the i386 long double ABI and add neither flag.
    abi_c = work / "float-abi.c"
    abi_c.write_text('_Static_assert(sizeof(long double) == 12, "long double ABI");\n')
    run(cc, "-c", str(abi_c), "-o", str(work / "float-abi.o"))
    for driver in (cc, cxx):
        for args in (("-c", hello), (hello,)):
            trace = run(driver, "-###", *args, capture_output=True, text=True).stderr
            if "-msoft-float" in trace or "-mlong-double-64" in trace:
                raise RuntimeError(f"{driver} unexpectedly applied floating-point ABI flags")

    # Archive order and user quoting survive response-file expansion.
    (work / "value.c").write_text("int archived_value(void) { return 73; }\n")
    (work / "main.c").write_text(
        "int archived_value(void);\nint main(void) { return archived_value() != 73; }\n")
    run(cc, "-c", str(work / "value.c"), "-o", str(work / "value.o"))
    run("i686-elf-ar", "rcs", str(work / "libvalue.a"), str(work / "value.o"))
    response = work / "arguments.rsp"
    response.write_text(
        f'"{work / "main.c"}" "{work / "libvalue.a"}" -o "{work / "archive.elf"}"\n')
    run(cc, f"@{response}")
    inspect(work / "archive.elf", 2)

    # Explicit low-level modes omit the normal startup/default archives.
    run(cc, "-nostdlib", str(work / "hello.o"), "-Wl,-e,0",
        "-Wl,--unresolved-symbols=ignore-all", "-o", str(work / "raw.elf"))
    sections = run("i686-elf-readelf", "-S", str(work / "raw.elf"),
                   capture_output=True, text=True).stdout
    if ".note.undos" in sections:
        raise RuntimeError("-nostdlib unexpectedly injected an ABI note")
    for option, has_start, has_libraries in (
        ("-nostartfiles", False, True),
        ("-nodefaultlibs", True, False),
        ("-nostdlib", False, False),
    ):
        trace = run(cc, "-###", option, hello,
                    capture_output=True, text=True).stderr
        if (("undos-abi-note.o" in trace) != has_start or
                ("-lundoscrt" in trace) != has_libraries or
                ("-lundossoftfloat" in trace) != has_libraries):
            raise RuntimeError(f"{option} did not suppress the expected defaults")
    run(cc, "--undos-raw", "-dumpmachine")
    raw_trace = run(cc, "--undos-raw", "-###", "-c", hello,
                    capture_output=True, text=True).stderr
    if "-msoft-float" in raw_trace or "-mlong-double-64" in raw_trace:
        raise RuntimeError("--undos-raw unexpectedly applied portable ABI flags")
    failed = subprocess.run([cc, "-c", str(work / "missing.c")], capture_output=True)
    original = subprocess.run(["i686-elf-gcc", "-c", str(work / "missing.c")],
                              capture_output=True)
    if failed.returncode == 0 or failed.returncode != original.returncode:
        raise RuntimeError("Compiler failure was not propagated")
    (work / "hosted.cpp").write_text("#include <vector>\n")
    hosted = subprocess.run([cxx, "-E", str(work / "hosted.cpp")], capture_output=True)
    if hosted.returncode == 0:
        raise RuntimeError("Driver exposed hosted C++ standard-library headers")

    # Shared construction, C wrappers and cleanup use the same installed SDK.
    probe = source / "probe"
    run(cxx, "-O2", "-g", "-shared", str(probe / "library.cpp"),
        "-o", str(work / "sdkmsg.so"))
    run(cc, "-O2", "-g", "-c", str(probe / "query.c"), "-o", str(work / "query.o"))
    run(cc, "-O0", "-g", "-c", str(probe / "libc.c"), "-o", str(work / "libc.o"))
    run(cxx, "-O2", "-g", "-c", str(probe / "main.cpp"), "-o", str(work / "main.o"))
    run(cxx, str(work / "main.o"), str(work / "query.o"), str(work / "libc.o"),
        str(work / "sdkmsg.so"), "-lundos_font_resource", "-lundosgui", "-o", str(work / "sdkcheck.elf"))
    inspect(work / "sdkcheck.elf", 2)
    inspect(work / "sdkmsg.so", 3)
    dynamic = run("i686-elf-readelf", "-d", str(work / "sdkcheck.elf"),
                  capture_output=True, text=True).stdout
    if "Shared library: [sdkmsg.so]" not in dynamic:
        raise RuntimeError("Driver did not provide a basename-only shared-library SONAME")
    if output:
        output.mkdir(parents=True, exist_ok=True)
        for name in ("sdkcheck.elf", "sdkmsg.so", "ttytest.elf"):
            shutil.copy2(work / name, output / name)
        (output / "libcin.txt").write_text("input 73\n")
    check_float_abi_cmake(sdk, root)


def check_gui_headers_and_symbols(sdk, root):
    cc = str(sdk / "bin/i686-undos-gcc")
    cxx = str(sdk / "bin/i686-undos-g++")
    probes = {
        "windows-only.c": "#include <windows.h>\nint main(void) { WNDCLASS c = {0}; return (int)c.style; }\n",
        "extensions-only.c": "#include <undosgui/extensions.h>\nint main(void) { UNDOS_TEXT_EXTENT e = {0}; UNDOS_WINDOW_CREATION_RECOVERY r = {0}; return (int)(e.generation + r.setupStatus); }\n",
        "combined.c": "#include <windows.h>\n#include <undosgui/extensions.h>\nint main(void) { UNDOS_WINDOW_CREATION_RECOVERY r = {0}; (void)UndosGetWindowCreationRecovery(&r); return RGB(1, 2, 3) == 0; }\n",
        "native-first.cpp": "#include <userspace.h>\n#include <windows.h>\n#include <undosgui/extensions.h>\nint main() { WNDCLASS c{}; return static_cast<int>(c.style); }\n",
        "public-first.cpp": "#include <windows.h>\n#include <undosgui/extensions.h>\n#include <userspace.h>\nint main() { WNDCLASS c{}; return static_cast<int>(c.style); }\n",
    }
    for filename, source in probes.items():
        path = root / filename
        path.write_text(source)
        if filename.endswith(".c"):
            run(cc, "-std=c11", "-pedantic-errors", "-Werror",
                "-fsyntax-only", str(path))
        else:
            run(cxx, "-std=c++20", "-pedantic-errors", "-Werror",
                "-fsyntax-only", str(path))

    public = (sdk / "sysroot/usr/include/windows.h").read_text()
    extensions = (sdk / "sysroot/usr/include/undosgui/extensions.h").read_text()
    legacy_header = sdk / "sysroot/usr/include/undosgui/gui.hpp"
    if legacy_header.exists():
        raise RuntimeError(f"Legacy GUI header remains installed: {legacy_header}")
    if "undos/syscalls" in public or "undos/syscalls" in extensions:
        raise RuntimeError("Public GUI headers depend on generated syscall headers")
    archive = sdk / "sysroot/usr/lib/libundosgui.a"
    members = run("i686-elf-ar", "t", str(archive),
                  capture_output=True, text=True).stdout.splitlines()
    if any("gui.cpp" in member for member in members):
        raise RuntimeError(f"Legacy GUI object remains in archive: {members}")
    symbols = run("i686-elf-nm", "-g", "--defined-only", str(archive),
                  capture_output=True, text=True).stdout
    defined = {line.split()[-1] for line in symbols.splitlines() if line.split()}
    required = {
        "RegisterClass", "CreateWindowEx", "CreateWindow", "DestroyWindow",
        "ShowWindow", "MoveWindow", "InvalidateRect", "GetClientRect",
        "GetWindowRect", "GetWindowLongPtr", "SetWindowLongPtr",
        "GetWindowLong", "SetWindowLong", "SetWindowText", "AppendMenu",
        "CreateMenu", "CreatePopupMenu", "DestroyMenu", "SetMenu", "GetMenu",
        "CheckMenuItem", "EnableMenuItem", "GetMenuState", "GetSubMenu",
        "GetMenuItemID", "GetMenuItemCount", "CreateAcceleratorTable",
        "DestroyAcceleratorTable", "LoadAccelerators", "TranslateAccelerator",
        "GetKeyState", "GetAsyncKeyState", "SendMessage",
        "TextOut", "ExtTextOut", "DrawText", "GetTextExtentPoint32",
        "GetTextMetrics", "CreatePen", "CreateSolidBrush", "MoveToEx",
        "LineTo", "FillRect", "PatBlt", "SelectObject", "DeleteObject",
        "GetStockObject", "CreateCompatibleDC", "DeleteDC",
        "CreateCompatibleBitmap", "CreateBitmap", "SetDIBits", "BitBlt",
        "GetObject", "FindResource", "LoadResource", "LockResource",
        "SizeofResource", "LoadBitmap", "LoadString",
        "UndosRegisterResources", "GetParent", "GetWindow", "IsWindow",
        "IsChild", "EnableWindow", "IsWindowEnabled", "SetFocus", "GetFocus",
        "GetWindowText", "GetWindowTextLength", "GetDlgCtrlID", "GetSysColor",
        "GetSysColorBrush", "DrawFocusRect", "SetScrollPos", "GetScrollPos",
        "SetScrollRange", "GetScrollRange", "SetScrollInfo", "GetScrollInfo",
        "DialogBoxIndirectParam", "DialogBoxParam",
        "CreateDialogIndirectParam", "CreateDialogParam", "EndDialog",
        "DefDlgProc", "IsDialogMessage", "GetDlgItem", "GetDlgItemText",
        "SetDlgItemText", "GetDlgItemInt", "SetDlgItemInt",
        "SendDlgItemMessage", "CheckDlgButton", "IsDlgButtonChecked",
        "CheckRadioButton", "GetNextDlgTabItem", "GetNextDlgGroupItem",
        "GetDialogBaseUnits", "MapDialogRect", "RemoveMenu", "DeleteMenu",
        "DrawMenuBar", "SetTimer", "KillTimer", "GetTickCount",
        "GetDoubleClickTime", "SetCapture", "ReleaseCapture", "GetCapture",
        "DragDetect", "LoadCursor", "CreateCursor", "DestroyCursor",
        "SetCursor", "GetCursor", "ShowCursor",
        "SetCursorPos", "GetCursorPos", "ClipCursor", "GetClipCursor",
        "GetSystemMetrics", "DefFrameProc", "DefMDIChildProc",
        "TranslateMDISysAccel", "CreateMDIWindow", "FindFirstFile",
        "FindNextFile", "FindClose", "GetFileAttributes", "SetFileAttributes",
        "CopyFile", "MoveFile", "MoveFileEx", "DeleteFile", "CreateDirectory",
        "RemoveDirectory", "GetDriveType", "GetLogicalDriveStrings",
        "GetFileAttributesEx", "DosDateTimeToFileTime", "FileTimeToDosDateTime",
        "GetVolumeInformation", "FileTimeToLocalFileTime",
        "LocalFileTimeToFileTime", "FileTimeToSystemTime",
        "SystemTimeToFileTime", "CompareFileTime", "ShellExecute",
        "FindExecutable", "UndosSetAssociation",
        "GetCurrentDirectory", "SetCurrentDirectory", "GetFullPathName",
        "lstrlen", "lstrcpy", "lstrcpyn", "lstrcat", "lstrcmp", "lstrcmpi",
        "wsprintf", "wvsprintf", "CharUpper", "CharLower", "CharUpperBuff",
        "CharLowerBuff", "CharNext", "CharPrev", "IsCharAlpha",
        "IsCharAlphaNumeric", "IsCharUpper", "IsCharLower",
        "LocalAlloc", "LocalReAlloc", "LocalFree", "LocalLock", "LocalUnlock",
        "LocalSize", "LocalHandle", "GlobalAlloc", "GlobalReAlloc",
        "GlobalFree", "GlobalLock", "GlobalUnlock", "GlobalSize",
        "GlobalHandle", "GetProcessHeap", "HeapAlloc", "HeapReAlloc",
        "HeapFree", "HeapSize",
        "CopyRect", "SetRectEmpty", "IsRectEmpty", "EqualRect", "PtInRect",
        "IntersectRect", "UnionRect", "FrameRect", "ClientToScreen",
        "ScreenToClient", "MapWindowPoints", "SetWindowPos", "UpdateWindow",
        "IsIconic", "GetDC", "ReleaseDC", "MessageBox", "MessageBeep",
        "CreateThread", "ExitThread", "GetExitCodeThread", "GetCurrentThreadId",
        "GetCurrentThread", "SetThreadPriority", "GetThreadPriority",
        "WaitForSingleObject", "Sleep", "CreateEvent", "SetEvent", "ResetEvent",
        "CloseHandle", "InitializeCriticalSection", "DeleteCriticalSection",
        "EnterCriticalSection", "TryEnterCriticalSection", "LeaveCriticalSection",
        "GetMessage", "PeekMessage", "WaitMessage", "PostMessage", "PostQuitMessage",
        "DispatchMessage", "DefWindowProc", "TranslateMessage", "BeginPaint",
        "EndPaint", "SetTextColor", "SetBkColor", "SetBkMode", "GetLastError",
        "SetLastError", "UndosGetLastStatus",
        "UndosGetWindowCreationRecovery", "UndosGetUiCleanupRecovery",
        "UndosShowWindow", "UndosSetFocus", "UndosInitUi",
        "UndosRefreshUi", "UndosCloseUi", "UndosAttachUiContext",
        "UndosGetDisplaySize", "UndosFitTextPrefix", "UndosFitTextTail",
        "UndosGetButtonHeight", "UndosDrawButton", "UndosDrawClassicIcon",
        "UndosRunDialog",
        "UndosPaletteColor", "UndosAcquireFont", "UndosGetFontDescriptor",
        "UndosCreateFontIndirect", "UndosCloneFont",
        "UndosCloseFont", "UndosSelectFont", "UndosGetFontMetrics",
        "UndosMeasureText", "UndosDrawText", "UndosFillRectangle",
        "UndosMoveTo", "UndosLineTo",
    }
    missing = required - defined
    if missing:
        raise RuntimeError(f"Missing unsuffixed GUI symbols: {sorted(missing)}")
    demangled = run("i686-elf-nm", "-C", "-g", "--defined-only", str(archive),
                    capture_output=True, text=True).stdout
    if "gui::" in demangled:
        raise RuntimeError("Legacy gui:: symbols remain in the GUI archive")
    forbidden = {f"{name}A" for name in required if f"{name}A" in defined}
    if forbidden:
        raise RuntimeError(f"Unexpected A-suffixed GUI exports: {sorted(forbidden)}")

    c_helper = root / "c-only-helper.c"
    c_helper.write_text(
        "#include <undosgui/extensions.h>\n"
        "int main(void) {\n"
        "  UNDOS_UI_CLEANUP_RECOVERY recovery = {0};\n"
        "  return UndosGetUiCleanupRecovery(&recovery) ? 0 : 0;\n"
        "}\n")
    run(cc, "-std=c11", "-pedantic-errors", "-Werror", str(c_helper),
        "-lundosgui", "-o", str(root / "c-only-helper.elf"))
    inspect(root / "c-only-helper.elf", 2)


def check_ipc_header_and_symbols(sdk, root):
    cc = str(sdk / "bin/i686-undos-gcc")
    probe = root / "ipc-probe.c"
    probe.write_text(
        "#include <undoscrt/ipc.h>\n"
        "#include <windows.h>\n"
        "_Static_assert(sizeof(((UndosPortMessage *)0)->payload) == UNDOS_PORT_PAYLOAD_SIZE, \"IPC payload size\");\n"
        "int ipc_linkage_probe(HANDLE handle, const char *name, const void *payload, uint32_t payloadSize, UndosPortMessage *message, HANDLE *out, void **base, uint32_t *mappedSize) {\n"
        "  int status = UndosCreateEvent(0, 0, out);\n"
        "  status |= UndosSetEvent(handle);\n"
        "  status |= UndosResetEvent(handle);\n"
        "  status |= UndosWaitForObject(handle, 0);\n"
        "  status |= UndosCreateSection(name, payloadSize, UNDOS_HANDLE_READ | UNDOS_HANDLE_WRITE | UNDOS_HANDLE_DUPLICATE, out);\n"
        "  status |= UndosOpenSection(name, UNDOS_HANDLE_READ, out);\n"
        "  status |= UndosMapSection(handle, UNDOS_READ_WRITE, base, mappedSize);\n"
        "  status |= UndosUnmapSection(*base);\n"
        "  status |= UndosCreatePort(name, out);\n"
        "  status |= UndosConnectPort(name, payload, payloadSize, 0, out, message);\n"
        "  status |= UndosAcceptPortConnection(handle, 0, message, out);\n"
        "  status |= UndosRejectPortConnection(handle, 0, 0, payload, payloadSize);\n"
        "  status |= UndosSendPortMessage(handle, message);\n"
        "  status |= UndosReceivePortMessage(handle, 0, message);\n"
        "  status |= UndosCallPort(handle, message, 0, message);\n"
        "  status |= UndosReplyPort(handle, 0, message);\n"
        "  return status;\n"
        "}\n"
        "int main(void) { return 0; }\n")
    binary = root / "ipc-probe.elf"
    run(cc, "-std=gnu23", "-Werror", str(probe), "-lundoscrt", "-o", str(binary))
    inspect(binary, 2)

    archive = sdk / "sysroot/usr/lib/libundoscrt.a"
    symbols = run("i686-elf-nm", "-g", "--defined-only", str(archive),
                  capture_output=True, text=True).stdout
    defined = {line.split()[-1] for line in symbols.splitlines() if line.split()}
    required = {
        "UndosCreateEvent", "UndosSetEvent", "UndosResetEvent", "UndosWaitForObject",
        "UndosCreateSection", "UndosOpenSection", "UndosMapSection", "UndosUnmapSection",
        "UndosCreatePort", "UndosConnectPort", "UndosAcceptPortConnection",
        "UndosRejectPortConnection", "UndosSendPortMessage", "UndosReceivePortMessage",
        "UndosCallPort", "UndosReplyPort",
    }
    missing = required - defined
    if missing:
        raise RuntimeError(f"Missing CRT IPC symbols: {sorted(missing)}")


def check_audio_library(sdk, root, environment):
    source = root / "audio consumer"
    source.mkdir()
    (source / "CMakeLists.txt").write_text(
        "cmake_minimum_required(VERSION 3.27)\n"
        "project(AudioConsumer LANGUAGES C)\n"
        "find_package(UnDOS CONFIG REQUIRED)\n"
        "add_executable(audioprobe main.c)\n"
        "target_compile_options(audioprobe PRIVATE -std=c11 -pedantic-errors -Werror)\n"
        "target_link_libraries(audioprobe PRIVATE UnDOS::Audio)\n")
    (source / "main.c").write_text(
        "#include <undosaudio/audio.h>\n"
        "#include <undosaudio/ring.h>\n"
        "_Static_assert(sizeof(AudioRingHeader) <= AUDIO_RING_DATA_OFFSET, \"ring header\");\n"
        "int main(int argc, char **argv) {\n"
        "  (void)argv;\n"
        "  if (argc < 100) return (int)AudioRingCapacityFor(4, 1024) == 4096 ? 0 : 1;\n"
        "  uintptr_t connection = 0;\n"
        "  AudioFormat format = {2, 16, 44100};\n"
        "  UndosAudioSession session;\n"
        "  uint32_t written = 0;\n"
        "  int status = UndosAudioConnect(&connection, &format);\n"
        "  status |= UndosAudioCreateSession(connection, &format, 4096, &session);\n"
        "  status |= UndosAudioWrite(&session, &format, 0, 0, &written);\n"
        "  status |= (int)UndosAudioQueuedBytes(&session);\n"
        "  status |= UndosAudioStart(&session);\n"
        "  status |= UndosAudioSetVolume(&session, 65535);\n"
        "  status |= UndosAudioStop(&session);\n"
        "  status |= UndosAudioCloseSession(&session);\n"
        "  status |= UndosAudioDisconnect(connection);\n"
        "  return status;\n"
        "}\n")
    build = root / "audio consumer build"
    run("cmake", "-S", str(source), "-B", str(build), "-DCMAKE_BUILD_TYPE=Debug", env=environment)
    run("cmake", "--build", str(build), "--parallel", "2", env=environment)
    inspect(build / "audioprobe.elf", 2)

    archive = sdk / "sysroot/usr/lib/libundosaudio.a"
    symbols = run("i686-elf-nm", "-g", "--defined-only", str(archive),
                  capture_output=True, text=True).stdout
    defined = {line.split()[-1] for line in symbols.splitlines() if line.split()}
    required = {
        "UndosAudioConnect", "UndosAudioDisconnect", "UndosAudioCreateSession",
        "UndosAudioWrite", "UndosAudioQueuedBytes", "UndosAudioStart", "UndosAudioStop",
        "UndosAudioSetVolume", "UndosAudioCloseSession",
    }
    missing = required - defined
    if missing:
        raise RuntimeError(f"Missing UnDOS::Audio symbols: {sorted(missing)}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sdk", type=Path, default=Path(__file__).resolve().parents[2])
    parser.add_argument("--output", type=Path, help="Copy the runtime probe ELF files here")
    parser.add_argument("--progman-source", type=Path,
                        help="Also build a copy of the standalone Program Manager source with the relocated SDK")
    parser.add_argument("--application-source", type=Path, action="append", default=[],
                        help="Build a copied standalone SDK application directory; may be repeated")
    parser.add_argument("--work-root", type=Path,
                        help="Use a new caller-selected directory instead of a temporary directory")
    args = parser.parse_args()
    sdk = args.sdk.resolve()
    with validation_root(args.work_root) as root:
        relocated = root / "relocated sdk"
        shutil.copytree(sdk, relocated)
        if (relocated / "sysroot/usr/include/kernel").exists():
            raise RuntimeError("SDK must not install kernel-private headers")
        toolchain = relocated / "share/cmake/UnDOS/UnDOS-toolchain.cmake"
        environment = dict(os.environ, CMAKE_TOOLCHAIN_FILE=str(toolchain))
        check_gui_headers_and_symbols(relocated, root)
        check_ipc_header_and_symbols(relocated, root)
        check_audio_library(relocated, root, environment)
        for example in ("hello", "shared", "gui", "menu", "bitmap", "dialog", "mdi", "files", "probe", "terminal"):
            source = relocated / "share/undos/examples" / example
            build = root / f"{example} build"
            run("cmake", "-S", str(source), "-B", str(build),
                "-DCMAKE_BUILD_TYPE=Debug", env=environment)
            run("cmake", "--build", str(build), "--parallel", "2", env=environment)
            executable = "sdkcheck" if example == "probe" else example
            inspect(build / f"{executable}.elf", 2)
            if example == "probe":
                inspect(build / "sdkmsg.so", 3)
                if args.output:
                    args.output.mkdir(parents=True, exist_ok=True)
                    for name in ("sdkcheck.elf", "sdkmsg.so"):
                        shutil.copy2(build / name, args.output / name)
            if example == "shared":
                inspect(build / "message.so", 3)
                dynamic = run("i686-elf-readelf", "-d", str(build / "shared.elf"),
                              capture_output=True, text=True).stdout
                if "Shared library: [message.so]" not in dynamic:
                    raise RuntimeError("Expected basename-only message.so dependency")
                symbols = run("i686-elf-readelf", "--dyn-syms", "--wide",
                              str(build / "shared.elf"), capture_output=True, text=True).stdout
                for symbol in ("__cxa_atexit", "__cxa_finalize"):
                    if symbol not in symbols:
                        raise RuntimeError(f"Missing exported runtime symbol {symbol}")
        applications = args.application_source + ([args.progman_source] if args.progman_source else [])
        for index, application in enumerate(applications):
            source = root / f"application {index} source"
            shutil.copytree(application, source)
            build = root / f"application {index} build"
            run("cmake", "-S", str(source), "-B", str(build),
                "-DCMAKE_BUILD_TYPE=Debug", env=environment)
            run("cmake", "--build", str(build), "--parallel", "2", env=environment)
            binaries = sorted(build.glob("*.elf")) + sorted(build.glob("*.so"))
            if not binaries:
                raise RuntimeError(f"{application}: no SDK application binaries produced")
            for binary in binaries:
                inspect(binary, 3 if binary.suffix == ".so" else 2,
                        expected_notes=0 if binary.name == "abimiss.elf" else 1)
            if args.output:
                args.output.mkdir(parents=True, exist_ok=True)
                for binary in binaries:
                    shutil.copy2(binary, args.output / binary.name)
        check_drivers(relocated, root, args.output)
    print("Installed SDK relocation, C/C++ examples, shared library and ABI checks passed")


if __name__ == "__main__":
    main()
