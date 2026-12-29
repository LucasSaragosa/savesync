/**
 * @file `main.cpp`
 * @author Lucas Saragosa
 * @date 2026-6-12
 * @brief Main TU
 */

#include "savesync.h"

#include <iostream>

int main(int argc, char* argv[])
{
    
    // Load dependencies
    if(!SaveSync::LoadMobileDeviceLibrary())
    {
        _STD cerr << "Could not load LibMobileDevice.dylib/dll/so!\n";
        return 1;
    }
    
    // State
    CommandLine::State state{"savesync", argc, argv, false, 1};
    _STD vector<CommandLine::TaskInfo> tasks{};
    
    // Main Task
    CommandLine::TaskBuilder::Task(tasks)
    .Name("run")
    .Default()
    .Arg("device", CommandLine::ArgumentType::STRING)
    .Arg("jira_issue_id", CommandLine::ArgumentType::STRING)
    .Optional(SaveSync::kDeviceDestPath, "")
    .Optional(SaveSync::kBundleID, "")
    .Executor(&SaveSync::Run)
    .Description("Downloads the attachment ZIP from Jira, and deploys it over to the device specified.")
    .Build();
    
    // Setup task
    CommandLine::TaskBuilder::Task(tasks)
    .Name("jira")
    .Arg(SaveSync::kAuthToken, CommandLine::ArgumentType::STRING)
    .Optional(SaveSync::kEmail, "")
    .Arg(SaveSync::kJiraURL, CommandLine::ArgumentType::STRING)
    .Executor(&SaveSync::RunInitialiseJira)
    .Description("Setup savesync with auth information for Jira cloud.")
    .Build();
    
    // Setup common dest folder
    CommandLine::TaskBuilder::Task(tasks)
    .Name("output")
    .Arg(SaveSync::kDeviceDestPath, CommandLine::ArgumentType::STRING)
    .Arg(SaveSync::kBundleID, CommandLine::ArgumentType::STRING)
    .Executor(&SaveSync::RunUpdateDeviceParams)
    .Description("Specify the destination parameters for deploying files")
    .Build();
    
    // Update auth task
    CommandLine::TaskBuilder::Task(tasks)
    .Name("auth")
    .Arg(SaveSync::kAuthToken, CommandLine::ArgumentType::STRING)
    .Executor(&SaveSync::RunUpdateAuth)
    .Description("Update Jira auth token")
    .Build();
    
    // List devices task
    CommandLine::TaskBuilder::Task(tasks)
    .Name("devices")
    .Optional(SaveSync::kListIOS, false)
    //.Optional("--android", false)
    .Executor(&SaveSync::RunListDevices)
    .Description("List available devices connected")
    .Build();
    
    // Tree
    CommandLine::TaskBuilder::Task(tasks)
    .Name("tree")
    .Arg("device", CommandLine::ArgumentType::STRING)
    .Optional(SaveSync::kTreeMask, "*")
    .Optional(SaveSync::kTreeDirsOnly, false)
    .Optional(SaveSync::kBundleID, "")
    .Executor(&SaveSync::RunTree)
    .Description("List all matching files / directories in the given device under the bundle identifier")
    .Build();
    
    CommandLine::TaskBuilder::Task(tasks).Name("help").HelpList("command").Build();
    
    // Run
    int result = CommandLine::GuardedMain(state, tasks);
    
    // Check & Exit
    if(result != LIBARGS_EXIT_OK)
    {
        CommandLine::PrintErrorInfoAndUsage(state, tasks, result);
    }
    
    return result;
}
