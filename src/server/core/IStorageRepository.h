#pragma once
// Abstract storage repository interface.
// Depends only on domain entities/errors – no framework or infrastructure details.

#include "entities.h"
#include "errors.h"

#include <string>
#include <vector>

namespace domain
{

    class IStorageRepository
    {
    public:
        virtual ~IStorageRepository() = default;

        // ── Bucket operations ──────────────────────────────────────────────────
        virtual Result<Bucket> createBucket(const std::string &name,
                                            const BucketAttrs &attrs) = 0;
        virtual Result<std::vector<Bucket>> listBuckets() = 0;
        virtual Result<Bucket> getBucket(const std::string &name) = 0;
        virtual Result<Bucket> updateBucket(const std::string &name,
                                            const BucketAttrs &attrs) = 0;
        virtual VoidResult deleteBucket(const std::string &name) = 0;

        // ── Object operations ──────────────────────────────────────────────────
        virtual Result<Object> createObject(Object obj) = 0;
        virtual Result<std::vector<ObjectAttrs>> listObjects(const std::string &bucket,
                                                             const std::string &prefix = {},
                                                             bool versions = false) = 0;
        virtual Result<Object> getObject(const std::string &bucket,
                                         const std::string &name) = 0;
        virtual Result<Object> getObjectWithGeneration(const std::string &bucket,
                                                       const std::string &name,
                                                       int64_t generation) = 0;
        virtual VoidResult deleteObject(const std::string &bucket,
                                        const std::string &name) = 0;
        virtual Result<Object> patchObject(const std::string &bucket,
                                           const std::string &name,
                                           const ObjectAttrs &patch) = 0;
        virtual Result<Object> updateObject(const std::string &bucket,
                                            const std::string &name,
                                            const ObjectAttrs &attrs) = 0;
        virtual Result<Object> composeObjects(const std::string &bucket,
                                              const std::vector<std::string> &sources,
                                              const std::string &destName,
                                              const std::string &contentType) = 0;
        virtual VoidResult deleteAllFiles() = 0;
    };

} // namespace domain
