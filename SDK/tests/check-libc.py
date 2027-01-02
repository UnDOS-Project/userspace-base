#!/usr/bin/env python3
"""Exercise the actual freestanding libc against controlled streams and memory."""

import argparse
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default="cc")
    parser.add_argument("--cxx", default="c++")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[3]
    crt = root / "userspace-base/CRT"
    # Do not interpose the host process's own libc or its startup allocator.
    symbols = """
        malloc calloc realloc free abs labs llabs atoi atol strtol strtoul getenv system abort
        memcpy memmove memset memcmp strlen strcmp strncmp strcpy strncpy strcat strchr strrchr
        memchr strncat strstr strspn strcspn strpbrk strtok strerror strdup strcasecmp strncasecmp
        stdin stdout stderr fopen fclose fflush setvbuf setbuf feof ferror clearerr
        fgetc getc getchar ungetc fgets fputc putc putchar fputs puts fread fwrite fseek ftell
        printf fprintf vprintf vfprintf snprintf vsnprintf perror
        sprintf vsprintf sscanf vsscanf rewind flockfile funlockfile
        isalnum isalpha iscntrl isdigit isgraph islower isprint ispunct isspace isupper isxdigit
        tolower toupper strcoll strxfrm div ldiv rand srand qsort bsearch
        time clock difftime gmtime localtime mktime asctime ctime strftime
        stat mkdir remove rename opendir readdir closedir
        exit _Exit atexit __cxa_atexit __cxa_finalize __dso_handle environ
    """.split()
    flags = ["-fno-builtin", "-Wall", "-Wextra", "-Werror", "-pedantic-errors",
             f"-I{crt / 'include'}",
             f"-I{root / 'undos-abi/include'}",
             *[f"-D{name}=undos_test_{name}" for name in symbols]]
    sources = [crt / "heap.c", crt / "string.c",
               *[crt / "libc" / f"{name}.c" for name in ("stdlib", "string", "strings", "stdio", "format", "scan", "time", "thread", "ctype", "filesystem")],
               root / "userspace-base/SDK/tests/libc-backend.c",
               root / "userspace-base/SDK/tests/libc-threads.c"]
    with tempfile.TemporaryDirectory(prefix="undos-libc-") as directory:
        build = Path(directory)
        # setjmp.h describes the i386 assembly, so the host test uses the host's.
        headers = build / "libc-include"
        shutil.copytree(crt / "libc/include", headers, ignore=shutil.ignore_patterns("setjmp.h"))
        flags.append(f"-I{headers}")
        generated = build / "generated"
        subprocess.run([sys.executable, str(root / "undos-abi/tools/create-syscalls.py"),
                        str(root / "undos-abi/IDL/syscalls.txt"),
                        str(generated / "include/undos/syscalls"), str(generated / "include"),
                        str(generated / "kernel/syscalls")], check=True)
        flags.append(f"-I{generated / 'include'}")
        mock = build / "mock"
        mock.mkdir()
        (mock / "undos").mkdir()
        (mock / "undos/syscalls.h").write_text(
            "#include <undos/syscalls/__enum_SyscallReturnCode.h>\n")
        (mock / "userspace.h").write_text("""
#include <stdint.h>
#include <undos/syscalls/__aliases.h>
uint32_t UD_SYS_ReadV1(HANDLE, uint8_t *, uint32_t *);
uint32_t UD_SYS_WriteV1(HANDLE, const uint8_t *, uint32_t, uint32_t *);
""")
        stdio_test = build / "crt-stdio-test"
        subprocess.run([args.cc, "-std=c11", "-Wall", "-Wextra", "-Werror",
                        f"-I{mock}", f"-I{crt / 'include'}", f"-I{root / 'undos-abi/include'}",
                        f"-I{generated / 'include'}", str(crt / "stdio.c"),
                        str(root / "userspace-base/SDK/tests/crt-stdio-test.c"), "-o", str(stdio_test)], check=True)
        subprocess.run([str(stdio_test)], check=True)
        print("CRT launch-stream and EOF tests passed")
        for optimize in ("-O0", "-O2"):
            process = build / "process.o"
            lifecycle = [
                "-Dmain=undos_test_app_main",
                "-D__preinit_array_start=undos_test_preinit_start",
                "-D__preinit_array_end=undos_test_preinit_end",
                "-D__init_array_start=undos_test_init_start",
                "-D__init_array_end=undos_test_init_end",
                "-D__fini_array_start=undos_test_fini_start",
                "-D__fini_array_end=undos_test_fini_end",
            ]
            subprocess.run([args.cxx, "-std=c++20", optimize, *flags, *lifecycle,
                            "-c", str(crt / "process.cpp"), "-o", str(process)], check=True)
            test = build / "test.o"
            subprocess.run([args.cc, "-std=c11", optimize, *flags, "-c",
                            str(root / "userspace-base/SDK/tests/libc-test.c"), "-o", str(test)], check=True)
            ctype_cpp = build / "ctype-cpp.o"
            subprocess.run([args.cxx, "-std=c++20", optimize, *flags, "-x", "c++",
                            "-c", "-o", str(ctype_cpp), "-"], input="""
#include <ctype.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <stdio.h>
#include <dirent.h>
#include <sys/stat.h>
extern "C" int test_libc_cpp(void) {
    int (*digit)(int) = &isdigit;
    char *copy = strdup("AbC");
    if (!copy) return 0;
    int (*stat_fn)(const char *, struct stat *) = &stat;
    DIR *(*open_dir)(const char *) = &opendir;
    int (*rename_fn)(const char *, const char *) = &rename;
    const int okay = stat_fn && open_dir && rename_fn && digit('5') && isprint(' ') && isspace('\\n') &&
                     tolower('A') == 'a' && toupper('z') == 'Z' &&
                     !strcasecmp(copy, "aBc") && !strncasecmp(copy, "ABd", 2);
    free(copy);
    return okay;
}
""", text=True, check=True)
            objects = []
            for index, source in enumerate(sources):
                obj = build / f"libc-{index}.o"
                subprocess.run([args.cc, "-std=c11", optimize, *flags, "-c",
                                str(source), "-o", str(obj)], check=True)
                objects.append(str(obj))
            executable = build / "libc-test"
            subprocess.run([args.cxx, "-std=c++20", "-fno-exceptions", "-fno-rtti", optimize,
                            *objects, str(test), str(process), str(ctype_cpp),
                            str(root / "userspace-base/SDK/tests/libc-lifecycle.S"), "-o", str(executable)], check=True)
            result = subprocess.run([str(executable)])
            if result.returncode:
                raise RuntimeError(f"{optimize} libc test failed near line {result.returncode} "
                                   "(exit status is line number modulo 256)")
            print(f"Controlled-stream libc tests passed ({optimize})")


if __name__ == "__main__":
    main()
