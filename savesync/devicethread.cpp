/**
 * @file `devicethread.cpp`
 * @author Lucas Saragosa
 * @date 2026-12-6
 * @brief Async device thread impl
 */


#include "device.h"

// ===========================================================================
// DEVICE THREAD JOB PROCS

static DeviceThread::AsyncItemResult DeviceJob_Connect(const DeviceThread::AsyncItem& item)
{
    DeviceThread::AsyncItemResult result{}; result.Ref = item.Ref;
    Device dev{};
    
    // 1. try connect to iOS device
    if(SaveSync::AsyncJobs::TryConnectMobileDevice(item.ParamStrA, item.ParamStrB, &dev))
    {
        DeviceRef pDevice = _STD make_unique<Device>();
        *pDevice = _STD move(dev);
        result.OutDevice = _STD move(pDevice);
        return result;
    }
    
    // 2. try connect to Android device
    
    return {};
}

static DeviceThread::AsyncItemResult DeviceJob_Release(const DeviceThread::AsyncItem& item)
{
    DeviceThread::AsyncItemResult result{}; result.Ref = item.Ref;
    
    if(FLAG_GET(item.ParamDevice->Flags, Device::DEVICE_IOS))
    {
        result.OperationResult = SaveSync::AsyncJobs::TryReleaseMobileDevice(item.ParamDevice);
        return result;
    }
    else {} // ANDROID ETC
    
    return {};
}

static DeviceThread::AsyncItemResult DeviceJob_List(const DeviceThread::AsyncItem& item)
{
    DeviceThread::AsyncItemResult result{}; result.Ref = item.Ref;
    const bool bDirsOnly = item.Param32 != 0;
    
    if(FLAG_GET(item.ParamDevice->Flags, Device::DEVICE_IOS))
    {
        result.OperationResult = SaveSync::AsyncJobs::TryFSListMobileDevice(item.ParamDevice, item.ParamStrA, result.OutVector, bDirsOnly);
        return result;
    }
    else {} // ANDROID ETC
    
    return {};
}

static DeviceThread::AsyncItemResult DeviceJob_Remove(const DeviceThread::AsyncItem& item)
{
    DeviceThread::AsyncItemResult result{}; result.Ref = item.Ref;
    
    if(FLAG_GET(item.ParamDevice->Flags, Device::DEVICE_IOS))
    {
        result.OperationResult = SaveSync::AsyncJobs::TryFSRemoveMobileDevice(item.ParamDevice, item.ParamVector);
        return result;
    }
    else {} // ANDROID ETC
    
    return {};
}

static DeviceThread::AsyncItemResult DeviceJob_ListDevices(const DeviceThread::AsyncItem& item)
{
    DeviceThread::AsyncItemResult result{}; result.Ref = item.Ref;
    
    if(((item.Param32 & Device::DEVICE_IOS) != 0) && (result.OperationResult = SaveSync::AsyncJobs::TryListIOSDevices(result.OutVector)))
    {
        return result;
    }
    // ANDROID ETC (no else)
    
    return {};
}

static DeviceThread::AsyncItemResult DeviceJob_Writes(const DeviceThread::AsyncItem& item)
{
    DeviceThread::AsyncItemResult result{}; result.Ref = item.Ref;
    
    if(FLAG_GET(item.ParamDevice->Flags, Device::DEVICE_IOS))
    {
        result.OperationResult = SaveSync::AsyncJobs::TryFSWritesMobileDevice(item.ParamDevice, item.ParamMap);
        return result;
    }
    else {} // ANDROID ETC
    
    return {};
}

static DeviceThread::AsyncItemResult DeviceJob_GetJiraIssue(const DeviceThread::AsyncItem& item)
{
    DeviceThread::AsyncItemResult result{}; result.Ref = item.Ref;
    
    result.OperationResult = SaveSync::AsyncJobs::GetJiraIssue(item.ParamStrA, item.ParamStrB, item.ParamStrC, result.OutIssue);
    
    return result;
}

static DeviceThread::AsyncItemResult DeviceJob_GetJiraAttachment(const DeviceThread::AsyncItem& item)
{
    DeviceThread::AsyncItemResult result{}; result.Ref = item.Ref;
    
    result.OperationResult = SaveSync::AsyncJobs::GetJiraAttachment(item.ParamStrA, item.ParamStrC, item.ParamStrB);
    
    return result;
}

// ===========================================================================
// DEVICE THREAD

using DeviceAsyncJobProc = DeviceThread::AsyncItemResult (const DeviceThread::AsyncItem& item);

static struct
{
    
    DeviceThread::ItemType Type;
    DeviceAsyncJobProc* Proc;
    
}
sAsyncJobsMap[] =
{
    {DeviceThread::AIT_CONNECT, &DeviceJob_Connect},
    {DeviceThread::AIT_RELEASE, &DeviceJob_Release},
    {DeviceThread::AIT_FS_LIST, &DeviceJob_List},
    {DeviceThread::AIT_FS_REMOVE, &DeviceJob_Remove},
    {DeviceThread::AIT_FS_WRITES, &DeviceJob_Writes},
    {DeviceThread::AIT_GET_JIRA, &DeviceJob_GetJiraIssue},
    {DeviceThread::AIT_GET_JIRA_ATTACH, &DeviceJob_GetJiraAttachment},
    {DeviceThread::AIT_DEVICE_LIST, &DeviceJob_ListDevices},
    {DeviceThread::AIT_INVALID, nullptr},
};

DeviceJobRef DeviceThread::DeviceListDevices(_STD uint32_t f)
{
    AsyncItem item{};
    item.Type = ItemType::AIT_DEVICE_LIST;
    item.Param32 = f;
    return _PostItem(_STD move(item));
}

_STD vector<_STD string> DeviceThread::DeviceListResult(DeviceJobRef ref)
{
    AsyncItemResult result{};
    bool bResult = _TryGetResult(ref, &result);
    if(bResult)
    {
        return result.OutVector;
    }
    return {};
}

DeviceJobRef DeviceThread::JiraGetAttachment(const SaveSync::JiraIssue::Attachment& attachment, const _STD string& oauth, const _STD string& dest)
{
    AsyncItem item{};
    item.Type = ItemType::AIT_GET_JIRA_ATTACH;
    item.ParamStrA = attachment._ContentURI;
    item.ParamStrB = dest;
    item.ParamStrC = oauth;
    return _PostItem(_STD move(item));
}

DeviceJobRef DeviceThread::JiraGetIssue(const _STD string& baseURL, const _STD string& issueID, const _STD string& oauth)
{
    AsyncItem item{};
    item.Type = ItemType::AIT_GET_JIRA;
    item.ParamStrA = baseURL;
    item.ParamStrB = issueID;
    item.ParamStrC = oauth;
    return _PostItem(_STD move(item));
}

SaveSync::JiraIssue DeviceThread::JiraGetIssueResponse(DeviceJobRef ref)
{
    AsyncItemResult result{};
    bool bResult = _TryGetResult(ref, &result);
    if(bResult)
    {
        return _STD move(result.OutIssue);
    }
    return {};
}

DeviceJobRef DeviceThread::DeviceListFiles(Device* pDevice, const _STD string& mask, const bool bDirs)
{
    AsyncItem item{};
    item.Type = ItemType::AIT_FS_LIST;
    item.ParamStrA = mask;
    item.Param32 = bDirs ? 1 : 0;
    item.ParamDevice = pDevice;
    return _PostItem(_STD move(item));
}

DeviceJobRef DeviceThread::DeviceRemoveFiles(Device* pDevice, _STD vector<_STD string>&& list)
{
    AsyncItem item{};
    item.Type = ItemType::AIT_FS_REMOVE;
    item.ParamVector = _STD move(list);
    item.ParamDevice = pDevice;
    return _PostItem(_STD move(item));
}

DeviceJobRef DeviceThread::DeviceWriteFiles(Device* pDevice, _STD vector<_STD pair<_STD string, _STD unique_ptr<_STD istream>>>&& list)
{
    AsyncItem item{};
    item.Type = ItemType::AIT_FS_WRITES;
    item.ParamMap = _STD move(list);
    item.ParamDevice = pDevice;
    return _PostItem(_STD move(item));
}

_STD vector<_STD string> DeviceThread::DeviceListFilesResult(DeviceJobRef ref)
{
    AsyncItemResult result{};
    bool bResult = _TryGetResult(ref, &result);
    if(bResult)
    {
        return result.OutVector;
    }
    return {};
}

DeviceJobRef DeviceThread::ReleaseDevice(Device* device)
{
    AsyncItem item{};
    item.Type = ItemType::AIT_RELEASE;
    item.ParamDevice = device;
    return _PostItem(_STD move(item));
}

DeviceThread::GenericJobResult DeviceThread::GetJobResponse(DeviceJobRef ref)
{
    AsyncItemResult result{};
    bool bResult = _TryGetResult(ref, &result);
    if(bResult)
    {
        return result.OperationResult ? JOB_DONE : JOB_FAIL;
    }
    return JOB_BUSY;
}

DeviceJobRef DeviceThread::ConnectDevice(const _STD string& deviceName, const _STD string& bndl)
{
    AsyncItem item{};
    item.Type = ItemType::AIT_CONNECT;
    item.ParamStrA = deviceName;
    item.ParamStrB = bndl;
    return _PostItem(_STD move(item));
}

DeviceRef DeviceThread::ConsumeConnectDeviceJob(DeviceJobRef ref)
{
    AsyncItemResult result{};
    bool bResult = _TryGetResult(ref, &result);
    if(bResult)
    {
        return _STD move(result.OutDevice);
    }
    return {};
}

DeviceThread::AsyncItemResult DeviceThread::_AsyncExecuteWorkItem(const AsyncItem& item)
{
    const auto* pDescriptor = sAsyncJobsMap;
    while(pDescriptor->Type != DeviceThread::AIT_INVALID)
    {
        if(pDescriptor->Type == item.Type)
        {
            return pDescriptor->Proc(item);
        }
        pDescriptor++;
    }
    fprintf(stderr, "Unknown job type: %d\n", item.Type);
    return {};
}

DeviceThread::DeviceThread() : _Flags(0), _UnqRefCounter(0), _SyncGate(1), _AsyncGate(0), _AsyncSignal(1)
{
    
}

DeviceThread::~DeviceThread()
{
    Release();
}

void DeviceThread::Release()
{
    if(FLAG_GET(_Flags, THREAD_LAUNCHED) && !FLAG_GET(_Flags, THREAD_REQ_JOIN))
    {
        
        _SyncGate.Wait();
        FLAG_SET(_Flags, THREAD_REQ_JOIN);
        _AsyncGate.Signal(1);
        _SyncGate.Signal(1);
        
        _Thread.join();
        
    }
}

bool DeviceThread::Launch()
{
    if(FLAG_GET(_Flags, THREAD_LAUNCHED))
    {
        return false;
    }
    FLAG_SET(_Flags, THREAD_LAUNCHED);
    _Thread = _STD thread{&_DTProc, this};
    return true;
}

void DeviceThread::_DTProc(DeviceThread *pThread)
{
    for(;;)
    {
        // wait until work
        pThread->_AsyncGate.Wait();
        if(FLAG_GET(pThread->_Flags, THREAD_REQ_JOIN))
        {
            pThread->_AsyncGate.Signal(1);
            break;
        }
        AsyncItem item = _STD move(pThread->_AsyncItemQueue.front());
        pThread->_AsyncItemQueue.pop();
        pThread->_SyncGate.Signal(1);
        
        // execute work
        AsyncItemResult result = _AsyncExecuteWorkItem(item);
        
        // push result
        pThread->_AsyncSignal.Wait();
        pThread->_AsyncResults.push_back(_STD move(result));
        pThread->_AsyncSignal.Signal(1);
    }
}

DeviceJobRef DeviceThread::_PostItem(AsyncItem&& item)
{
    DeviceJobRef ref = item.Ref = _UnqRefCounter++;
    
    // post
    _SyncGate.Wait();
    _AsyncItemQueue.push(_STD move(item));
    _AsyncGate.Signal(1);
    
    return ref;
}

bool DeviceThread::Wait(DeviceJobRef ref)
{
    while(_AsyncSignal.WaitFor(SAVESYNC_JOB_WAIT_TIMEOUT))
    {
        for(auto it = _AsyncResults.begin(); it != _AsyncResults.end(); it++)
        {
            if(it->Ref == ref)
            {
                // don't pop it
                _AsyncSignal.Signal(1);
                return true;
            }
        }
        _AsyncSignal.Signal(1);
    }
    return false;
}

bool DeviceThread::_TryGetResult(DeviceJobRef predicate, AsyncItemResult* pOutResult)
{
    if(_AsyncSignal.TryWait())
    {
        bool bResult = false;
        for(auto it = _AsyncResults.begin(); it != _AsyncResults.end(); it++)
        {
            if(it->Ref == predicate)
            {
                *pOutResult = _STD move(*it);
                _AsyncResults.erase(it);
                bResult = true;
                break;
            }
        }
        _AsyncSignal.Signal(1);
        return bResult;
    }
    return false;
}
