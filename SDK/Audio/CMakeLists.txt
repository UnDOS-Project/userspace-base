add_library(undosaudio STATIC audio.c)
target_include_directories(undosaudio
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../CRT/libc/include)
target_link_libraries(undosaudio PUBLIC undoscrt KernelUserlandShared)
set_target_properties(undosaudio PROPERTIES
    POSITION_INDEPENDENT_CODE OFF
    C_STANDARD 11
    C_STANDARD_REQUIRED ON)
# The generated syscall headers that audio.c uses need C23, as in CRT/src/ipc.c.
set_source_files_properties(audio.c PROPERTIES COMPILE_OPTIONS "-std=gnu23")
target_compile_options(undosaudio PRIVATE
    -ffreestanding -nostdlib -fno-pic -fno-pie -m32 -march=i386 -Os)
