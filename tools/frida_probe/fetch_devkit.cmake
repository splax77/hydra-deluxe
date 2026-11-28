# Fetches the frida-core devkit for frida_probe and checks it against its
# pinned SHA-256. CMakeLists.txt runs it with `cmake -P` as a build step of
# frida_probe only, so an ordinary build never downloads it. It refuses a
# download, or an archive already on disk, whose hash is not the pinned one.
#
# Inputs, each given with -D: FRIDA_DEVKIT_URL, FRIDA_DEVKIT_SHA256 (the pin),
# FRIDA_DEVKIT_ARCHIVE (where the archive is kept), FRIDA_DEVKIT_DIR (where
# frida-core.h and frida-core.lib end up) and FRIDA_DEVKIT_STAMP (written last,
# once everything checked out).

cmake_minimum_required(VERSION 3.21)

foreach(var FRIDA_DEVKIT_URL FRIDA_DEVKIT_SHA256 FRIDA_DEVKIT_ARCHIVE FRIDA_DEVKIT_DIR
            FRIDA_DEVKIT_STAMP)
    if(NOT DEFINED ${var} OR "${${var}}" STREQUAL "")
        message(FATAL_ERROR "fetch_devkit.cmake: ${var} is not set")
    endif()
endforeach()

string(TOLOWER "${FRIDA_DEVKIT_SHA256}" pinned)
# CMake's regular expressions have no counted repetition, so the length is
# checked on its own.
string(LENGTH "${pinned}" pinned_length)
if(NOT pinned MATCHES "^[0-9a-f]+$" OR NOT pinned_length EQUAL 64)
    message(FATAL_ERROR
        "The frida-core devkit has no pinned SHA-256 yet (the pin reads "
        "\"${FRIDA_DEVKIT_SHA256}\"). Set FRIDA_DEVKIT_SHA256 in CMakeLists.txt "
        "to the hash Frida publishes for ${FRIDA_DEVKIT_URL}; nothing is downloaded "
        "until it is set.")
endif()

# An archive already on disk is checked, never trusted.
if(EXISTS "${FRIDA_DEVKIT_ARCHIVE}")
    file(SHA256 "${FRIDA_DEVKIT_ARCHIVE}" have)
    if(NOT have STREQUAL pinned)
        message(FATAL_ERROR
            "Refusing ${FRIDA_DEVKIT_ARCHIVE}: its SHA-256 is ${have}, but the pin is "
            "${pinned}. Delete the file to download it again, or fix the pin.")
    endif()
else()
    # Download to a side name, so a cut-off or refused download never sits
    # where the next run would take it for the archive.
    set(part "${FRIDA_DEVKIT_ARCHIVE}.part")
    file(REMOVE "${part}")
    message(STATUS "Downloading ${FRIDA_DEVKIT_URL}")
    file(DOWNLOAD "${FRIDA_DEVKIT_URL}" "${part}" STATUS status TLS_VERIFY ON)
    list(GET status 0 code)
    if(NOT code EQUAL 0)
        list(GET status 1 text)
        file(REMOVE "${part}")
        message(FATAL_ERROR "Downloading ${FRIDA_DEVKIT_URL} failed: ${text}")
    endif()
    file(SHA256 "${part}" have)
    if(NOT have STREQUAL pinned)
        file(REMOVE "${part}")
        message(FATAL_ERROR
            "Refusing the download from ${FRIDA_DEVKIT_URL}: its SHA-256 is ${have}, "
            "but the pin is ${pinned}. The download was deleted.")
    endif()
    file(RENAME "${part}" "${FRIDA_DEVKIT_ARCHIVE}")
endif()

# Unpack into a fresh folder, then take the one header and the one library
# from wherever the archive keeps them.
set(unpacked "${FRIDA_DEVKIT_DIR}/unpacked")
file(REMOVE_RECURSE "${unpacked}")
file(ARCHIVE_EXTRACT INPUT "${FRIDA_DEVKIT_ARCHIVE}" DESTINATION "${unpacked}")
foreach(name frida-core.h frida-core.lib)
    file(GLOB_RECURSE hits LIST_DIRECTORIES false "${unpacked}/*${name}")
    list(FILTER hits INCLUDE REGEX "/${name}$")
    list(LENGTH hits count)
    if(NOT count EQUAL 1)
        file(GLOB_RECURSE everything LIST_DIRECTORIES false RELATIVE "${unpacked}" "${unpacked}/*")
        message(FATAL_ERROR
            "Expected one ${name} in the devkit, found ${count}. The archive holds: "
            "${everything}")
    endif()
    file(COPY_FILE "${hits}" "${FRIDA_DEVKIT_DIR}/${name}" ONLY_IF_DIFFERENT)
endforeach()

file(WRITE "${FRIDA_DEVKIT_STAMP}" "${pinned}\n")
