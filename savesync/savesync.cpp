/**
 * @file `savesync.h`
 * @author Lucas Saragosa
 * @date 2026-6-12
 * @brief Savesync flow
 */

#include "savesync.h"
#include "device.h"

#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <zip.h>

static _STD vector<_STD pair<_STD string, _STD unique_ptr<_STD istream>>>
    _ExtractZIP(const _STD filesystem::path& zip_path, const _STD filesystem::path& dest_dir)
{
        _STD vector<_STD pair<_STD string, _STD unique_ptr<_STD istream>>> streams;

    int err = 0;
    zip* archive = zip_open(zip_path.string().c_str(), ZIP_RDONLY, &err);
    if (!archive)
    {
        std::cerr << "Failed to open zip archive.\n";
        return streams;
    }

    zip_int64_t num_entries = zip_get_num_entries(archive, 0);
    for (zip_int64_t i = 0; i < num_entries; ++i)
    {
        const char* name = zip_get_name(archive, i, 0);
        if (!name) continue;

        std::string entry_name(name);
        _STD filesystem::path out_path = dest_dir / entry_name;

        // no dirs
        if (!entry_name.empty() && entry_name.back() == '/')
        {
            _STD filesystem::create_directories(out_path);
            continue;
        }

        // parent dirs
        _STD filesystem::create_directories(out_path.parent_path());

        zip_file* zf = zip_fopen_index(archive, i, 0);
        if (!zf) continue;

        // Write extracted file to disk inside a block so ofstream closes & flushes before we open ifstream
        {
            _STD ofstream out_file(out_path, _STD ios::binary);
            if (!out_file)
            {
                zip_fclose(zf);
                continue;
            }

            const int slowBufferSize = SAVESYNC_FILE_FLUSH_UNIT_KB <= 16 * 1024 ? 16 * 1024 : SAVESYNC_FILE_FLUSH_UNIT_KB;
            char* pSlowBuffer = (char*)malloc(slowBufferSize);
            zip_int64_t bytes_read = 0;
            while ((bytes_read = zip_fread(zf, pSlowBuffer, slowBufferSize)) > 0)
            {
                out_file.write(pSlowBuffer, bytes_read);
            }
            free(pSlowBuffer);
        }
        zip_fclose(zf);

        // Open the newly created file as an istream pointer
        auto in_stream = _STD make_unique<_STD ifstream>(out_path, _STD ios::binary);
        if (*in_stream)
        {
            streams.emplace_back(std::move(entry_name), std::move(in_stream));
        }
    }

    zip_close(archive);
    return streams;
}

static size_t _Contains(const _STD string& haystack, const _STD string& needle)
{
    auto it = std::search(haystack.begin(), haystack.end(), needle.begin(), needle.end(),
        [](unsigned char ch1, unsigned char ch2)
        {
            return _STD tolower(ch1) == _STD tolower(ch2);
        });

    if (it == haystack.end())
    {
        return _STD string::npos;
    }
    return _STD distance(haystack.begin(), it);
}

bool SaveSync::Configuration::Load(const _STD string &path)
{
    if(_STD filesystem::is_regular_file(path))
    {
        _STD ifstream file(path);
        nlohmann::json data = nlohmann::json::parse(file);
        if(data.is_object())
        {
            AtlassianEmail = data.value(kEmail, "");
            AtlassianAuthToken = data.value(kAuthToken, "");
            AtlassianURL = data.value(kJiraURL, "");
            DevicePath = data.value(kDeviceDestPath, "");
            BundleID = data.value(kBundleID, "");
            return true;
        }
        return false;
    }
    else return true; // file, new
}

void SaveSync::Configuration::Save(const _STD string &path)
{
    nlohmann::json data{};
    data[kEmail] = AtlassianEmail;
    data[kAuthToken] = AtlassianAuthToken;
    data[kJiraURL] = AtlassianURL;
    data[kDeviceDestPath] = DevicePath;
    data[kBundleID] = BundleID;
    _STD filesystem::create_directories(_STD filesystem::path(path).parent_path());
    _STD ofstream file(path);
    file << data.dump(4);
}

SaveSync::Configuration::Configuration() :
    AtlassianEmail(""),
    AtlassianAuthToken(""),
    AtlassianURL(""),
    DevicePath(""),
    BundleID("")
{
    
}

int SaveSync::RunInitialiseJira(const _STD vector<CommandLine::TaskArgument>& arguments)
{
    const _STD string kConfigPath = GetConfigDir() + SAVESYNC_CONFIG_FILE;
    Configuration conf{};
    
    if(_STD filesystem::is_regular_file(kConfigPath) && !conf.Load(kConfigPath))
    {
        _STD cerr << "- Could not read configuration file!\n";
        return 0;
    }
    
    conf.AtlassianAuthToken = CommandLine::GetStringArgument(arguments, kAuthToken);
    conf.AtlassianEmail = CommandLine::GetStringArgument(arguments, kEmail);
    conf.AtlassianURL = CommandLine::GetStringArgument(arguments, kJiraURL);
    
    // very basic checking
    if(conf.AtlassianEmail != "" && (!_Contains(conf.AtlassianEmail, "@") || conf.AtlassianEmail.length() < 5))
    {
        _STD cerr << "- Invalid email!\n";
        return 0;
    }
    
    if(conf.AtlassianAuthToken.length() <= 20 || conf.AtlassianAuthToken.length() >= 256)
    {
        _STD cerr << "Invalid auth token! Should be around 190 characters\n";
        return 0;
    }
    
    if(conf.AtlassianURL.length() <= 4)
    {
        _STD cerr << "- Invalid URL! Eg 'https://you.atlassian.net/'\n";
        return 0;
    }
    
    
    conf.Save(GetConfigDir() + SAVESYNC_CONFIG_FILE);
    
    _STD cout << "- Setup savesync configuration successfully!\n";
    
    return 0;
}

int SaveSync::RunUpdateDeviceParams(const _STD vector<CommandLine::TaskArgument>& arguments)
{
    const _STD string kConfigPath = GetConfigDir() + SAVESYNC_CONFIG_FILE;
    Configuration conf{};
    
    if(_STD filesystem::is_regular_file(kConfigPath) && !conf.Load(kConfigPath))
    {
        _STD cerr << "- Could not read configuration file!\n";
        return 0;
    }
    
    conf.DevicePath = CommandLine::GetStringArgument(arguments, kDeviceDestPath);
    conf.BundleID = CommandLine::GetStringArgument(arguments, kBundleID);
    
    conf.Save(GetConfigDir() + SAVESYNC_CONFIG_FILE);
    
    _STD cout << "- Savesync configuration updated successfully!\n";
    
    return 0;
}

int SaveSync::RunUpdateAuth(const _STD vector<CommandLine::TaskArgument>& arguments)
{
    const _STD string kConfigPath = GetConfigDir() + SAVESYNC_CONFIG_FILE;
    Configuration conf{};
    
    if(!_STD filesystem::is_regular_file(kConfigPath))
    {
        _STD cerr << "- No configuration file found, please run setup first!\n";
        return 0;
    }
    if(!conf.Load(kConfigPath))
    {
        _STD cerr << "- Could not read configuration file!\n";
        return 0;
    }
    conf.AtlassianAuthToken = CommandLine::GetStringArgument(arguments, kAuthToken);
    
    if(conf.AtlassianAuthToken.length() <= 20 || conf.AtlassianAuthToken.length() >= 256)
    {
        _STD cerr << "- Invalid auth token! Should be around 190 characters\n";
        return 0;
    }
    
    conf.Save(GetConfigDir() + SAVESYNC_CONFIG_FILE);
    
    _STD cout << "- Savesync configuration updated successfully!\n";
    
    return 0;
}

static void _PrintConnectedDeviceInfo(const DeviceRef& pDevice)
{
    _STD cout << "- Connected Device: " << pDevice->Name + ", OS: " << pDevice->OS;
    _STD cout << ", Class: " << pDevice->Class + ", UUID " << pDevice->UUID << "\n";
}

int SaveSync::RunTree(const ::std::vector<CommandLine::TaskArgument> &arguments)
{
    // Config checks
    const _STD string kConfigPath = GetConfigDir() + SAVESYNC_CONFIG_FILE;
    Configuration conf{};
    if(_STD filesystem::is_regular_file(kConfigPath) && !conf.Load(kConfigPath))
    {
        _STD cerr << "- Could not read configuration file!\n";
        return 0;
    }
    // Bundle ID
    _STD string bundleID = CommandLine::GetStringArgument(arguments, SaveSync::kBundleID);
    if(bundleID.empty())
    {
        bundleID = conf.BundleID;
    }
    if(bundleID.empty())
    {
        _STD cerr << "- No bundle ID specified. Please run the output command or specify it manually.\n";
        return 0;
    }
    DeviceThread Thread{};
    const _STD string deviceName = CommandLine::GetStringArgument(arguments, "device");
    const _STD string mask = CommandLine::GetStringArgument(arguments, kTreeMask);
    const bool dirsOnly = CommandLine::GetBoolArgument(arguments, kTreeDirsOnly);
    if(Thread.Launch())
    {
        
        // Open device connection
        auto ref = Thread.ConnectDevice(deviceName, bundleID);
        _STD cout << "- Attempting to open connection to " << deviceName << "...\n";
        Thread.Wait(ref);
        const auto deviceRef = Thread.ConsumeConnectDeviceJob(ref);
        if(!deviceRef)
        {
            _STD cerr << "- Could not open connection to the device. Is it connected and unlocked?\n";
        }
        else
        {
            _PrintConnectedDeviceInfo(deviceRef);
            ref = Thread.DeviceListFiles(deviceRef.get(), mask, dirsOnly);
            _STD cout << "- Reading file description entries from " << deviceName << "...\n";
            Thread.Wait(ref);
            const auto entries = Thread.DeviceListFilesResult(ref);
            _STD cout << "- All file descriptor entries:\n";
            for(const auto& entry: entries)
            {
                _STD cout << entry << "\n";
            }
            _STD cout << "- ----------------------------\n";
        }
        
        if(deviceRef)
        {
            ref = Thread.ReleaseDevice(deviceRef.get());
            Thread.Wait(ref);
        }
        
        Thread.Release();
    }
    else
    {
        _STD cerr << "- Failed to launch device worker thread\n";
    }
    return 0;
}

int SaveSync::RunListDevices(const _STD vector<CommandLine::TaskArgument> &arguments)
{
    DeviceThread Thread{};
    if(Thread.Launch())
    {
        
        // List devices
        _STD uint32_t flags{};
        if(arguments.empty() || CommandLine::GetBoolArgument(arguments, kListIOS))
            FLAG_SET(flags, Device::DEVICE_IOS);
        auto ref = Thread.DeviceListDevices(flags);
        _STD cout << "- Waiting for device pings...\n";
        Thread.Wait(ref);
        const auto devices = Thread.DeviceListResult(ref);
        if(devices.empty())
        {
            _STD cout << "- No devices!\n";
        }
        else
        {
            _STD cout << "- Available devices:\n";
            for(const auto& device: devices)
            {
                _STD cout << "- " << device << "\n";
            }
        }
        
        Thread.Release();
    }
    else
    {
        _STD cerr << "- Failed to launch device worker thread\n";
    }
    return 0;
}

bool _IsAtlassianCloud(const _STD string& uri);

int SaveSync::Run(const _STD vector<CommandLine::TaskArgument> &arguments)
{
    // Config checks
    const _STD string kConfigPath = GetConfigDir() + SAVESYNC_CONFIG_FILE;
    Configuration conf{};
    if(!_STD filesystem::is_regular_file(kConfigPath))
    {
        _STD cerr << "- No configuration file found, please run setup first!\n";
        return 0;
    }
    if(!conf.Load(kConfigPath))
    {
        _STD cerr << "- Could not read configuration file!\n";
        return 0;
    }
    
    // Auth
    _STD string auth{};
    if(_IsAtlassianCloud(conf.AtlassianURL))
    {
        if(conf.AtlassianEmail.empty())
        {
            _STD cerr << "- When using Atlassian cloud (not self hosted), you need to provide the email on setup!\n";
            return 0;
        }
        auth = conf.AtlassianEmail + ":" + conf.AtlassianAuthToken;
    }
    else
    {
        auth = conf.AtlassianAuthToken; // no email required
    }
    
    // Destination path
    _STD string dest = CommandLine::GetStringArgument(arguments, SaveSync::kDeviceDestPath);
    if(dest.empty())
    {
        dest = conf.DevicePath;
    }
    if(dest.empty())
    {
        _STD cerr << "- No destination path specified. Please run the output command or specify the path manually.\n";
        return 0;
    }
    
    // Bundle ID
    _STD string bundleID = CommandLine::GetStringArgument(arguments, SaveSync::kBundleID);
    if(bundleID.empty())
    {
        bundleID = conf.BundleID;
    }
    if(bundleID.empty())
    {
        _STD cerr << "- No bundle ID specified. Please run the output command or specify it manually.\n";
        return 0;
    }
    
    // Run
    DeviceThread Thread{};
    _STD vector<_STD pair<_STD string, _STD reference_wrapper<const JiraIssue::Attachment>>> zips{};
    if(Thread.Launch())
    {
        
        // Open device connection
        const _STD string deviceName = CommandLine::GetStringArgument(arguments, "device");
        auto ref = Thread.ConnectDevice(deviceName, bundleID);
        _STD cout << "- Attempting to open connection to " << deviceName << "...\n";
        Thread.Wait(ref);
        const auto deviceRef = Thread.ConsumeConnectDeviceJob(ref);
        if(!deviceRef)
        {
            _STD cerr << "- Could not open connection to the device. Is it connected and unlocked?\n";
        }
        else
        {
            _PrintConnectedDeviceInfo(deviceRef);
            
            // Get issue info
            ref = Thread.JiraGetIssue(conf.AtlassianURL, CommandLine::GetStringArgument(arguments, "jira_issue_id"), auth);
            Thread.Wait(ref);
            const auto result = Thread.JiraGetIssueResponse(ref);
            
            if(!result.Key.empty())
            {
                _STD cout << "Jira Issue Information:\n";
                _STD cout << result.Title << "\n";
                _STD cout << result.Description << "\n";
                _STD cout << "Created: " << result.CreatedISO << "\n";
                _STD cout << "Updated: " << result.UpdatedISO << "\n\n";
                for(const auto& attachment: result.Attachments)
                {
                    if(attachment.MimeType == "application/zip")
                    {
                        zips.push_back({attachment.Name, attachment});
                    }
                }
                if(zips.empty())
                {
                    _STD cerr << "- No zip file attachments found on this Jira Issue!\n";
                }
                else
                {
                    auto it = zips.begin();
                    if(zips.size() > 1)
                    {
                        int selectedIndex = -1;
                        do
                        {
                            _STD cout << "- Please enter the index of the zip to deploy:\n";
                            int index = 0;
                            for(const auto& zip: zips)
                            {
                                _STD cout << "- " << (index++) << ": " << zip.first << "\n";
                            }
                        }
                        while(!(_STD cin >> selectedIndex) || selectedIndex < 0 || selectedIndex >= zips.size());
                        _STD advance(it, selectedIndex);
                    }
                    const auto tempDir = _STD filesystem::temp_directory_path() / "savesync_tmp";
                    const auto tempDirEx = tempDir / "extract";
                    _STD filesystem::create_directories(tempDirEx);
                    const _STD string tempFile = (tempDir / it->first).string();
                    ref = Thread.JiraGetAttachment(it->second, auth, tempFile);
                    _STD cout << "- Downloading " << it->first + "...\n";
                    Thread.Wait(ref);
                    const auto attachmentResponse = Thread.GetJobResponse(ref);
                    if(attachmentResponse != DeviceThread::GenericJobResult::JOB_DONE)
                    {
                        _STD cerr << "- Failed to download attachment zip " << it->first << "!\n";
                    }
                    else if(_STD filesystem::is_regular_file(tempFile))
                    {
                        _STD cout << "- Extracting zip...\n";
                        auto files = _ExtractZIP(tempFile, tempDirEx);
                        const auto remotePath = _STD filesystem::path(dest);
                        for(auto& file : files)
                        {
                            file.first = (remotePath / file.first);
                        }
                        _STD cout << "- Writing " << files.size() << " extracted file(s) to device...\n";
                        ref = Thread.DeviceWriteFiles(deviceRef.get(), _STD move(files));
                        Thread.Wait(ref);
                        if(Thread.GetJobResponse(ref) != DeviceThread::GenericJobResult::JOB_DONE)
                        {
                            _STD cout << "- Failed to write files to device!\n";
                        }
                        else
                        {
                            _STD cout << "- Successfully deployed all files to " << deviceName << "!\n";
                        }
                    }
                    else
                    {
                        _STD cerr << "- Failed to save attachment zip " << it->first << "!";
                    }
                    /*_STD error_code c{};
                    _STD filesystem::remove_all(tempDir, c);*/
                }
            }
        }
        
        if(deviceRef)
        {
            ref = Thread.ReleaseDevice(deviceRef.get());
            Thread.Wait(ref);
        }
        Thread.Release();
    }
    else
    {
        _STD cerr << "- Failed to launch device worker thread\n";
    }
    return 0;
}
