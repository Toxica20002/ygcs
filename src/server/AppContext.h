#pragma once
#include "core/IStorageRepository.h"
#include "services/BucketUseCases.h"
#include "services/ObjectUseCases.h"
#include "services/UploadUseCases.h"

#include <memory>
#include <string>

struct AppContext
{
    std::shared_ptr<domain::IStorageRepository> repo;
    std::shared_ptr<usecases::BucketUseCases> buckets;
    std::shared_ptr<usecases::ObjectUseCases> objects;
    std::shared_ptr<usecases::UploadUseCases> uploads;

    std::string serverURL;
    std::string bucketsLocation;

    static AppContext &instance()
    {
        static AppContext ctx;
        return ctx;
    }

private:
    AppContext() = default;
};
