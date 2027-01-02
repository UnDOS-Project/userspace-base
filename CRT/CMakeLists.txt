cmake_minimum_required(VERSION 3.27)

if (NOT TARGET KernelUserlandShared)
    set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
    include(../cmake/Dependencies.cmake)
    if (NOT CMAKE_TOOLCHAIN_FILE)
        set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_SOURCE_DIR}/../SDK/UnDOS-toolchain.cmake"
                CACHE FILEPATH "SDK cross-toolchain")
    endif ()
    project(UnDOSCRT VERSION 0.0.1 LANGUAGES C CXX ASM)
    include(../cmake/Project.cmake)
    add_subdirectory("${UNDOS_ABI_SOURCE_DIR}" ABI)
endif()

add_library(undoscrt STATIC
    start.S
    heap.c
    process.cpp
    stdio.c
    string.c
    power.c
    src/ipc.c
    libc/backend.c
    libc/ctype.c
    libc/math.c
    libc/stdlib.c
    libc/string.c
    libc/strings.c
    libc/stdio.c
    libc/format.c
    libc/filesystem.c
    libc/unistd.c
    libc/scan.c
    libc/time.c
    libc/thread.c
    libc/setjmp.S
    libc/cxx.cpp
)

target_include_directories(undoscrt PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_include_directories(undoscrt PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/libc/include)

add_library(undossoftfloat STATIC softfloat.c)
set_target_properties(undossoftfloat PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_options(undossoftfloat PRIVATE
    -ffreestanding
    -nostdlib
    -m32
    -march=i386
)

target_link_libraries(undoscrt PUBLIC KernelUserlandShared undossoftfloat)

set_target_properties(undoscrt PROPERTIES POSITION_INDEPENDENT_CODE OFF)
set_target_properties(undoscrt PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
# Generated syscall declarations use C23 enums/constexpr and GNU inline assembly.
set_source_files_properties(libc/backend.c stdio.c power.c src/ipc.c libc/unistd.c PROPERTIES COMPILE_OPTIONS "-std=gnu23")

target_compile_options(undoscrt PRIVATE
    -ffreestanding
    -nostdlib
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions;-fno-rtti>
    -fno-pic
    -fno-pie
    -m32
    -march=i386
)
