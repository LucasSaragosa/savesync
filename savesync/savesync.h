/**
 * @file `savesync.h`
 * @author Lucas Saragosa
 * @date 2026-6-12
 * @brief Savesync API
 */


#ifndef _SAVESYNC_H
#define _SAVESYNC_H

#include "common.h"

#include <libargs/libargs.hpp>

// ============================================================================
// SAVE SYNC FUNCTIONALITY

struct Device;

namespace SaveSync
{
    
    constexpr inline const char* kAuthToken = "jira-auth-token";
    constexpr inline const char* kJiraURL = "jira-url";
    constexpr inline const char* kEmail = "jira-email";
    constexpr inline const char* kDeviceDestPath = "device-folder";
    constexpr inline const char* kBundleID = "bundle-id";
    constexpr inline const char* kListIOS = "--ios";
    constexpr inline const char* kTreeMask = "mask";
    constexpr inline const char* kTreeDirsOnly = "--onlydirs";
    
    struct Configuration
    {
        
        _STD string AtlassianEmail;
        _STD string AtlassianAuthToken;
        _STD string AtlassianURL;
        _STD string DevicePath;
        _STD string BundleID;
        
        Configuration();
        
        bool Load(const _STD string& path);
        void Save(const _STD string& path);
        
    };
    
    struct JiraIssue
    {
        
        struct Attachment
        {
            
            _STD string ID;
            _STD string Name;
            _STD string User;
            _STD string CreatedISO;
            _STD string MimeType;
            
            uint64_t    Size;
            
            _STD string _ContentURI;
            
        };
        
        _STD string Title;
        _STD string Description;
        _STD string Key;
        _STD string CreatedISO;
        _STD string UpdatedISO;
        
        _STD vector<Attachment> Attachments;
        
    };
    
    bool LoadMobileDeviceLibrary(); // device_mobiledevice.cpp
    
    int  Run(const _STD vector<CommandLine::TaskArgument>& arguments);
    
    int  RunInitialiseJira(const _STD vector<CommandLine::TaskArgument>& arguments);
    
    int  RunUpdateAuth(const _STD vector<CommandLine::TaskArgument>& arguments);
    
    int  RunUpdateDeviceParams(const _STD vector<CommandLine::TaskArgument>& arguments);
    
    int  RunListDevices(const _STD vector<CommandLine::TaskArgument>& arguments);
    
    int  RunTree(const _STD vector<CommandLine::TaskArgument>& arguments);
    
    namespace AsyncJobs
    {
        
        // MobileDevice framework / iOS
        bool TryConnectMobileDevice(const _STD string& name, const _STD string& bundleID, Device* pOut);
        bool TryReleaseMobileDevice(Device* pDevice);
        bool TryFSListMobileDevice(Device* pDevice, const _STD string& mask, _STD vector<_STD string>& list, bool bOnlyDirs);
        bool TryFSRemoveMobileDevice(Device* pDevice, const _STD vector<_STD string>& list);
        bool TryFSWritesMobileDevice(Device* pDevice, const _STD vector<_STD pair<_STD string, _STD unique_ptr<_STD istream>>>& list);
        bool TryListIOSDevices(_STD vector<_STD string>& list);
        
        // Jira
        bool GetJiraIssue(const _STD string& baseURL, const _STD string& issueID, const _STD string& oauth, JiraIssue& issue);
        bool GetJiraAttachment(const _STD string& contentURI, const _STD string& oauth, const _STD string& dest);
        
    }
    
}

#endif
