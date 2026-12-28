include_guard(GLOBAL)
include(FetchContent)
include("${CMAKE_CURRENT_LIST_DIR}/DependenciesLock.cmake")

set(UNDOS_ABI_SOURCE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../undos-abi" CACHE PATH
        "Local ABI checkout; downloaded when this directory is absent")
if (NOT EXISTS "${UNDOS_ABI_SOURCE_DIR}/CMakeLists.txt")
    FetchContent_Declare(undos_abi
            URL "https://github.com/UnDOS-Project/abi/archive/${UNDOS_ABI_REVISION}.tar.gz"
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
            TLS_VERIFY TRUE
            SOURCE_SUBDIR _download_only)
    FetchContent_MakeAvailable(undos_abi)
    set(UNDOS_ABI_SOURCE_DIR "${undos_abi_SOURCE_DIR}")
endif ()
