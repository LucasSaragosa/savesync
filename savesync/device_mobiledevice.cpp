/**
 * @file `device_mobiledevice.cpp`
 * @author Lucas Saragosa
 * @date 2026-12-6
 * @brief Device using MobileDevice.framework
 */

#include "device.h"

#include <CoreFoundation/CoreFoundation.h>

// ============================================================================
// opaque types and structs

typedef struct am_device *AMDeviceRef;
typedef struct afc_connection *AFCConnectionRef;
typedef struct afc_directory *AFCDirectoryRef;
typedef struct afc_dictionary *AFCDictionaryRef;
typedef uint64_t afc_file_ref;
typedef struct _AMDServiceConnection *AMDServiceConnectionRef;

// from libmobiledevice
enum afc_error_t
{
    AFC_E_SUCCESS               =  0,
    AFC_E_UNKNOWN_ERROR         =  1,
    AFC_E_OP_HEADER_INVALID     =  2,
    AFC_E_NO_RESOURCES          =  3,
    AFC_E_READ_ERROR            =  4,
    AFC_E_WRITE_ERROR           =  5,
    AFC_E_UNKNOWN_PACKET_TYPE   =  6,
    AFC_E_INVALID_ARG           =  7,
    AFC_E_OBJECT_NOT_FOUND      =  8,
    AFC_E_OBJECT_IS_DIR         =  9,
    AFC_E_PERM_DENIED           = 10,
    AFC_E_SERVICE_NOT_CONNECTED = 11,
    AFC_E_OP_TIMEOUT            = 12,
    AFC_E_TOO_MUCH_DATA         = 13,
    AFC_E_END_OF_DATA           = 14,
    AFC_E_OP_NOT_SUPPORTED      = 15,
    AFC_E_OBJECT_EXISTS         = 16,
    AFC_E_OBJECT_BUSY           = 17,
    AFC_E_NO_SPACE_LEFT         = 18,
    AFC_E_OP_WOULD_BLOCK        = 19,
    AFC_E_IO_ERROR              = 20,
    AFC_E_OP_INTERRUPTED        = 21,
    AFC_E_OP_IN_PROGRESS        = 22,
    AFC_E_INTERNAL_ERROR        = 23,
    AFC_E_MUX_ERROR             = 30,
    AFC_E_NO_MEM                = 31,
    AFC_E_NOT_ENOUGH_DATA       = 32,
    AFC_E_DIR_NOT_EMPTY         = 33,
    AFC_E_SSL_ERROR             = 34,
};

 struct AMDeviceNotificationCallbackInfo
{
     
    enum MessageType
    {
        MESSAGE_CONNECTED = 1,
        MESSAGE_DISCONNECTED = 2,
        MESSAGE_UNSUBSCRIBED = 3,
    };
     
    AMDeviceRef Device;
    MessageType Message;
    void *Subscription;
     
};

// ============================================================================
// dynamic library bindings

static struct _FrameworkBindings
{

    int         	 (*AMDeviceNotificationSubscribe)(void (*callback)(AMDeviceNotificationCallbackInfo *, void *), int unused0, int unused1, void *user_info, void **subscription_out) = 0;
    CFStringRef 	 (*AMDeviceCopyDeviceIdentifier)(AMDeviceRef device) = 0;
    int         	 (*AMDeviceGetInterfaceType)(AMDeviceRef device) = 0;
    int         	 (*AMDeviceConnect)(AMDeviceRef device) = 0;
    int         	 (*AMDeviceIsPaired)(AMDeviceRef device) = 0;
    int         	 (*AMDeviceValidatePairing)(AMDeviceRef device) = 0;
    int         	 (*AMDeviceStartSession)(AMDeviceRef device) = 0;
    int         	 (*AMDeviceStopSession)(AMDeviceRef device) = 0;
    int         	 (*AMDeviceDisconnect)(AMDeviceRef device) = 0;
    CFTypeRef        (*AMDeviceCopyValue)(AMDeviceRef device, CFStringRef domain, CFStringRef key);
    int         	 (*AMDeviceStartHouseArrestService)(AMDeviceRef device, CFStringRef bundle, CFDictionaryRef options, AFCConnectionRef *afc_out, int*) = 0;
    int         	 (*AFCDirectoryCreate)(AFCConnectionRef conn, const char *path) = 0;
    int         	 (*AFCDirectoryOpen)(AFCConnectionRef conn, const char *path, AFCDirectoryRef *out) = 0;
    int         	 (*AFCDirectoryRead)(AFCConnectionRef conn, AFCDirectoryRef dir, char **nameout) = 0;
    int         	 (*AFCDirectoryClose)(AFCConnectionRef conn, AFCDirectoryRef dir) = 0;
    int         	 (*AFCConnectionOpen)(int socket, uint32_t io_timeout, AFCConnectionRef *out) = 0;
    afc_error_t    	 (*AFCFileRefOpen)(AFCConnectionRef conn, const char *path, uint64_t mode, afc_file_ref *out) = 0;
    int         	 (*AFCFileRefWrite)(AFCConnectionRef conn, afc_file_ref ref, const void *buf, uint32_t len) = 0;
    int         	 (*AFCFileRefRead)(AFCConnectionRef conn, afc_file_ref ref, void *buf, uint32_t *len) = 0;
    int         	 (*AFCFileRefClose)(AFCConnectionRef conn, afc_file_ref ref) = 0;
    int         	 (*AFCConnectionClose)(AFCConnectionRef conn) = 0;
    int         	 (*AMDeviceSecureStartService)(AMDeviceRef dev, CFStringRef service, CFDictionaryRef opts, AMDServiceConnectionRef *out) = 0;
    int         	 (*AMDServiceConnectionSendMessage)(AMDServiceConnectionRef conn, CFPropertyListRef msg, CFPropertyListFormat fmt) = 0;
    int         	 (*AMDServiceConnectionReceiveMessage)(AMDServiceConnectionRef conn, CFPropertyListRef *out, CFPropertyListFormat *fmtout) = 0;
    int         	 (*AMDServiceConnectionGetSocket)(AMDServiceConnectionRef conn) = 0;
    void*       	 (*AMDServiceConnectionGetSecureIOContext)(AMDServiceConnectionRef conn) = 0;
    void        	 (*AFCConnectionSetSecureContext)(AFCConnectionRef conn, void *secure_ctx) = 0;
    AFCConnectionRef (*AFCConnectionCreate)(CFAllocatorRef allocator, int socket, int close_on_invalidate, void *callback, void *user_info) = 0;
    void             (*AMDServiceConnectionInvalidate)(AMDServiceConnectionRef serviceConnection) = 0;
    afc_error_t      (*AFCFileInfoOpen)(AFCConnectionRef conn, const char *path, AFCDictionaryRef *info) = 0;
    afc_error_t      (*AFCKeyValueRead)(AFCDictionaryRef dict, char **key, char **val) = 0;
    afc_error_t      (*AFCKeyValueClose)(AFCDictionaryRef dict) = 0;
    afc_error_t      (*AFCRemovePath)(AFCConnectionRef conn, const char *path) = 0;
    
    void *Handle = 0; // handle to the dynamic lib
    int Attempts = 0; // how many times we have tried to open the framework
    
} sMobileDeviceFramework;

#define LOAD_SYM(name) do { \
    sMobileDeviceFramework.name = (typeof(_FrameworkBindings::name))GetLibProc(sMobileDeviceFramework.Handle, #name); \
    if (!sMobileDeviceFramework.name) { \
        fprintf(stderr, "Failed to load symbol: %s\n", #name); \
        return 0; \
    } \
} while (0)

static bool AttemptHook()
{
    sMobileDeviceFramework.Attempts++;
    sMobileDeviceFramework.Handle = LoadMobileDeviceLib();
    if (!sMobileDeviceFramework.Handle)
    {
        return false;
    }

    LOAD_SYM(AMDeviceSecureStartService);
    LOAD_SYM(AMDServiceConnectionSendMessage);
    LOAD_SYM(AMDServiceConnectionReceiveMessage);
    LOAD_SYM(AMDServiceConnectionGetSocket);
    LOAD_SYM(AMDServiceConnectionGetSecureIOContext);
    LOAD_SYM(AFCConnectionCreate);
    LOAD_SYM(AFCConnectionSetSecureContext);
    LOAD_SYM(AMDeviceNotificationSubscribe);
    LOAD_SYM(AMDeviceCopyDeviceIdentifier);
    LOAD_SYM(AMDeviceGetInterfaceType);
    LOAD_SYM(AMDeviceConnect);
    LOAD_SYM(AMDeviceCopyValue);
    LOAD_SYM(AMDeviceIsPaired);
    LOAD_SYM(AMDeviceValidatePairing);
    LOAD_SYM(AMDeviceStartSession);
    LOAD_SYM(AMDeviceStopSession);
    LOAD_SYM(AMDeviceDisconnect);
    LOAD_SYM(AMDeviceStartHouseArrestService);
    LOAD_SYM(AFCDirectoryCreate);
    LOAD_SYM(AFCConnectionOpen);
    LOAD_SYM(AFCDirectoryOpen);
    LOAD_SYM(AFCDirectoryRead);
    LOAD_SYM(AFCDirectoryClose);
    LOAD_SYM(AFCFileRefOpen);
    LOAD_SYM(AFCFileRefWrite);
    LOAD_SYM(AFCFileRefRead);
    LOAD_SYM(AFCFileRefClose);
    LOAD_SYM(AFCConnectionClose);
    LOAD_SYM(AMDServiceConnectionInvalidate);
    LOAD_SYM(AFCFileInfoOpen);
    LOAD_SYM(AFCRemovePath);
    LOAD_SYM(AFCKeyValueRead);
    LOAD_SYM(AFCKeyValueClose);
    
    return true;
}

bool SaveSync::LoadMobileDeviceLibrary()
{
    return AttemptHook();
}

// ============================================================================
// functionality

#define RESULT_BUF_SIZE 0x100

struct _ConnectDelegate
{
    Device* pOut;
    _STD string TargetName;
    _STD string TargetBundle;
    bool Success;
    char ResultMessage[RESULT_BUF_SIZE];
};

struct _ListDelegate
{
    _STD vector<_STD string>& Devices;
    char ResultMessage[RESULT_BUF_SIZE];
};

struct _HandleInternal
{
    AMDServiceConnectionRef Connection;
    AFCConnectionRef AFCConnection;
};

static _STD string _GetReleaseString(CFTypeRef cfVal)
{
    
    if (!cfVal) return "";

    _STD string str;
    if (CFGetTypeID(cfVal) == CFStringGetTypeID())
    {
        const auto cfStr = static_cast<CFStringRef>(cfVal);
        
        const char *cStr = CFStringGetCStringPtr(cfStr, kCFStringEncodingUTF8);
        if (cStr)
        {
            str = _STD string(cStr);
        }
        else
        {
            CFIndex length = CFStringGetLength(cfStr);
            CFIndex maxSize = CFStringGetMaximumSizeForEncoding(length, kCFStringEncodingUTF8) + 1;
            
            _STD string result(maxSize, '\0');
            if (CFStringGetCString(cfStr, &result[0], maxSize, kCFStringEncodingUTF8))
            {
                result.resize(_STD strlen(result.c_str()));
                str = result;
            }
        }
    }
    
    CFRelease(cfVal);
    return str;
}

static void _ReplaceStr(std::string& str, const _STD string& from, const _STD string& to) {
    size_t pos = 0;
    while ((pos = str.find(from, pos)) != _STD string::npos)
    {
        str.replace(pos, from.length(), to);
        pos += to.length();
    }
}

static void _ListDevicesCb(AMDeviceNotificationCallbackInfo *info, void *userInfo)
{
    _ListDelegate* delegate = static_cast<_ListDelegate*>(userInfo);
    char* pResultMessage = delegate->ResultMessage;
    if (info->Message == AMDeviceNotificationCallbackInfo::MESSAGE_CONNECTED)
    {
        const auto dev = info->Device;
        
        if (sMobileDeviceFramework.AMDeviceGetInterfaceType(dev) != 1) // != USB
        {
            snprintf(pResultMessage, RESULT_BUF_SIZE, "Device must be connected over USB");
            return;
        }
        
        if (sMobileDeviceFramework.AMDeviceConnect(dev) != 0)
        {
            snprintf(pResultMessage, RESULT_BUF_SIZE, "AMDeviceConnect failed");
            return;
        }
        
        if (!sMobileDeviceFramework.AMDeviceIsPaired(dev) || sMobileDeviceFramework.AMDeviceValidatePairing(dev) != 0)
        {
            snprintf(pResultMessage, RESULT_BUF_SIZE, "Device is not trusted");
            sMobileDeviceFramework.AMDeviceDisconnect(dev);
            return;
        }
        
        if (sMobileDeviceFramework.AMDeviceStartSession(dev) != 0)
        {
            snprintf(pResultMessage, RESULT_BUF_SIZE, "AMDeviceStartSession failed");
            sMobileDeviceFramework.AMDeviceDisconnect(dev);
            return;
        }
        
        _STD string deviceName  = _GetReleaseString(sMobileDeviceFramework.AMDeviceCopyValue(dev, NULL, CFSTR("DeviceName")));
        _ReplaceStr(deviceName, "\u2018", "'");
        _ReplaceStr(deviceName, "\u2019", "'");
        
        delegate->Devices.push_back(_STD move(deviceName));
        
        // finish session
        sMobileDeviceFramework.AMDeviceStopSession(dev);
        sMobileDeviceFramework.AMDeviceDisconnect(dev);
    }
}

static void _ConnectMobileDeviceCb(AMDeviceNotificationCallbackInfo *info, void *userInfo)
{
    _ConnectDelegate* delegate = static_cast<_ConnectDelegate*>(userInfo);
    char* pResultMessage = delegate->ResultMessage;
    if (info->Message == AMDeviceNotificationCallbackInfo::MESSAGE_CONNECTED)
    {
        const auto dev = info->Device;
        
        if (sMobileDeviceFramework.AMDeviceGetInterfaceType(dev) != 1) // != USB
        {
            snprintf(pResultMessage, RESULT_BUF_SIZE, "Device must be connected over USB");
            return;
        }
        
        if (sMobileDeviceFramework.AMDeviceConnect(dev) != 0)
        {
            snprintf(pResultMessage, RESULT_BUF_SIZE, "AMDeviceConnect failed");
            return;
        }
        
        if (!sMobileDeviceFramework.AMDeviceIsPaired(dev) || sMobileDeviceFramework.AMDeviceValidatePairing(dev) != 0)
        {
            snprintf(pResultMessage, RESULT_BUF_SIZE, "Device is not trusted");
            sMobileDeviceFramework.AMDeviceDisconnect(dev);
            return;
        }
        
        if (sMobileDeviceFramework.AMDeviceStartSession(dev) != 0)
        {
            snprintf(pResultMessage, RESULT_BUF_SIZE, "AMDeviceStartSession failed");
            sMobileDeviceFramework.AMDeviceDisconnect(dev);
            return;
        }
        
        _STD string uuid        = _GetReleaseString(sMobileDeviceFramework.AMDeviceCopyDeviceIdentifier(dev));
        _STD string deviceName  = _GetReleaseString(sMobileDeviceFramework.AMDeviceCopyValue(dev, NULL, CFSTR("DeviceName")));
        _STD string deviceClass = _GetReleaseString(sMobileDeviceFramework.AMDeviceCopyValue(dev, NULL, CFSTR("DeviceClass")));
        _STD string osVersion   = _GetReleaseString(sMobileDeviceFramework.AMDeviceCopyValue(dev, NULL, CFSTR("ProductVersion")));
        
        // These single quotes are so frustrating
        _ReplaceStr(deviceName, "\u2018", "'");
        _ReplaceStr(deviceName, "\u2019", "'");
        _ReplaceStr(delegate->TargetName, "\u2018", "'");
        _ReplaceStr(delegate->TargetName, "\u2019", "'");
        
        if(deviceName == delegate->TargetName)
        {
            
            // start house_arrest
            AMDServiceConnectionRef serviceConn = NULL;
            int ret = sMobileDeviceFramework.AMDeviceSecureStartService(dev, CFSTR("com.apple.mobile.house_arrest"), NULL, &serviceConn);
            
            sMobileDeviceFramework.AMDeviceStopSession(dev);
            sMobileDeviceFramework.AMDeviceDisconnect(dev);
            
            if (ret != 0 || !serviceConn)
            {
                snprintf(pResultMessage, RESULT_BUF_SIZE, "AMDeviceSecureStartService failed: 0x%x", ret);
                return;
            }
            
            CFStringRef bundleIDRef = CFStringCreateWithCString(kCFAllocatorDefault, delegate->TargetBundle.c_str(), kCFStringEncodingUTF8);

            // VendContainer plist (or VendDocuments for /Documents in future for Data)
            CFStringRef keys[] = { CFSTR("Command"), CFSTR("Identifier") };
            CFStringRef values[] = { CFSTR("VendContainer"), bundleIDRef };
            CFDictionaryRef cmdDict = CFDictionaryCreate(kCFAllocatorDefault, (const void **)keys, (const void **)values, 2,
                                                         &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);

            ret = sMobileDeviceFramework.AMDServiceConnectionSendMessage(serviceConn, cmdDict, kCFPropertyListBinaryFormat_v1_0);
            CFRelease(cmdDict);

            if (ret != 0)
            {
                snprintf(pResultMessage, RESULT_BUF_SIZE, "Failed to send VendContainer plist: 0x%x", ret);
                sMobileDeviceFramework.AMDServiceConnectionInvalidate(serviceConn);
                CFRelease(serviceConn);
                return;
            }

            CFPropertyListRef reply = NULL;
            CFPropertyListFormat fmt{};
            ret = sMobileDeviceFramework.AMDServiceConnectionReceiveMessage(serviceConn, &reply, &fmt);
            if (ret != 0 || !reply)
            {
                snprintf(pResultMessage, RESULT_BUF_SIZE, "Failed to receive house_arrest reply: 0x%x", ret);
                sMobileDeviceFramework.AMDServiceConnectionInvalidate(serviceConn);
                CFRelease(serviceConn);
                return;
            }
            
            // Check the bundle and application lookup succeeded
            if(reply && CFGetTypeID(reply) == CFDictionaryGetTypeID())
            {
                CFDictionaryRef dict = static_cast<CFDictionaryRef>(reply);
                CFTypeRef errorVal = CFDictionaryGetValue(dict, CFSTR("Error"));
                if (errorVal && CFGetTypeID(errorVal) == CFStringGetTypeID())
                {
                    const _STD string err = _GetReleaseString(errorVal);
                    if(err == "ApplicationLookupFailed")
                    {
                        snprintf(pResultMessage, RESULT_BUF_SIZE, "The bundle container '%s' does not exist on this device!",
                                 delegate->TargetBundle.c_str());
                    }
                    else if(err == "InstallationLookupFailed")
                    {
                        snprintf(pResultMessage, RESULT_BUF_SIZE, "The bundle container '%s' is a signed application!"
                                 " This must be an application within a development environment and must not be signed (eg AppStore).",
                                 delegate->TargetBundle.c_str());
                    }
                    else
                    {
                        snprintf(pResultMessage, RESULT_BUF_SIZE, "Could not retrieve VendContainer (sandbox): %s", err.c_str());
                    }
                    sMobileDeviceFramework.AMDServiceConnectionInvalidate(serviceConn);
                    CFRelease(serviceConn);
                    return;
                }
            }
            
            // Release reply
            CFRelease(reply);

            // SSL
            int sock = sMobileDeviceFramework.AMDServiceConnectionGetSocket(serviceConn);
            void *sslCtx = sMobileDeviceFramework.AMDServiceConnectionGetSecureIOContext(serviceConn);

            AFCConnectionRef afc = sMobileDeviceFramework.AFCConnectionCreate(kCFAllocatorDefault, sock, 0, NULL, NULL);
            if (sslCtx && sMobileDeviceFramework.AFCConnectionSetSecureContext)
            {
                sMobileDeviceFramework.AFCConnectionSetSecureContext(afc, sslCtx);
            }
            
            // save result
            
            _HandleInternal* pHandle = new _HandleInternal{};
            pHandle->Connection = serviceConn;
            pHandle->AFCConnection = afc;
            
            delegate->pOut->Handle = static_cast<void*>(pHandle);
            delegate->pOut->Name = deviceName;
            delegate->pOut->UUID = uuid;
            delegate->pOut->Class = deviceClass;
            delegate->pOut->OS = osVersion;
            FLAG_SET(delegate->pOut->Flags, Device::DEVICE_IOS);
            
            delegate->Success = true;
        }
        else
        {
            sMobileDeviceFramework.AMDeviceStopSession(dev);
            sMobileDeviceFramework.AMDeviceDisconnect(dev);
        }
        CFRunLoopStop(CFRunLoopGetCurrent());
    }
}

bool SaveSync::AsyncJobs::TryReleaseMobileDevice(Device* pDevice)
{
    if(pDevice && pDevice->Handle)
    {
        _HandleInternal* pHandle = static_cast<_HandleInternal*>(pDevice->Handle);
        if (pHandle->AFCConnection)
        {
            sMobileDeviceFramework.AFCConnectionClose(pHandle->AFCConnection);
        }
        if (pHandle->Connection)
        {
            sMobileDeviceFramework.AMDServiceConnectionInvalidate(pHandle->Connection);
            CFRelease(pHandle->Connection);
        }
        delete pHandle;
        pDevice->Handle = nullptr;
        return true;
    }
    return false;
}

static bool _IsDirectory(AFCConnectionRef afc, const _STD string& path)
{
    AFCDictionaryRef info = nullptr;
    if (sMobileDeviceFramework.AFCFileInfoOpen(afc, path.c_str(), &info) != 0 || !info)
    {
        return false;
    }

    bool isDir = false;
    char *key = nullptr, *val = nullptr;
    while (sMobileDeviceFramework.AFCKeyValueRead(info, &key, &val) == 0 && key && val)
    {
        if (strcmp(key, "st_ifmt") == 0)
        {
            isDir = (strcmp(val, "S_IFDIR") == 0);
            break;
        }
    }
    sMobileDeviceFramework.AFCKeyValueClose(info);
    return isDir;
}

bool SaveSync::AsyncJobs::TryFSListMobileDevice(Device *pDevice, const _STD string& mask, _STD vector<_STD string> & matches, const bool dirsOnly)
{
    if(pDevice && pDevice->Handle)
    {
        _HandleInternal* pHandle = static_cast<_HandleInternal*>(pDevice->Handle);
        _STD stack<_STD string> dirs;
        dirs.push("/");

        while (!dirs.empty())
        {
            _STD string currentDir = _STD move(dirs.top());
            dirs.pop();

            AFCDirectoryRef dir = nullptr;
            if (sMobileDeviceFramework.AFCDirectoryOpen(pHandle->AFCConnection, currentDir.c_str(), &dir) != 0 || !dir)
            {
                continue;
            }

            char *entry = nullptr;
            while (sMobileDeviceFramework.AFCDirectoryRead(pHandle->AFCConnection, dir, &entry) == 0 && entry != nullptr)
            {

                if (_STD strcmp(entry, ".") == 0 || _STD strcmp(entry, "..") == 0) // ignore these entries
                {
                    continue;
                }

                _STD string fullPath = (currentDir == "/")  ? "/" + _STD string(entry) : currentDir + "/" + entry;
                if (_IsDirectory(pHandle->AFCConnection, fullPath))
                {
                    dirs.push(fullPath);
                    if(dirsOnly && (StringMaskSpec(mask, fullPath) == 0))
                        matches.push_back(fullPath);
                        
                }
                else if (!dirsOnly && StringMaskSpec(mask, entry) == 0)
                {
                    matches.push_back(_STD move(fullPath));
                }
            }
            sMobileDeviceFramework.AFCDirectoryClose(pHandle->AFCConnection, dir);
        }
        return true;
    }
    return false;
}

bool SaveSync::AsyncJobs::TryFSRemoveMobileDevice(Device* pDevice, const _STD vector<_STD string>& list)
{
    if(pDevice && pDevice->Handle)
    {
        _HandleInternal* pHandle = static_cast<_HandleInternal*>(pDevice->Handle);
        bool bResult = true;
        for(const auto& path: list)
        {
            afc_error_t err = sMobileDeviceFramework.AFCRemovePath(pHandle->AFCConnection, path.c_str());
            if(err != 0) // 0 = kAFCSuccess
                bResult = false;
        }
        return bResult;
    }
    return false;
}

bool SaveSync::AsyncJobs::TryFSWritesMobileDevice(Device* pDevice, const _STD vector<_STD pair<_STD string, _STD unique_ptr<_STD istream>>>& list)
{
    if(pDevice && pDevice->Handle)
    {
        _HandleInternal* pHandle = static_cast<_HandleInternal*>(pDevice->Handle);
        bool bResult = true;
        for(const auto& writeInfo: list)
        {
            // 1. mkdirs
            bool bThisResult = true;
            if(writeInfo.first.empty())
                continue;
            size_t pos = writeInfo.first[0] == '/' ? 1 : 0;
            while ((pos = writeInfo.first.find('/', pos)) != _STD string::npos)
            {
                
                _STD string sub = writeInfo.first.substr(0, pos);
                int err = sMobileDeviceFramework.AFCDirectoryCreate(pHandle->AFCConnection, sub.c_str());
                if (err != 0 && !_IsDirectory(pHandle->AFCConnection, sub))
                {
                    bResult = bThisResult = false;
                    break;
                }
                ++pos;
                
            }
            
            if(!bThisResult)
                continue;
            
            // 2. write file
            afc_file_ref fileRef = 0;
            afc_error_t err;
            if ((err = sMobileDeviceFramework.AFCFileRefOpen(pHandle->AFCConnection, writeInfo.first.c_str(), 3, &fileRef)) == 0)
            {
                // char fastBuffer[1024];
                const int slowBufferSize = SAVESYNC_FILE_FLUSH_UNIT_KB <= 16 * 1024 ? 16 * 1024 : SAVESYNC_FILE_FLUSH_UNIT_KB;
                char* pSlowBuffer = (char*)malloc(slowBufferSize);
                while (*writeInfo.second)
                {
                    writeInfo.second->read(pSlowBuffer, static_cast<_STD streamsize>(slowBufferSize));
                    _STD streamsize bytesRead = writeInfo.second->gcount();
                    if (bytesRead <= 0)
                    {
                        break;
                    }

                    if (sMobileDeviceFramework.AFCFileRefWrite(pHandle->AFCConnection, fileRef, pSlowBuffer, static_cast<uint32_t>(bytesRead)) != 0)
                    {
                        bThisResult = bResult = false;
                        break;
                    }
                }
                sMobileDeviceFramework.AFCFileRefClose(pHandle->AFCConnection, fileRef);
            }
            else
            {
                const char* pReason = "";
                if(err == AFC_E_NO_SPACE_LEFT)
                {
                    pReason = ": no space left on device!";
                }
                else if(err == AFC_E_PERM_DENIED)
                {
                    // this can happen if the dest path is wrong
                    pReason = ": permission denied!";
                }
                fprintf(stderr, "Failed to open remote file for writing: '%s'%s\n", writeInfo.first.c_str(), pReason);
                bThisResult = bResult = false;
            }
        }
        return bResult;
    }
    return false;
}

bool SaveSync::AsyncJobs::TryListIOSDevices(_STD vector< _STD string> &list)
{
    void *subscription = NULL;
    _ListDelegate delegate{list};
    delegate.ResultMessage[0] = 0;
    
    int res = sMobileDeviceFramework.AMDeviceNotificationSubscribe(&_ListDevicesCb, 0, 0, &delegate, &subscription);
    if (res != 0)
    {
        fprintf(stderr, "AMDeviceNotificationSubscribe failed: 0x%x\n", res);
        return 1;
    }
    
    bool ok = CFRunLoopRunInMode(kCFRunLoopDefaultMode, SAVESYNC_MAX_MOBILEDEVICE_WAIT, false) == CFRunLoopRunResult::kCFRunLoopRunFinished;
    if(!ok && !delegate.Devices.empty()) // or just timed out because no more devices
    {
        fprintf(stderr, "- %s\n", delegate.ResultMessage);
        return false;
    }
    return true;
}

bool SaveSync::AsyncJobs::TryConnectMobileDevice(const _STD string& name, const _STD string& bundleID, Device* pDev)
{
    void *subscription = NULL;
    _ConnectDelegate delegate{}; delegate.Success = false;
    delegate.ResultMessage[0] = 0;
    
    delegate.TargetName = name; delegate.pOut = pDev; delegate.TargetBundle = bundleID;
    pDev->Handle = nullptr; // ensure
    
    int res = sMobileDeviceFramework.AMDeviceNotificationSubscribe(&_ConnectMobileDeviceCb, 0, 0, &delegate, &subscription);
    if (res != 0) {
        fprintf(stderr, "AMDeviceNtificationSubscribe failed: 0x%x\n", res);
        return 1;
    }
    
    bool ok = CFRunLoopRunInMode(kCFRunLoopDefaultMode, SAVESYNC_MAX_MOBILEDEVICE_WAIT, false) == CFRunLoopRunResult::kCFRunLoopRunStopped;
    if(!delegate.Success && !delegate.ResultMessage[0])
    {
        if(pDev->Handle == nullptr)
        {
            // no device found matching
            ok = false;
            snprintf(delegate.ResultMessage, RESULT_BUF_SIZE, "No device found matching name %s", name.c_str());
        }
    }
    if(!ok && !delegate.ResultMessage[0])
    {
        snprintf(delegate.ResultMessage, RESULT_BUF_SIZE, "Device connection ping timed out");
    }
    if(!ok)
    {
        fprintf(stderr, "- %s\n", delegate.ResultMessage); // perhaps do something better with the result message
    }
    return ok;
}
