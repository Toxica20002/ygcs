// fake-gcs-server – C++ / Drogon port
// Provides a fake Google Cloud Storage API emulator.

#include <drogon/drogon.h>

#include "AppContext.h"
#include "repositories/MemoryStorageRepository.h"

#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>

// ---------------------------------------------------------------------------
// CLI argument parsing helpers
// ---------------------------------------------------------------------------
static std::string getArg(int argc, char *argv[], const char *flag,
                          const char *envVar, const std::string &defaultVal)
{
    for (int i = 1; i < argc - 1; ++i)
    {
        if (std::strcmp(argv[i], flag) == 0)
            return argv[i + 1];
    }
    if (envVar)
    {
        const char *env = std::getenv(envVar);
        if (env && *env)
            return env;
    }
    return defaultVal;
}

int main(int argc, char *argv[])
{
    const std::string scheme = getArg(argc, argv, "-scheme", "FAKE_GCS_SCHEME", "http");
    const std::string host = getArg(argc, argv, "-host", "FAKE_GCS_HOST", "0.0.0.0");
    const std::string portStr = getArg(argc, argv, "-port", "FAKE_GCS_PORT", "4443");
    const std::string location = getArg(argc, argv, "-location", "FAKE_GCS_LOCATION", "US-CENTRAL1");

    const uint16_t port = static_cast<uint16_t>(std::stoi(portStr));

    // ---------- wire up Clean Architecture layers ---------------------------
    auto repo = std::make_shared<infrastructure::MemoryStorageRepository>();

    auto &ctx = AppContext::instance();
    ctx.repo = repo;
    ctx.buckets = std::make_shared<usecases::BucketUseCases>(repo);
    ctx.objects = std::make_shared<usecases::ObjectUseCases>(repo);
    ctx.uploads = std::make_shared<usecases::UploadUseCases>(repo);
    ctx.serverURL = scheme + "://" + host + ":" + portStr;
    ctx.bucketsLocation = location;

    std::cout << "[ygcs] Starting fake-gcs-server on "
              << scheme << "://" << host << ":" << port << std::endl;

    // ---------- Drogon app setup --------------------------------------------
    drogon::app()
        .addListener(host, port)
        .setThreadNum(4)
        .registerPreSendingAdvice([](const drogon::HttpRequestPtr &req,
                                     const drogon::HttpResponsePtr &resp)
                                  {
            resp->addHeader("Access-Control-Allow-Origin", "*");
            resp->addHeader("Access-Control-Allow-Methods",
                            "GET, HEAD, POST, PUT, PATCH, DELETE, OPTIONS");
            resp->addHeader("Access-Control-Allow-Headers",
                            "Content-Type, Content-Encoding, Range, Content-Range, Authorization");
            resp->addHeader("Access-Control-Expose-Headers", "Location"); })
        .run();

    return 0;
}
