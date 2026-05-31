// src/cli/main.cc
// ygcs-cli — C++ command-line client for the ygcs GCS emulator.

#include "commands/commands.h"
#include "http/http_client.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

// ─────────────────────────────────────────────────────────────────────────────
// Usage Help
// ─────────────────────────────────────────────────────────────────────────────

static void printUsage(const char *programName)
{
    std::cout
        << "Usage: " << programName
        << " [--host H] [--port P] [--project ID] <command> <resource> [args…]\n\n"
           "Flags (env: FAKE_GCS_HOST / FAKE_GCS_PORT / GOOGLE_CLOUD_PROJECT):\n"
           "  --host HOST       Server host (default: localhost)\n"
           "  --port PORT       Server port (default: 4443)\n"
           "  --project ID      Project ID  (default: local-emulator)\n\n"
           "Commands:\n"
           "  config show\n"
           "  status project\n\n"
           "  list    buckets\n"
           "  create  bucket  <name>\n"
           "  create  buckets <n1> [n2] …\n"
           "  delete  bucket  <name> [--force]\n"
           "  clear   buckets [--force]\n\n"
           "  list    objects  <bucket> [--prefix p]\n"
           "  upload  object   <bucket> <local_file> <dest_path>\n"
           "  download object  <bucket> <remote_path> [--out DIR]\n"
           "  delete  object   <bucket> <remote_path>\n\n"
           "  create  folder   <bucket> <path>\n"
           "  list    folders  <bucket> [--prefix p]\n\n"
           "  run     script   <file> [--dry-run]\n\n"
           "Examples:\n"
           "  "
        << programName << " status project\n"
                          "  "
        << programName << " create buckets bucket-a bucket-b\n"
                          "  "
        << programName << " upload object bucket-a ./data.json folder/data.json\n"
                          "  "
        << programName << " list objects bucket-a --prefix folder/\n"
                          "  "
        << programName << " run script seed.txt\n";
}

// ─────────────────────────────────────────────────────────────────────────────
// main Entry Point
// ─────────────────────────────────────────────────────────────────────────────

int main(int argc, char *argv[])
{
    cli::Config config;

    // Load environment variables if available
    if (const char *hostEnv = std::getenv("FAKE_GCS_HOST"))
    {
        config.host = hostEnv;
    }
    if (const char *portEnv = std::getenv("FAKE_GCS_PORT"))
    {
        config.port = std::stoi(portEnv);
    }
    if (const char *projEnv = std::getenv("GOOGLE_CLOUD_PROJECT"))
    {
        config.project = projEnv;
    }

    std::vector<std::string> positionalArgs;
    for (int i = 1; i < argc; ++i)
    {
        const std::string arg(argv[i]);
        if ((arg == "--host" || arg == "-host") && i + 1 < argc)
        {
            config.host = argv[++i];
        }
        else if ((arg == "--port" || arg == "-port") && i + 1 < argc)
        {
            config.port = std::stoi(argv[++i]);
        }
        else if ((arg == "--project" || arg == "-project") && i + 1 < argc)
        {
            config.project = argv[++i];
        }
        else if (arg == "--help" || arg == "-h")
        {
            printUsage(argv[0]);
            return 0;
        }
        else
        {
            positionalArgs.push_back(arg);
        }
    }

    // Default to TUI mode if no positional arguments or just 'tui' is passed
    if (positionalArgs.empty())
    {
        return cli::runTui(config);
    }
    if (positionalArgs.size() == 1 && positionalArgs[0] == "tui")
    {
        return cli::runTui(config);
    }

    // Otherwise dispatch command
    return cli::dispatch(config, positionalArgs);
}
