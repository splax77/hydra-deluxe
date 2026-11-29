# Fetches the capstone disassembler's source for ch_facts and checks it
# against its pinned SHA-256, then builds it as a static library with only
# x86 support. CMakeLists.txt runs it with `cmake -P` as a build step of
# ch_facts only, so an ordinary build never downloads it. It refuses a
# download, or an archive already on disk, whose hash is not the pinned one.
#
# Inputs, each given with -D: CAPSTONE_URL, CAPSTONE_SHA256 (the pin),
# CAPSTONE_ARCHIVE (where the archive is kept), CAPSTONE_DIR (where the
# library is installed) and CAPSTONE_STAMP (written last, once everything
# checked out and built).

cmake_minimum_required(VERSION 3.21)

foreach(var CAPSTONE_URL CAPSTONE_SHA256 CAPSTONE_ARCHIVE CAPSTONE_DIR CAPSTONE_STAMP)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "fetch_capstone.cmake: ${var} is not set")
    endif()
endforeach()

string(TOLOWER "${CAPSTONE_SHA256}" pinned)
# CMake's regular expressions have no counted repetition, so the length is
# checked on its own.
string(LENGTH "${pinned}" pinned_length)
if(NOT pinned MATCHES "^[0-9a-f]+$" OR NOT pinned_length EQUAL 64)
    message(FATAL_ERROR
        "The capstone source has no pinned SHA-256 yet (the pin reads "
        "\"${CAPSTONE_SHA256}\"). Set CAPSTONE_SHA256 in CMakeLists.txt to the "
        "SHA-256 of ${CAPSTONE_URL}, read from a source you trust.")
endif()

if(EXISTS "${CAPSTONE_ARCHIVE}")
    file(SHA256 "${CAPSTONE_ARCHIVE}" have)
    if(NOT have STREQUAL pinned)
        message(FATAL_ERROR
            "${CAPSTONE_ARCHIVE} has SHA-256 ${have}, not the pinned ${pinned}. "
            "Delete it to download it again.")
    endif()
else()
    get_filename_component(archive_dir "${CAPSTONE_ARCHIVE}" DIRECTORY)
    file(MAKE_DIRECTORY "${archive_dir}")
    file(DOWNLOAD "${CAPSTONE_URL}" "${CAPSTONE_ARCHIVE}.part" STATUS status TLS_VERIFY ON)
    list(GET status 0 code)
    list(GET status 1 text)
    if(NOT code EQUAL 0)
        file(REMOVE "${CAPSTONE_ARCHIVE}.part")
        message(FATAL_ERROR "Downloading ${CAPSTONE_URL} failed: ${text}")
    endif()
    file(SHA256 "${CAPSTONE_ARCHIVE}.part" have)
    if(NOT have STREQUAL pinned)
        file(REMOVE "${CAPSTONE_ARCHIVE}.part")
        message(FATAL_ERROR
            "${CAPSTONE_URL} has SHA-256 ${have}, not the pinned ${pinned}; refused.")
    endif()
    file(RENAME "${CAPSTONE_ARCHIVE}.part" "${CAPSTONE_ARCHIVE}")
endif()

set(src_root "${CAPSTONE_DIR}/src")
file(REMOVE_RECURSE "${src_root}")
file(MAKE_DIRECTORY "${src_root}")
file(ARCHIVE_EXTRACT INPUT "${CAPSTONE_ARCHIVE}" DESTINATION "${src_root}")
# The archive holds one top folder, capstone-<version>.
file(GLOB tops LIST_DIRECTORIES true "${src_root}/*")
list(LENGTH tops top_count)
if(NOT top_count EQUAL 1)
    message(FATAL_ERROR "${CAPSTONE_ARCHIVE} does not hold one top folder (found ${top_count})")
endif()
list(GET tops 0 top)

# The option names are the ones capstone's own CMakeLists.txt defines.
# Hydra's CMakeLists.txt sets no CMAKE_MSVC_RUNTIME_LIBRARY, so its targets
# keep CMake's default, the DLL C runtime (/MD in Release); hydra_platform's
# objects refuse a link with any other (the frida_probe lines say the same).
# capstone is built in Release below, so it gets the same runtime, and
# BUILD_STATIC_RUNTIME=OFF stops capstone from switching to the static one.
# The install folders are named, so the paths CMakeLists.txt links match what
# capstone's install step writes.
execute_process(
    COMMAND "${CMAKE_COMMAND}" -S "${top}" -B "${CAPSTONE_DIR}/build"
            -DCMAKE_INSTALL_PREFIX=${CAPSTONE_DIR}/install
            -DCMAKE_INSTALL_LIBDIR=lib
            -DCMAKE_INSTALL_INCLUDEDIR=include
            -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreadedDLL
            -DBUILD_SHARED_LIBS=OFF
            -DBUILD_STATIC_LIBS=ON
            -DBUILD_STATIC_RUNTIME=OFF
            -DCAPSTONE_BUILD_TESTS=OFF
            -DCAPSTONE_BUILD_CSTOOL=OFF
            -DCAPSTONE_BUILD_CSTEST=OFF
            -DCAPSTONE_INSTALL=ON
            -DCAPSTONE_ARCHITECTURE_DEFAULT=OFF
            -DCAPSTONE_X86_SUPPORT=ON
    RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Configuring capstone failed (exit ${result})")
endif()
execute_process(
    COMMAND "${CMAKE_COMMAND}" --build "${CAPSTONE_DIR}/build" --config Release --target install
    RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Building capstone failed (exit ${result})")
endif()
if(NOT EXISTS "${CAPSTONE_DIR}/install/include/capstone/capstone.h"
   OR NOT EXISTS "${CAPSTONE_DIR}/install/lib/capstone.lib")
    message(FATAL_ERROR
        "The capstone build left no install/include/capstone/capstone.h or "
        "install/lib/capstone.lib under ${CAPSTONE_DIR}")
endif()

file(WRITE "${CAPSTONE_STAMP}" "${pinned}\n")
