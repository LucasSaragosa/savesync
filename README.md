# Savesync

SaveSync is a tool to deploy files from an Atlassian Jira issue right onto a device. 
Used for deploying files to applications in development on external devices such as
iOS directly from a Jira issue.

### iOS

Currently this only supports deploying to iOS devices from MacOS. Made with cross platform
support in mind so can be changed for that.

### Overview

This tool provides a few command line utilities. Try run `savesync help` for the help list. 
It can list files and folders in the VendContainer, cache device information for quicker use
and its main use to GET a Jira issue, download any zip attachment (prompts if multiple), extracts
and deploys the contents of the ZIP into a specific path in the device. You must know the application
bundle identifier beforehand, eg com.mycompany.myapp

### Builing

Uses cmake with as minimal libraries. Uses [libargs](https://github.com/LucasSaragosa/libargs) for the command line interface and 
[libsem](https://github.com/LucasSaragosa/libsem) for internal semaphore synch. Uses libcurl for HTTP GETs, and libzip for extracting
zips. Run `cmake -B build -S . -G Xcode` eg to build for Xcode. 
