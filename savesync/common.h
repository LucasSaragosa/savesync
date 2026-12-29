/**
 * @file `common.h`
 * @author Lucas Saragosa
 * @date 2026-12-6
 * @brief Common file header
 */

#ifndef _COMMON_H
#define _COMMON_H

#include <cstdint>
#include <cstdlib>
#include <thread>
#include <atomic>
#include <memory>
#include <vector>
#include <thread>
#include <istream>
#include <stack>
#include <queue>
#include <stdexcept>
#include <filesystem>

#include <libsem/semaphore.hpp>

// ============================================================================
// SETTINGS

// time to wait for device connection to complete
#define SAVESYNC_MAX_MOBILEDEVICE_WAIT 3.0

// kB chunk size for file writes
#define SAVESYNC_FILE_FLUSH_UNIT_KB 128

// timeout for an individual* job wait
#define SAVESYNC_JOB_WAIT_TIMEOUT 5

#define SAVESYNC_CONFIG_FILE "savesync.json"

// ============================================================================
// HELPERS

// any std used use this instead for compat
#ifndef _STD
#define _STD ::std::
#endif

// label for optional parameter
#define _OPTIONAL

// flag helpers
#define FLAG_GET(_Fset, _Fval) ((_Fset & _Fval) != 0)
#define FLAG_SET(_Fset, _Fval) _Fset |= _Fval
#define FLAG_REM(_Fset, _Fval) _Fset &= ~_Fval

#define _TO_STRING(x) #x
#define _TO_STRING_WRAPPER(x) _TO_STRING(x)

// ============================================================================
// PLATFORM DEFINES

#ifdef SAVESYNC_APPLE

#include <dlfcn.h>

inline void* LoadMobileDeviceLib()
{
    return dlopen("/System/Library/PrivateFrameworks/MobileDevice.framework/MobileDevice", RTLD_LAZY);
}

inline void FreeMobileDeviceLib(void* pLib)
{
    dlclose(pLib);
}

inline void* GetLibProc(void* pLib, const char* name)
{
    return dlsym(pLib, name);
}

inline _STD string GetConfigDir()
{
    const char* const home = _STD getenv("HOME");
    return home ? (_STD filesystem::path(home) / "Library" / "Application Support" / "savesync" / "").string() : _STD string{};
}

#elif defined(SAVESYNC_UNIX)

inline _STD string GetConfigDir()
{
    const char* home = _STD getenv("XDG_CONFIG_HOME");
    if(!home || !*home)
    {
        return (_STD filesystem::path(home) / "savesync" / "").string();
    }
    return (_STD filesystem::path(home) / ".config" / "savesync" / "").string();
}

#elif defined(SAVESYNC_WIN)

#ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
#endif

#include <Windows.h>
#include <shlwapi.h>
#pragma comment(lib, "shlwapi.lib")

inline bool StringMaskSpec(const _STD string& mask, const _STD string& filename)
{
    return PathMatchSpecA(filename.c_str(), mask.c_str()) == TRUE;
}

inline _STD string GetConfigDir()
{
    const char* const home = _STD getenv("APPDATA");
    return home ? (_STD filesystem::path(home) / "savesync" / "").string() : _STD string{};
}

#endif

#if defined(SAVESYNC_UNIX) || defined(SAVESYNC_APPLE)

#include <fnmatch.h>

inline bool StringMaskSpec(const _STD string& mask, const _STD string& filename)
{
    return fnmatch(mask.c_str(), filename.c_str(), 0) == 0;
}

#endif

// ============================================================================
// 3RD SETTINGS

// I hate exceptions, must Nlohmann can be frustrating to catch each time. Just throw instead
#ifdef __FILE_NAME__
#define JSON_ASSERT(x) do { if(!(x)) throw _STD runtime_error{__FILE_NAME__ ":" _TO_STRING_WRAPPER(__LINE__)}; } while(false)
#else
#define JSON_ASSERT(x) do { if(!(x)) throw _STD runtime_error{__FILE__ ":" _TO_STRING_WRAPPER(__LINE__)}; } while(false)
#endif

#endif // !_COMMON_H
