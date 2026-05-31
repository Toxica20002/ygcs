#pragma once
// Infrastructure: in-memory implementation of domain::IStorageRepository.
// This is the only file in infrastructure/ that is allowed to know about
// memory layout, locks, and checksums.

#include "../core/IStorageRepository.h"
#include <shared_mutex>
#include <unordered_map>

namespace infrastructure
{

    class MemoryStorageRepository final : public domain::IStorageRepository
    {
    public:
        MemoryStorageRepository() = default;

        // ── Bucket ───────────────────────────────────────────────────────────────
        domain::Result<domain::Bucket> createBucket(const std::string &name,
                                                    const domain::BucketAttrs &attrs) override;
        domain::Result<std::vector<domain::Bucket>> listBuckets() override;
        domain::Result<domain::Bucket> getBucket(const std::string &name) override;
        domain::Result<domain::Bucket> updateBucket(const std::string &name,
                                                    const domain::BucketAttrs &attrs) override;
        domain::VoidResult deleteBucket(const std::string &name) override;

        // ── Object ───────────────────────────────────────────────────────────────
        domain::Result<domain::Object> createObject(domain::Object obj) override;
        domain::Result<std::vector<domain::ObjectAttrs>> listObjects(const std::string &bucket,
                                                                     const std::string &prefix,
                                                                     bool versions) override;
        domain::Result<domain::Object> getObject(const std::string &bucket,
                                                 const std::string &name) override;
        domain::Result<domain::Object> getObjectWithGeneration(const std::string &bucket,
                                                               const std::string &name,
                                                               int64_t generation) override;
        domain::VoidResult deleteObject(const std::string &bucket,
                                        const std::string &name) override;
        domain::Result<domain::Object> patchObject(const std::string &bucket,
                                                   const std::string &name,
                                                   const domain::ObjectAttrs &patch) override;
        domain::Result<domain::Object> updateObject(const std::string &bucket,
                                                    const std::string &name,
                                                    const domain::ObjectAttrs &attrs) override;
        domain::Result<domain::Object> composeObjects(const std::string &bucket,
                                                      const std::vector<std::string> &sources,
                                                      const std::string &destName,
                                                      const std::string &contentType) override;
        domain::VoidResult deleteAllFiles() override;

    private:
        struct BucketData
        {
            domain::Bucket bucket;
            std::vector<domain::Object> activeObjects;
            std::vector<domain::Object> archivedObjects;
        };

        std::unordered_map<std::string, BucketData> buckets_;
        mutable std::shared_mutex mtx_;

        static int findObject(const std::vector<domain::Object> &objects,
                              const std::string &name,
                              int64_t generation = 0);
        static void addObject(BucketData &bd, domain::Object obj);
        static int64_t newGeneration();
    };

} // namespace infrastructure
