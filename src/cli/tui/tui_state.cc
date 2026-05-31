#include "tui_state.h"
#include "../utils/url_utils.h"
#include "../utils/json_utils.h"
#include "../http/http_client.h"

#include <json/json.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace cli
{

    namespace
    {

        std::string formatBytes(double bytes)
        {
            if (bytes < 0)
                return "-";
            const char *suffixes[] = {"B", "KB", "MB", "GB", "TB"};
            int s = 0;
            while (bytes >= 1024 && s < 4)
            {
                bytes /= 1024;
                s++;
            }
            std::stringstream ss;
            if (s == 0)
            {
                ss << (int)bytes << " " << suffixes[s];
            }
            else
            {
                ss << std::fixed << std::setprecision(1) << bytes << " " << suffixes[s];
            }
            return ss.str();
        }

    } // namespace

    void TuiState::checkHealth()
    {
        auto r = httpGet(config, "/_internal/healthcheck");
        if (r.ok())
        {
            serverHealth = "✓ Healthy";
            isHealthy = true;
        }
        else
        {
            serverHealth = "✗ Offline / Error (HTTP " + std::to_string(r.status) + ")";
            isHealthy = false;
        }
    }

    void TuiState::refreshBuckets()
    {
        bucketNames.clear();
        bucketDisplayNames.clear();
        selectedBucketIdx = 0;
        auto r = httpGet(config, "/storage/v1/b?project=" + urlEnc(config.project));
        if (!r.ok())
        {
            statusMsg = "Error fetching buckets: HTTP " + std::to_string(r.status);
            isErrorStatus = true;
            return;
        }
        const auto v = parseJson(r.body);
        const auto &items = v["items"];
        if (!items.isNull() && !items.empty())
        {
            for (const auto &b : items)
            {
                std::string name = b["name"].asString();
                bucketNames.push_back(name);
                bucketDisplayNames.push_back(" 🪣   " + name);
            }
        }
        statusMsg = "Bucket list refreshed. Found " + std::to_string(bucketNames.size()) + " buckets.";
        isErrorStatus = false;

        // Auto-select the first bucket if none selected
        if (!bucketNames.empty() && currentBucketName.empty())
        {
            currentBucketName = bucketNames[0];
        }
    }

    void TuiState::refreshObjects()
    {
        objects.clear();
        selectedObjectIdx = 0;
        objectDisplayNames.clear();
        if (currentBucketName.empty())
        {
            statusMsg = "No bucket selected.";
            isErrorStatus = true;
            return;
        }
        std::string path = "/storage/v1/b/" + urlEnc(currentBucketName) + "/o";
        if (!prefixInput.empty())
        {
            path += "?prefix=" + urlEnc(prefixInput);
        }
        auto r = httpGet(config, path);
        if (!r.ok())
        {
            statusMsg = "Error fetching objects for bucket '" + currentBucketName + "': HTTP " + std::to_string(r.status);
            isErrorStatus = true;
            return;
        }
        const auto v = parseJson(r.body);
        const auto &items = v["items"];
        if (!items.isNull() && !items.empty())
        {
            for (const auto &obj : items)
            {
                ObjectInfo oi;
                oi.name = obj["name"].asString();
                oi.size = obj["size"].asString();
                oi.updated = obj["updated"].asString();
                objects.push_back(oi);

                // Format a nice display row with padded columns
                bool is_folder = (!oi.name.empty() && oi.name.back() == '/');
                std::string icon = is_folder ? "📁" : "📄";
                std::string name_col = oi.name;
                if (name_col.size() > 36)
                {
                    name_col = name_col.substr(0, 33) + "...";
                }
                std::string display_name = icon + " " + name_col;

                std::string size_col;
                std::string updated_col = "-";
                if (is_folder)
                {
                    size_col = "Folder";
                }
                else
                {
                    try
                    {
                        double bytes = std::stod(oi.size);
                        size_col = formatBytes(bytes);
                    }
                    catch (...)
                    {
                        size_col = oi.size + " B";
                    }

                    updated_col = oi.updated;
                    size_t t_pos = updated_col.find('T');
                    if (t_pos != std::string::npos)
                    {
                        updated_col[t_pos] = ' ';
                    }
                    size_t dot_pos = updated_col.find('.');
                    if (dot_pos != std::string::npos)
                    {
                        updated_col = updated_col.substr(0, dot_pos);
                    }
                    else
                    {
                        size_t z_pos = updated_col.find('Z');
                        if (z_pos != std::string::npos)
                        {
                            updated_col = updated_col.substr(0, z_pos);
                        }
                    }
                }

                std::stringstream ss;
                ss << " " << std::left << std::setw(40) << display_name
                   << " │ " << std::left << std::setw(12) << size_col
                   << " │ " << updated_col;
                objectDisplayNames.push_back(ss.str());
            }
        }
        statusMsg = "Objects listed for bucket '" + currentBucketName + "'. Found " + std::to_string(objects.size()) + " items.";
        isErrorStatus = false;
    }

    void TuiState::exploreSelectedBucket()
    {
        if (bucketNames.empty() || selectedBucketIdx < 0 || selectedBucketIdx >= (int)bucketNames.size())
        {
            statusMsg = "✗ No bucket selected.";
            isErrorStatus = true;
            return;
        }
        currentBucketName = bucketNames[selectedBucketIdx];
        selectedTab = 1; // Switch to Objects
        refreshObjects();
    }

    void TuiState::deleteSelectedBucket()
    {
        if (bucketNames.empty() || selectedBucketIdx < 0 || selectedBucketIdx >= (int)bucketNames.size())
        {
            statusMsg = "✗ No bucket selected to delete.";
            isErrorStatus = true;
            return;
        }
        std::string bname = bucketNames[selectedBucketIdx];
        auto r = httpDelete(config, "/storage/v1/b/" + urlEnc(bname));
        if (r.ok() || r.status == 204)
        {
            statusMsg = "✓ Deleted bucket: " + bname;
            isErrorStatus = false;
            if (currentBucketName == bname)
            {
                currentBucketName = "";
            }
            refreshBuckets();
        }
        else
        {
            statusMsg = "✗ Failed to delete bucket '" + bname + "' (HTTP " + std::to_string(r.status) + ")";
            isErrorStatus = true;
        }
    }

    void TuiState::clearAllBuckets()
    {
        auto r = httpPost(config, "/_internal/delete_all");
        if (r.ok())
        {
            statusMsg = "✓ All buckets cleared.";
            isErrorStatus = false;
            currentBucketName = "";
            refreshBuckets();
        }
        else
        {
            statusMsg = "✗ Error clearing buckets (HTTP " + std::to_string(r.status) + ")";
            isErrorStatus = true;
        }
    }

    void TuiState::createBucket()
    {
        if (newBucketInput.empty())
        {
            statusMsg = "✗ Error: Bucket name cannot be empty";
            isErrorStatus = true;
            return;
        }
        Json::Value body;
        body["name"] = newBucketInput;
        Json::StreamWriterBuilder wb;
        auto r = httpPost(config, "/storage/v1/b?project=" + urlEnc(config.project), Json::writeString(wb, body));
        if (r.ok())
        {
            statusMsg = "✓ Created bucket: " + newBucketInput;
            isErrorStatus = false;
            newBucketInput = "";
            refreshBuckets();
        }
        else
        {
            statusMsg = "✗ Failed to create bucket '" + newBucketInput + "' (HTTP " + std::to_string(r.status) + ")";
            isErrorStatus = true;
        }
    }

    void TuiState::deleteSelectedObject()
    {
        if (objects.empty() || selectedObjectIdx < 0 || selectedObjectIdx >= (int)objects.size())
        {
            statusMsg = "✗ Error: No object selected to delete";
            isErrorStatus = true;
            return;
        }
        std::string filename = objects[selectedObjectIdx].name;
        const std::string path = "/storage/v1/b/" + urlEnc(currentBucketName) + "/o/" + urlEncPath(filename);
        auto r = httpDelete(config, path);
        if (r.ok() || r.status == 204)
        {
            statusMsg = "✓ Deleted: " + currentBucketName + "/" + filename;
            isErrorStatus = false;
            refreshObjects();
        }
        else
        {
            statusMsg = "✗ Delete failed (HTTP " + std::to_string(r.status) + ")";
            isErrorStatus = true;
        }
    }

    void TuiState::downloadSelectedObject()
    {
        if (objects.empty() || selectedObjectIdx < 0 || selectedObjectIdx >= (int)objects.size())
        {
            statusMsg = "✗ Error: No object selected to download";
            isErrorStatus = true;
            return;
        }
        std::string filename = objects[selectedObjectIdx].name;
        if (!filename.empty() && filename.back() == '/')
        {
            statusMsg = "✗ Cannot download a folder directory directly.";
            isErrorStatus = true;
            return;
        }
        fs::path dir = downloadOutputDirInput.empty() ? "." : downloadOutputDirInput;
        if (!fs::exists(dir))
        {
            fs::create_directories(dir);
        }
        const fs::path outFile = dir / fs::path(filename).filename();
        const std::string path = "/download/storage/v1/b/" + urlEnc(currentBucketName) + "/o/" + urlEncPath(filename);
        const std::string outStr = outFile.string();
        auto r = httpGet(config, path, &outStr);
        if (r.ok())
        {
            statusMsg = "✓ Downloaded " + currentBucketName + "/" + filename + " → " + outFile.string();
            isErrorStatus = false;
        }
        else
        {
            fs::remove(outFile);
            statusMsg = "✗ Download failed (HTTP " + std::to_string(r.status) + ")";
            isErrorStatus = true;
        }
    }

    void TuiState::uploadObject()
    {
        if (uploadLocalPathInput.empty() || uploadDestPathInput.empty())
        {
            statusMsg = "✗ Error: Specify both local file and destination paths";
            isErrorStatus = true;
            return;
        }
        if (!fs::exists(uploadLocalPathInput))
        {
            statusMsg = "✗ Error: Local file not found: " + uploadLocalPathInput;
            isErrorStatus = true;
            return;
        }
        const std::string path = "/upload/storage/v1/b/" + urlEnc(currentBucketName) + "/o?uploadType=media&name=" + urlEnc(uploadDestPathInput);
        auto r = postFilePath(config.host, config.port, path, uploadLocalPathInput);
        if (r.ok())
        {
            statusMsg = "✓ Uploaded: " + uploadLocalPathInput + " → " + currentBucketName + "/" + uploadDestPathInput;
            isErrorStatus = false;
            uploadLocalPathInput = "";
            uploadDestPathInput = "";
            refreshObjects();
        }
        else
        {
            statusMsg = "✗ Upload failed (HTTP " + std::to_string(r.status) + ")";
            isErrorStatus = true;
        }
    }

    void TuiState::createFolder()
    {
        if (newFolderNameInput.empty())
        {
            statusMsg = "✗ Error: Folder name is empty";
            isErrorStatus = true;
            return;
        }
        std::string folder = newFolderNameInput;
        if (folder.back() != '/')
        {
            folder += '/';
        }
        const std::string path = "/upload/storage/v1/b/" + urlEnc(currentBucketName) + "/o?uploadType=media&name=" + urlEnc(folder);
        auto r = httpPost(config, path, "", "application/x-directory");
        if (r.ok())
        {
            statusMsg = "✓ Created virtual folder: " + folder;
            isErrorStatus = false;
            newFolderNameInput = "";
            refreshObjects();
        }
        else
        {
            statusMsg = "✗ Create folder failed (HTTP " + std::to_string(r.status) + ")";
            isErrorStatus = true;
        }
    }

    void TuiState::applyConfig()
    {
        try
        {
            config.host = hostInput;
            config.port = std::stoi(portInput);
            config.project = projectInput;
            checkHealth();
            if (isHealthy)
            {
                statusMsg = "✓ Settings applied. Connection successful!";
                isErrorStatus = false;
                refreshBuckets();
            }
            else
            {
                statusMsg = "✗ Connection failed with new settings.";
                isErrorStatus = true;
            }
        }
        catch (const std::exception &e)
        {
            statusMsg = "✗ Invalid port number!";
            isErrorStatus = true;
        }
    }

} // namespace cli
