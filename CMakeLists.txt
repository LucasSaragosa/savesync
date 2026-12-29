cmake_minimum_required(VERSION 3.18)

include(FetchContent)

project(savesync VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)

set(SAVESYNC_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/savesync/savesync.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/savesync/main.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/savesync/devicethread.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/savesync/device_mobiledevice.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/savesync/jira.cpp"
)

set(SAVESYNC_HEADERS 
    "${CMAKE_CURRENT_SOURCE_DIR}/savesync/common.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/savesync/device.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/savesync/savesync.h"
)

set(SAVESYNC_DEFINES "")

add_executable(savesync ${SAVESYNC_HEADERS} ${SAVESYNC_SOURCES})

if(WIN32)

    set(CF_VENDOR_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/CoreFoundation-Win32")
    list(APPEND SAVESYNC_DEFINES SAVESYNC_WIN)

    add_library(CoreFoundation::CoreFoundation SHARED IMPORTED)

    set_target_properties(CoreFoundation::CoreFoundation PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${CF_VENDOR_DIR}/include"
        IMPORTED_IMPLIB               "${CF_VENDOR_DIR}/lib/CoreFoundation.lib"
        IMPORTED_LOCATION             "${CF_VENDOR_DIR}/bin/CoreFoundation.dll"
    )

    target_link_libraries(savesync PRIVATE CoreFoundation::CoreFoundation)

    # copy dll
    add_custom_command(TARGET MyCFApp POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_RUNTIME_DLLS:savesync>
            $<TARGET_FILE_DIR:savesync>
        COMMAND_EXPAND_LISTS
    )

elseif(APPLE)

    find_library(COREFOUNDATION_LIBRARY CoreFoundation REQUIRED)
    target_link_libraries(savesync PRIVATE ${COREFOUNDATION_LIBRARY})
    list(APPEND SAVESYNC_DEFINES SAVESYNC_APPLE)

elseif(UNIX) # other unix types

    set(CF_VENDOR_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor/CoreFoundation-Unix")
    list(APPEND SAVESYNC_DEFINES SAVESYNC_UNIX§)

    add_library(CoreFoundation::CoreFoundation SHARED IMPORTED)

    set_target_properties(CoreFoundation::CoreFoundation PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${CF_VENDOR_DIR}/include"
        IMPORTED_LOCATION             "${CF_VENDOR_DIR}/lib/libCoreFoundation.so"
    )

    target_link_libraries(savesync PRIVATE CoreFoundation::CoreFoundation)

    # so it can find the shared obj
    set_target_properties(savesync PROPERTIES
        BUILD_RPATH "$ORIGIN"
        INSTALL_RPATH "$ORIGIN"
    )

    add_custom_command(TARGET savesync POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CF_VENDOR_DIR}/lib/libCoreFoundation.so"
            "$<TARGET_FILE_DIR:savesync>"
    )

else()

    message(FATAL "Unknown platform")

endif()

# props
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR} 
    FILES ${SAVESYNC_SOURCES}
    ${SAVESYNC_HEADERS}
)
set_property(GLOBAL PROPERTY USE_FOLDERS ON)
set_target_properties(savesync PROPERTIES
    DEBUG_POSTFIX "-dbg"
    PREFIX ""
    IMPORT_PREFIX ""
    ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Bin"
)

target_compile_definitions(savesync PUBLIC ${SAVESYNC_DEFINES})

# libsem

FetchContent_Declare(
    libsem
    GIT_REPOSITORY https://github.com/LucasSaragosa/libsem
    GIT_TAG        origin/main
    GIT_SHALLOW    TRUE
)

# libargs

FetchContent_Declare(
    libargs
    GIT_REPOSITORY https://github.com/LucasSaragosa/libargs
    GIT_TAG        origin/main
    GIT_SHALLOW    TRUE
)

# libcurl

set(BUILD_CURL_EXE OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE) 
set(HTTP_ONLY ON CACHE BOOL "" FORCE)
set(CURL_USE_LIBPSL OFF CACHE BOOL "" FORCE) 
set(CURL_USE_LIBIDN2 OFF CACHE BOOL "" FORCE)
set(USE_NGHTTP2 OFF CACHE BOOL "" FORCE)
set(CURL_USE_SECTRANSP ON CACHE BOOL "" FORCE) 

if(WIN32)
    set(CURL_USE_SCHANNEL ON CACHE BOOL "" FORCE)
elseif(APPLE)
    set(CURL_USE_SECTRANSP ON CACHE BOOL "" FORCE)
else()
    set(CURL_USE_OPENSSL ON CACHE BOOL "" FORCE)
endif()

FetchContent_Declare(
    curl
    GIT_REPOSITORY https://github.com/curl/curl
    GIT_TAG        curl-8_24_0
    GIT_SHALLOW    TRUE
)

# json

FetchContent_Declare(
    json
    GIT_REPOSITORY https://github.com/nlohmann/json
    GIT_TAG        v3.11.3
    GIT_SHALLOW    TRUE
)

# zlib
FetchContent_Declare(
    zlib
    GIT_REPOSITORY https://github.com/madler/zlib.git
    GIT_TAG        v1.3.1
)

set(ZLIB_INCLUDE_DIR "${zlib_SOURCE_DIR}" "${zlib_BINARY_DIR}")
set(ZLIB_LIBRARY zlibstatic)

# remove opt stuff
set(ENABLE_COMMONCRYPTO OFF CACHE BOOL "" FORCE)
set(ENABLE_GNUTLS OFF CACHE BOOL "" FORCE)
set(ENABLE_MBEDTLS OFF CACHE BOOL "" FORCE)
set(ENABLE_OPENSSL OFF CACHE BOOL "" FORCE)
set(ENABLE_WINDOWS_CRYPTO OFF CACHE BOOL "" FORCE)
set(ENABLE_BZIP2 OFF CACHE BOOL "" FORCE)
set(ENABLE_LZMA OFF CACHE BOOL "" FORCE)
set(ENABLE_ZSTD OFF CACHE BOOL "" FORCE)
set(BUILD_TOOLS OFF CACHE BOOL "" FORCE)
set(BUILD_REGRESS OFF CACHE BOOL "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_DOC OFF CACHE BOOL "" FORCE)

# libzip
FetchContent_Declare(
    libzip
    GIT_REPOSITORY https://github.com/nih-at/libzip.git
    GIT_TAG        v1.11.2
)

FetchContent_MakeAvailable(curl json libsem libargs zlib libzip)
target_link_libraries(savesync PRIVATE CURL::libcurl nlohmann_json::nlohmann_json libsem libargs zip)
