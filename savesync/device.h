/**
 * @file `device.h`
 * @author Lucas Saragosa
 * @date 2026-12-6
 * @brief Device thread
 */

#ifndef _DEVICE_H
#define _DEVICE_H

#include "savesync.h"

struct Device
{
    
    enum Flag
    {
        DEVICE_IOS     = (1 << 0),
        DEVICE_ANDROID = (1 << 1),
    };

    _STD string Name; // device name
    _STD string OS; // OS version
    _STD string UUID; // uuid
    _STD string Class; // ipad, iphone etc
    
    _STD uint32_t Flags;
    
    void* Handle; // only one async thread so fine.

};

using DeviceRef = _STD unique_ptr<Device>;
using DeviceJobRef = uint32_t;;

// job order kept seq_cst
class DeviceThread : public _STD enable_shared_from_this<DeviceThread>
{
public:
    
    enum GenericJobResult
    {
        JOB_BUSY = 0,
        JOB_DONE = 1,
        JOB_FAIL = 2,
    };
    
    enum ItemType
    {
        AIT_INVALID         = 0,
        AIT_CONNECT         = 1, // connect to device with param str name + bundle ID
        AIT_FS_LIST         = 2, // ls files
        AIT_FS_REMOVE       = 3, // rm
        AIT_FS_WRITES       = 4, // write files (read not needed as of yet)
        AIT_RELEASE         = 5,
        AIT_GET_JIRA        = 6,
        AIT_GET_JIRA_ATTACH = 7,
        AIT_DEVICE_LIST     = 8,
    };
    
    struct AsyncItem // unit of work
    {
        
        ItemType Type;
        DeviceJobRef Ref;
        
        // This could be done with a reflection system a lot better.
        _STD string ParamStrA;
        _STD string ParamStrB;
        _STD string ParamStrC;
        _STD uint32_t Param32;
        Device*     ParamDevice;
        _STD vector<_STD string> ParamVector;
        _STD vector<_STD pair<_STD string, _STD unique_ptr<_STD istream>>> ParamMap;
        
    };
    
    struct AsyncItemResult // could be better with reflection API union
    {
        
        DeviceJobRef Ref;
        _STD vector<_STD string> OutVector; // AIT_LIST
        DeviceRef OutDevice;  // AIT_CONNECT
        SaveSync::JiraIssue OutIssue;
        bool OperationResult; // AIT_FS_XXX
        
    };
    
    DeviceThread();
    
    bool Launch(); // launch the device thread
    
    // JOB + RESULT PAIR
    DeviceJobRef ConnectDevice(const _STD string& deviceName, const _STD string& bundleIdentifier);
    DeviceRef ConsumeConnectDeviceJob(DeviceJobRef ref);
    
    // JOB + RESULT PAIR
    DeviceJobRef DeviceListFiles(Device* pDevice, const _STD string& mask, bool bDirsOnly);
    _STD vector<_STD string> DeviceListFilesResult(DeviceJobRef ref);
    
    // JOB + RESULT PAIR
    DeviceJobRef DeviceListDevices(_STD uint32_t deviceTypeFlags);
    _STD vector<_STD string> DeviceListResult(DeviceJobRef ref);
    
    // JOB + USE RESPONSE
    DeviceJobRef DeviceRemoveFiles(Device* pDevice, _STD vector<_STD string>&& list);
    
    // JOB + USE RESPONSE
    DeviceJobRef DeviceWriteFiles(Device* pDevice, _STD vector<_STD pair<_STD string, _STD unique_ptr<_STD istream>>>&& list);
    
    // JOB + RESULT PAIR
    DeviceJobRef JiraGetIssue(const _STD string& baseURL, const _STD string& issueID, const _STD string& oauth);
    SaveSync::JiraIssue JiraGetIssueResponse(DeviceJobRef ref);
    
    // JOB + USE RESPONSE
    DeviceJobRef JiraGetAttachment(const SaveSync::JiraIssue::Attachment& attachment, const _STD string& oauth, const _STD string& dest);
    
    // JOB + USE RESPONSE
    DeviceJobRef ReleaseDevice(Device* pDevice);
    
    GenericJobResult GetJobResponse(DeviceJobRef ref);
    
    bool Wait(DeviceJobRef); // returns false if taking too long.
    
    void Release(); // release devices and stop the thread
    
    ~DeviceThread(); // calls release if not called already
    
private:
    
    enum Flags
    {
        THREAD_LAUNCHED = (1 << 0), // Launched
        THREAD_REQ_JOIN = (1 << 1), // Requested to join
    };
    
    // Async functionality
    static void _DTProc(DeviceThread* pThread);
    static AsyncItemResult _AsyncExecuteWorkItem(const AsyncItem&);
    
    DeviceJobRef _PostItem(AsyncItem&& item);
    bool _TryGetResult(DeviceJobRef ref, AsyncItemResult* pOutResult);
    
    // MAIN THREAD DATA
    _STD uint32_t _Flags;
    _STD uint32_t _UnqRefCounter;
    _STD thread _Thread;
    _STD vector<DeviceRef> _Devices;
    
    // SHARED THREAD DATA
    libsem::Semaphore _SyncGate;
    libsem::Semaphore _AsyncGate;
    libsem::Semaphore _AsyncSignal;
    _STD queue<AsyncItem> _AsyncItemQueue;
    _STD vector<AsyncItemResult> _AsyncResults;
    
};

#endif // !_DEVICE_H
