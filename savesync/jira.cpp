/**
 * @file `jira.cpp`
 * @author Lucas Saragosa
 * @date 2026-12-13
 * @brief Atlassian Jira REST API
 */


#include "savesync.h"

#include <nlohmann/json.hpp>
#include <curl/curl.h>

#include <fstream>
#include <iostream>
#include <regex>
#include <string>
#include <cstdio>

struct _JiraDownloadContext
{
    CURL* curl = nullptr;
    _STD ofstream* Out = nullptr;
    _STD string ErrorJSON;
    long httpCode = 0;
};

static size_t _WriteToString(void* contents, size_t size, size_t nmemb, _STD string* out)
{
    out->append(static_cast<char*>(contents), size * nmemb);
    return size * nmemb;
}

static size_t _WriteCallback(char* ptr, size_t size, size_t nmemb, void* userdata)
{
    auto* ctx = static_cast<_JiraDownloadContext*>(userdata);
    size_t totalBytes = size * nmemb;

    if (ctx->httpCode == 0)
    {
        curl_easy_getinfo(ctx->curl, CURLINFO_RESPONSE_CODE, &ctx->httpCode);
    }

    if (ctx->httpCode != 200)
    {
        ctx->ErrorJSON.append(ptr, totalBytes);
        return totalBytes;
    }

    ctx->Out->write(ptr, totalBytes);
    return ctx->Out->good() ? totalBytes : 0;
}

// Prefer to use wildcards to match 'prefix*suffix' as regex. This function is AI !
_STD regex WildcardToRegex(const _STD string& mask)
{
    _STD string pattern = "^";
    for (char c : mask)
    {
        switch (c)
        {
            case '*': pattern += ".*"; break;
            case '?': pattern += ".";  break;
            case '.': case '+': case '(': case ')': case '[': case ']':
            case '{': case '}': case '^': case '$': case '|': case '\\':
                pattern += '\\';
                pattern += c;
                break;
            default:
                pattern += c;
        }
    }
    pattern += "$";
    return _STD regex(pattern, _STD regex::icase);
}

// This function is AI !
bool _IsAtlassianCloud(const _STD string& uri)
{
    static const _STD regex pattern(R"(^https?://(?:[^/?#@]+@)?[a-zA-Z0-9-]+(?:\.[a-zA-Z0-9-]+)*\.atlassian\.net(?::\d+)?(?:[/?#].*|$))", _STD regex::icase);
    return _STD regex_match(uri, pattern);
}

static void _ApplyJiraAuthHeaders(CURL* curl, const _STD string& auth, bool isCloud)
{
    if (isCloud)
    {
        // basic auth
        _STD string userpwd = auth;
        curl_easy_setopt(curl, CURLOPT_HTTPAUTH, CURLAUTH_BASIC);
        curl_easy_setopt(curl, CURLOPT_USERPWD, userpwd.c_str());
    }
    else
    {
        // personal access token
        struct curl_slist* headers = nullptr;
        _STD string authHeader = "Authorization: Bearer " + auth;
        headers = curl_slist_append(headers, authHeader.c_str());
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    }
}

bool SaveSync::AsyncJobs::GetJiraAttachment(const _STD string& contentURI,
                                            const _STD string& oauth, const _STD string& dest)
{
    const bool bIsCloud = _IsAtlassianCloud(contentURI);
    CURL* curl = curl_easy_init();
    if (!curl) return false;

    _STD ofstream outFile(dest, _STD ios::binary);
    if (!outFile.is_open())
    {
        curl_easy_cleanup(curl);
        return false;
    }
    
    _JiraDownloadContext ctx{ curl, &outFile };

    curl_easy_setopt(curl, CURLOPT_URL, contentURI.c_str());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, &_WriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ctx);
    _ApplyJiraAuthHeaders(curl, oauth, bIsCloud);

    CURLcode res = curl_easy_perform(curl);
    long httpCode = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);

    outFile.close();
    
    if(httpCode != 200)
    {
        try
        {
            const auto data = nlohmann::json::parse(ctx.ErrorJSON);
            if(data.contains("error"))
            {
                const auto err = data["error"];
                if(err.is_string())
                {
                    _STD cerr << "- Could not perform GetJiraIssueAttachment, Atlassian response:\n";
                    _STD cerr << "-\t " << err.get<_STD string>() << "\n";
                }
            }
            
        }
        catch (const _STD runtime_error& e)
        {
            _STD cerr << "- Jira reponse JSON parse error at " << e.what() << "\n";
        }
    }
    
    curl_easy_cleanup(curl);
    return (res == CURLE_OK && httpCode == 200);
}

bool SaveSync::AsyncJobs::GetJiraIssue(const _STD string& _base, const _STD string& issueID,
                                       const _STD string& oauth, SaveSync::JiraIssue& issue)
{
    // locals
    const bool bIsCloud = _IsAtlassianCloud(_base);
    _STD string baseURL;
    _STD string jsonResponse;
    
    // input clense
    size_t last = _base.find_last_not_of("/\\");
    if (last != std::string::npos)
    {
        baseURL = _STD string(_base).erase(last + 1);
    }
    else
    {
        baseURL = _base;
    }
    
    const _STD string endpoint = baseURL + "/rest/api/2/issue/" + issueID + "";
    
    // curl init
    curl_global_init(CURL_GLOBAL_DEFAULT);
    CURL* curl = curl_easy_init();
    curl_easy_setopt(curl, CURLOPT_URL, endpoint.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, _WriteToString);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &jsonResponse);
    struct _cleanup_t { ~_cleanup_t() { curl_global_cleanup(); } } _cleanup{};
    
    // headers
    _ApplyJiraAuthHeaders(curl, oauth, bIsCloud);
    
    // post
    CURLcode res = curl_easy_perform(curl);
    curl_easy_cleanup(curl);
    if (res != CURLE_OK)
    {
        _STD cerr << "SaveSyna Jira API request failed [" << endpoint << "]: " << curl_easy_strerror(res) << "\n";
        return false;
    }

    try
    {
        
        const auto data = nlohmann::json::parse(jsonResponse);
        if(data.contains("errorMessages"))
        {
            const auto errorMessages = data["errorMessages"];
            if(errorMessages.is_array() && errorMessages.size() > 0)
            {
                _STD cerr << "- Could not perform GetJiraIssue, Atlassian responses:\n";
                for(const auto& errMsg: errorMessages)
                {
                    _STD cerr << "-\t " << errMsg.get<_STD string>() << "\n";
                }
                _STD cerr << "- Please check the auth token is valid, hasn't expired and the issue ID '" << issueID << " exists\n";
                return false;
            }
        }
        const auto attachments = data["fields"].value("attachment", nlohmann::json::array());
        
        // convert json to struct
        issue.Key = data.value("key", "");
        issue.Title = data["fields"].value("summary", "");
        issue.Description = data["fields"].value("description", "");
        issue.UpdatedISO = data["fields"].value("updated", "");
        issue.CreatedISO = data["fields"].value("created", "");
        for(const auto& attachmentJson: attachments)
        {
            issue.Attachments.emplace_back();
            auto& attachment = issue.Attachments.back();
            attachment.Name = attachmentJson.value("filename", "");
            attachment.ID = attachmentJson.value("id", "");
            attachment.User = attachmentJson["author"].value("displayName", "");
            attachment.CreatedISO = attachmentJson.value("created", "");
            attachment.MimeType = attachmentJson.value("mimeType", "");
            attachment._ContentURI = attachmentJson.value("content", "");
            attachment.Size = attachmentJson.value<uint64_t>("size", 0);
        }
        
    }
    catch (const _STD runtime_error& e)
    {
        _STD cerr << "- Jira reponse JSON parse error at " << e.what() << "\n";
        return false;
    }
    
    return true;
}
