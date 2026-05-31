#include "commands.h"
#include "../utils/url_utils.h"
#include "../utils/json_utils.h"
#include "../http/http_client.h"

#include <json/json.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>

namespace fs = std::filesystem;

namespace cli
{

    // ─────────────────────────────────────────────────────────────────────────────
    // Helpers
    // ─────────────────────────────────────────────────────────────────────────────

    static void printError(const Response &response, const std::string &context)
    {
        if (response.status == -1)
        {
            std::cerr << "✗ " << context << ": " << response.body << "\n";
            return;
        }
        const auto value = parseJson(response.body);
        std::string msg = value["error"]["message"].asString();
        if (msg.empty())
        {
            msg = response.body;
        }
        std::cerr << "✗ " << context << " (HTTP " << response.status << "): " << msg << "\n";
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // Command Handlers: Config & Server Status
    // ─────────────────────────────────────────────────────────────────────────────

    static int cmdConfigShow(const Config &config)
    {
        std::cout << "Host:    " << config.host << "\n"
                  << "Port:    " << config.port << "\n"
                  << "Project: " << config.project << "\n"
                  << "URL:     http://" << config.host << ":" << config.port << "\n";
        return 0;
    }

    static int cmdStatusProject(const Config &config)
    {
        auto response = httpGet(config, "/_internal/healthcheck");
        if (response.ok())
        {
            std::cout << "✓ Server healthy at http://" << config.host << ":" << config.port << "\n";
            return 0;
        }
        printError(response, "status project");
        return 1;
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // Command Handlers: Buckets
    // ─────────────────────────────────────────────────────────────────────────────

    static int cmdListBuckets(const Config &config)
    {
        auto response = httpGet(config, "/storage/v1/b?project=" + urlEnc(config.project));
        if (!response.ok())
        {
            printError(response, "list buckets");
            return 1;
        }
        const auto value = parseJson(response.body);
        const auto &items = value["items"];
        if (items.isNull() || items.empty())
        {
            std::cout << "(no buckets)\n";
            return 0;
        }
        for (const auto &b : items)
        {
            std::cout << b["name"].asString() << "\n";
        }
        return 0;
    }

    static int cmdCreateBucket(const Config &config, const std::string &name)
    {
        Json::Value body;
        body["name"] = name;
        Json::StreamWriterBuilder wb;
        auto response = httpPost(config, "/storage/v1/b?project=" + urlEnc(config.project), Json::writeString(wb, body));
        if (response.ok())
        {
            std::cout << "✓ Created bucket: " << name << "\n";
            return 0;
        }
        printError(response, "create bucket " + name);
        return 1;
    }

    static int cmdDeleteBucket(const Config &config, const std::string &name, bool force)
    {
        if (!force)
        {
            std::cout << "Delete bucket '" << name << "'? [y/N] " << std::flush;
            std::string ans;
            std::getline(std::cin, ans);
            if (ans != "y" && ans != "Y")
            {
                std::cout << "Aborted.\n";
                return 0;
            }
        }
        auto response = httpDelete(config, "/storage/v1/b/" + urlEnc(name));
        if (response.ok() || response.status == 204)
        {
            std::cout << "✓ Deleted bucket: " << name << "\n";
            return 0;
        }
        printError(response, "delete bucket " + name);
        return 1;
    }

    static int cmdClearBuckets(const Config &config, bool force)
    {
        if (!force)
        {
            std::cout << "Delete ALL buckets? [y/N] " << std::flush;
            std::string ans;
            std::getline(std::cin, ans);
            if (ans != "y" && ans != "Y")
            {
                std::cout << "Aborted.\n";
                return 0;
            }
        }
        auto response = httpPost(config, "/_internal/delete_all");
        if (response.ok())
        {
            std::cout << "✓ All buckets cleared.\n";
            return 0;
        }
        printError(response, "clear buckets");
        return 1;
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // Command Handlers: Objects & Folders
    // ─────────────────────────────────────────────────────────────────────────────

    static int cmdListObjects(const Config &config, const std::string &bucket, const std::string &prefix = "")
    {
        std::string path = "/storage/v1/b/" + urlEnc(bucket) + "/o";
        if (!prefix.empty())
        {
            path += "?prefix=" + urlEnc(prefix);
        }
        auto response = httpGet(config, path);
        if (!response.ok())
        {
            printError(response, "list objects");
            return 1;
        }
        const auto value = parseJson(response.body);
        const auto &items = value["items"];
        if (items.isNull() || items.empty())
        {
            std::cout << "(no objects)\n";
            return 0;
        }
        for (const auto &obj : items)
        {
            std::cout << obj["name"].asString() << "\t"
                      << obj["size"].asString() << "\t"
                      << obj["updated"].asString() << "\n";
        }
        return 0;
    }

    static int cmdCreateFolder(const Config &config, const std::string &bucket, std::string folder)
    {
        if (folder.empty() || folder.back() != '/')
        {
            folder += '/';
        }
        const std::string path = "/upload/storage/v1/b/" + urlEnc(bucket) + "/o?uploadType=media&name=" + urlEnc(folder);
        auto response = httpPost(config, path, "", "application/x-directory");
        if (response.ok())
        {
            std::cout << "✓ Created folder: " << folder << "\n";
            return 0;
        }
        printError(response, "create folder " + folder);
        return 1;
    }

    static int cmdListFolders(const Config &config, const std::string &bucket, const std::string &prefix = "")
    {
        std::string path = "/storage/v1/b/" + urlEnc(bucket) + "/o";
        if (!prefix.empty())
        {
            path += "?prefix=" + urlEnc(prefix);
        }
        auto response = httpGet(config, path);
        if (!response.ok())
        {
            printError(response, "list folders");
            return 1;
        }
        const auto value = parseJson(response.body);
        bool found = false;
        const auto &items = value["items"];
        if (!items.isNull())
        {
            for (const auto &obj : items)
            {
                const std::string nm = obj["name"].asString();
                if (!nm.empty() && nm.back() == '/')
                {
                    std::cout << nm << "\n";
                    found = true;
                }
            }
        }
        if (!found)
        {
            std::cout << "(no folders)\n";
        }
        return 0;
    }

    static int cmdUploadObject(const Config &config, const std::string &bucket,
                               const std::string &localFile, const std::string &destPath)
    {
        if (!fs::exists(localFile))
        {
            std::cerr << "✗ File not found: " << localFile << "\n";
            return 1;
        }
        const std::string path = "/upload/storage/v1/b/" + urlEnc(bucket) + "/o?uploadType=media&name=" + urlEnc(destPath);
        auto response = postFilePath(config.host, config.port, path, localFile);
        if (response.ok())
        {
            std::cout << "✓ Uploaded: " << localFile << " → " << bucket << "/" << destPath << "\n";
            return 0;
        }
        printError(response, "upload object");
        return 1;
    }

    static int cmdDownloadObject(const Config &config, const std::string &bucket,
                                 const std::string &remotePath, const std::string &outDir)
    {
        fs::path dir = outDir.empty() ? "." : outDir;
        if (!fs::exists(dir))
        {
            fs::create_directories(dir);
        }
        const fs::path outFile = dir / fs::path(remotePath).filename();
        const std::string path = "/download/storage/v1/b/" + urlEnc(bucket) + "/o/" + urlEncPath(remotePath);
        const std::string outStr = outFile.string();
        auto response = httpGet(config, path, &outStr);
        if (response.ok())
        {
            std::cout << "✓ Downloaded: " << bucket << "/" << remotePath
                      << " → " << outFile.string() << "\n";
            return 0;
        }
        fs::remove(outFile);
        printError(response, "download object");
        return 1;
    }

    static int cmdDeleteObject(const Config &config, const std::string &bucket, const std::string &remotePath)
    {
        const std::string path = "/storage/v1/b/" + urlEnc(bucket) + "/o/" + urlEncPath(remotePath);
        auto response = httpDelete(config, path);
        if (response.ok() || response.status == 204)
        {
            std::cout << "✓ Deleted: " << bucket << "/" << remotePath << "\n";
            return 0;
        }
        printError(response, "delete object");
        return 1;
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // Scripts
    // ─────────────────────────────────────────────────────────────────────────────

    static int cmdRunScript(const Config &config, const std::string &scriptPath, bool dryRun)
    {
        std::ifstream f(scriptPath);
        if (!f.is_open())
        {
            std::cerr << "✗ Cannot open script: " << scriptPath << "\n";
            return 1;
        }
        int exitCode = 0;
        int lineNo = 0;
        std::string line;
        while (std::getline(f, line))
        {
            ++lineNo;
            const auto s = line.find_first_not_of(" \t");
            if (s == std::string::npos)
            {
                continue;
            }
            line = line.substr(s);
            if (line.empty() || line[0] == '#')
            {
                continue;
            }

            std::istringstream ss(line);
            std::vector<std::string> tokens;
            std::string tok;
            while (ss >> tok)
            {
                tokens.push_back(tok);
            }
            if (tokens.empty())
            {
                continue;
            }

            const std::string exe = fs::path(tokens[0]).filename().string();
            if (exe == "ygcs" || exe == "ygcs-cli")
            {
                tokens.erase(tokens.begin());
            }
            if (tokens.empty())
            {
                continue;
            }

            if (dryRun)
            {
                std::cout << "[dry-run]";
                for (const auto &t : tokens)
                {
                    std::cout << " " << t;
                }
                std::cout << "\n";
            }
            else
            {
                const int rc = dispatch(config, tokens);
                if (rc != 0)
                {
                    std::cerr << "  (script line " << lineNo << " failed)\n";
                    exitCode = rc;
                }
            }
        }
        return exitCode;
    }

    // ─────────────────────────────────────────────────────────────────────────────
    // Dispatcher
    // ─────────────────────────────────────────────────────────────────────────────

    int dispatch(const Config &config, const std::vector<std::string> &args)
    {
        if (args.size() < 2)
        {
            std::cerr << "✗ Expected <command> <resource>\n";
            return 1;
        }

        const auto &cmd = args[0];
        const auto &res = args[1];

        auto flag = [&](const std::string &name)
        {
            return std::find(args.begin(), args.end(), name) != args.end();
        };
        auto flagVal = [&](const std::string &name) -> std::string
        {
            for (std::size_t i = 0; i + 1 < args.size(); ++i)
            {
                if (args[i] == name)
                {
                    return args[i + 1];
                }
            }
            return {};
        };

        if (cmd == "config" && res == "show")
        {
            return cmdConfigShow(config);
        }
        if (cmd == "status" && res == "project")
        {
            return cmdStatusProject(config);
        }

        if (cmd == "list" && res == "buckets")
        {
            return cmdListBuckets(config);
        }
        if (cmd == "create" && res == "bucket")
        {
            if (args.size() < 3)
            {
                std::cerr << "Usage: create bucket <name>\n";
                return 1;
            }
            return cmdCreateBucket(config, args[2]);
        }
        if (cmd == "create" && res == "buckets")
        {
            if (args.size() < 3)
            {
                std::cerr << "Usage: create buckets <n1> [n2]…\n";
                return 1;
            }
            int rc = 0;
            for (std::size_t i = 2; i < args.size(); ++i)
            {
                rc |= cmdCreateBucket(config, args[i]);
            }
            return rc;
        }
        if (cmd == "delete" && res == "bucket")
        {
            if (args.size() < 3)
            {
                std::cerr << "Usage: delete bucket <name> [--force]\n";
                return 1;
            }
            return cmdDeleteBucket(config, args[2], flag("--force"));
        }
        if (cmd == "clear" && res == "buckets")
        {
            return cmdClearBuckets(config, flag("--force"));
        }

        if (cmd == "list" && res == "objects")
        {
            if (args.size() < 3)
            {
                std::cerr << "Usage: list objects <bucket> [--prefix p]\n";
                return 1;
            }
            return cmdListObjects(config, args[2], flagVal("--prefix"));
        }
        if (cmd == "upload" && res == "object")
        {
            if (args.size() < 5)
            {
                std::cerr << "Usage: upload object <bucket> <local> <dest>\n";
                return 1;
            }
            return cmdUploadObject(config, args[2], args[3], args[4]);
        }
        if (cmd == "download" && res == "object")
        {
            if (args.size() < 4)
            {
                std::cerr << "Usage: download object <bucket> <remote> [--out DIR]\n";
                return 1;
            }
            return cmdDownloadObject(config, args[2], args[3], flagVal("--out"));
        }
        if (cmd == "delete" && res == "object")
        {
            if (args.size() < 4)
            {
                std::cerr << "Usage: delete object <bucket> <remote>\n";
                return 1;
            }
            return cmdDeleteObject(config, args[2], args[3]);
        }

        if (cmd == "create" && res == "folder")
        {
            if (args.size() < 4)
            {
                std::cerr << "Usage: create folder <bucket> <path>\n";
                return 1;
            }
            return cmdCreateFolder(config, args[2], args[3]);
        }
        if (cmd == "list" && res == "folders")
        {
            if (args.size() < 3)
            {
                std::cerr << "Usage: list folders <bucket> [--prefix p]\n";
                return 1;
            }
            return cmdListFolders(config, args[2], flagVal("--prefix"));
        }

        if (cmd == "run" && res == "script")
        {
            if (args.size() < 3)
            {
                std::cerr << "Usage: run script <file> [--dry-run]\n";
                return 1;
            }
            return cmdRunScript(config, args[2], flag("--dry-run"));
        }

        std::cerr << "✗ Unknown command: " << cmd << " " << res << "\n";
        return 1;
    }

} // namespace cli
