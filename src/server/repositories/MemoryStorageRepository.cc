#include "MemoryStorageRepository.h"
#include "../checksum/checksum.h"
#include "../utils/time_helpers.h"

#include <algorithm>
#include <chrono>
#include <mutex>
#include <shared_mutex>

namespace infrastructure
{

    // ── Internal helpers ─────────────────────────────────────────────────────────

    /*static*/ int64_t MemoryStorageRepository::newGeneration()
    {
        return std::chrono::duration_cast<std::chrono::microseconds>(
                   std::chrono::system_clock::now().time_since_epoch())
            .count();
    }

    /*static*/ int MemoryStorageRepository::findObject(const std::vector<domain::Object> &objects,
                                                       const std::string &name,
                                                       int64_t generation)
    {
        for (int i = 0; i < static_cast<int>(objects.size()); ++i)
        {
            if (objects[i].attrs.name != name)
                continue;
            if (generation != 0 && objects[i].attrs.generation != generation)
                continue;
            return i;
        }
        return -1;
    }

    /*static*/ void MemoryStorageRepository::addObject(BucketData &bd, domain::Object obj)
    {
        if (obj.attrs.crc32c.empty())
            obj.attrs.crc32c = checksum::encodedCrc32c(obj.content.data(), obj.content.size());
        if (obj.attrs.md5Hash.empty())
            obj.attrs.md5Hash = checksum::encodedMd5(obj.content.data(), obj.content.size());
        if (obj.attrs.etag.empty())
            obj.attrs.etag = obj.attrs.md5Hash;
        if (obj.attrs.size == 0)
            obj.attrs.size = static_cast<int64_t>(obj.content.size());
        if (obj.attrs.storageClass.empty())
            obj.attrs.storageClass = "STANDARD";
        if (obj.attrs.generation == 0)
            obj.attrs.generation = newGeneration();

        int idx = findObject(bd.activeObjects, obj.attrs.name);
        if (idx >= 0)
        {
            if (bd.bucket.versioningEnabled)
            {
                bd.activeObjects[idx].attrs.deleted = gcs_utils::currentTimestamp();
                bd.archivedObjects.push_back(bd.activeObjects[idx]);
            }
            bd.activeObjects[idx] = std::move(obj);
        }
        else
        {
            bd.activeObjects.push_back(std::move(obj));
        }
    }

    // ── Bucket operations ─────────────────────────────────────────────────────────

    domain::Result<domain::Bucket> MemoryStorageRepository::createBucket(const std::string &name,
                                                                         const domain::BucketAttrs &attrs)
    {
        std::unique_lock lock(mtx_);
        auto it = buckets_.find(name);
        if (it != buckets_.end())
            return domain::Result<domain::Bucket>::failure(domain::StorageError::AlreadyExists);

        domain::Bucket b;
        b.name = name;
        b.versioningEnabled = attrs.versioningEnabled;
        b.defaultEventBasedHold = attrs.defaultEventBasedHold;
        b.timeCreated = std::chrono::system_clock::now();
        buckets_.emplace(name, BucketData{b, {}, {}});
        return domain::Result<domain::Bucket>::success(b);
    }

    domain::Result<std::vector<domain::Bucket>> MemoryStorageRepository::listBuckets()
    {
        std::shared_lock lock(mtx_);
        std::vector<domain::Bucket> out;
        out.reserve(buckets_.size());
        for (const auto &[k, v] : buckets_)
            out.push_back(v.bucket);
        return domain::Result<std::vector<domain::Bucket>>::success(std::move(out));
    }

    domain::Result<domain::Bucket> MemoryStorageRepository::getBucket(const std::string &name)
    {
        std::shared_lock lock(mtx_);
        auto it = buckets_.find(name);
        if (it == buckets_.end())
            return domain::Result<domain::Bucket>::failure(domain::StorageError::BucketNotFound);
        return domain::Result<domain::Bucket>::success(it->second.bucket);
    }

    domain::Result<domain::Bucket> MemoryStorageRepository::updateBucket(const std::string &name,
                                                                         const domain::BucketAttrs &attrs)
    {
        std::unique_lock lock(mtx_);
        auto it = buckets_.find(name);
        if (it == buckets_.end())
            return domain::Result<domain::Bucket>::failure(domain::StorageError::BucketNotFound);
        it->second.bucket.versioningEnabled = attrs.versioningEnabled;
        it->second.bucket.defaultEventBasedHold = attrs.defaultEventBasedHold;
        return domain::Result<domain::Bucket>::success(it->second.bucket);
    }

    domain::VoidResult MemoryStorageRepository::deleteBucket(const std::string &name)
    {
        {
            std::shared_lock lock(mtx_);
            auto it = buckets_.find(name);
            if (it == buckets_.end())
                return domain::VoidResult::failure(domain::StorageError::BucketNotFound);
            if (!it->second.activeObjects.empty())
                return domain::VoidResult::failure(domain::StorageError::BucketNotEmpty);
        }
        std::unique_lock lock(mtx_);
        auto it = buckets_.find(name);
        if (it == buckets_.end())
            return domain::VoidResult::failure(domain::StorageError::BucketNotFound);
        if (!it->second.activeObjects.empty())
            return domain::VoidResult::failure(domain::StorageError::BucketNotEmpty);
        buckets_.erase(it);
        return domain::VoidResult::success();
    }

    // ── Object operations ─────────────────────────────────────────────────────────

    domain::Result<domain::Object> MemoryStorageRepository::createObject(domain::Object obj)
    {
        const std::string ts = gcs_utils::currentTimestamp();
        if (obj.attrs.created.empty())
            obj.attrs.created = ts;
        if (obj.attrs.updated.empty())
            obj.attrs.updated = ts;

        std::unique_lock lock(mtx_);
        auto it = buckets_.find(obj.attrs.bucketName);
        if (it == buckets_.end())
            return domain::Result<domain::Object>::failure(domain::StorageError::BucketNotFound);

        addObject(it->second, obj);
        int idx = findObject(it->second.activeObjects, obj.attrs.name);
        return domain::Result<domain::Object>::success(it->second.activeObjects[idx]);
    }

    domain::Result<std::vector<domain::ObjectAttrs>> MemoryStorageRepository::listObjects(
        const std::string &bucket, const std::string &prefix, bool versions)
    {

        std::shared_lock lock(mtx_);
        auto it = buckets_.find(bucket);
        if (it == buckets_.end())
            return domain::Result<std::vector<domain::ObjectAttrs>>::failure(
                domain::StorageError::BucketNotFound);

        std::vector<domain::ObjectAttrs> out;
        for (const auto &obj : it->second.activeObjects)
        {
            if (prefix.empty() || obj.attrs.name.compare(0, prefix.size(), prefix) == 0)
                out.push_back(obj.attrs);
        }
        if (versions)
        {
            for (const auto &obj : it->second.archivedObjects)
            {
                if (prefix.empty() || obj.attrs.name.compare(0, prefix.size(), prefix) == 0)
                    out.push_back(obj.attrs);
            }
        }
        return domain::Result<std::vector<domain::ObjectAttrs>>::success(std::move(out));
    }

    domain::Result<domain::Object> MemoryStorageRepository::getObject(const std::string &bucket,
                                                                      const std::string &name)
    {
        std::shared_lock lock(mtx_);
        auto it = buckets_.find(bucket);
        if (it == buckets_.end())
            return domain::Result<domain::Object>::failure(domain::StorageError::BucketNotFound);
        int idx = findObject(it->second.activeObjects, name);
        if (idx < 0)
            return domain::Result<domain::Object>::failure(domain::StorageError::ObjectNotFound);
        return domain::Result<domain::Object>::success(it->second.activeObjects[idx]);
    }

    domain::Result<domain::Object> MemoryStorageRepository::getObjectWithGeneration(
        const std::string &bucket, const std::string &name, int64_t generation)
    {

        std::shared_lock lock(mtx_);
        auto it = buckets_.find(bucket);
        if (it == buckets_.end())
            return domain::Result<domain::Object>::failure(domain::StorageError::BucketNotFound);

        int idx = findObject(it->second.activeObjects, name, generation);
        if (idx >= 0)
            return domain::Result<domain::Object>::success(it->second.activeObjects[idx]);
        idx = findObject(it->second.archivedObjects, name, generation);
        if (idx >= 0)
            return domain::Result<domain::Object>::success(it->second.archivedObjects[idx]);
        return domain::Result<domain::Object>::failure(domain::StorageError::ObjectNotFound);
    }

    domain::VoidResult MemoryStorageRepository::deleteObject(const std::string &bucket,
                                                             const std::string &name)
    {
        std::unique_lock lock(mtx_);
        auto it = buckets_.find(bucket);
        if (it == buckets_.end())
            return domain::VoidResult::failure(domain::StorageError::BucketNotFound);
        int idx = findObject(it->second.activeObjects, name);
        if (idx < 0)
            return domain::VoidResult::failure(domain::StorageError::ObjectNotFound);
        if (it->second.bucket.versioningEnabled)
        {
            it->second.activeObjects[idx].attrs.deleted = gcs_utils::currentTimestamp();
            it->second.archivedObjects.push_back(it->second.activeObjects[idx]);
        }
        it->second.activeObjects.erase(it->second.activeObjects.begin() + idx);
        return domain::VoidResult::success();
    }

    domain::Result<domain::Object> MemoryStorageRepository::patchObject(const std::string &bucket,
                                                                        const std::string &name,
                                                                        const domain::ObjectAttrs &patch)
    {
        std::unique_lock lock(mtx_);
        auto it = buckets_.find(bucket);
        if (it == buckets_.end())
            return domain::Result<domain::Object>::failure(domain::StorageError::BucketNotFound);
        int idx = findObject(it->second.activeObjects, name);
        if (idx < 0)
            return domain::Result<domain::Object>::failure(domain::StorageError::ObjectNotFound);

        auto &obj = it->second.activeObjects[idx];
        if (!patch.contentType.empty())
            obj.attrs.contentType = patch.contentType;
        if (!patch.contentEncoding.empty())
            obj.attrs.contentEncoding = patch.contentEncoding;
        if (!patch.contentDisposition.empty())
            obj.attrs.contentDisposition = patch.contentDisposition;
        if (!patch.contentLanguage.empty())
            obj.attrs.contentLanguage = patch.contentLanguage;
        if (!patch.cacheControl.empty())
            obj.attrs.cacheControl = patch.cacheControl;
        if (!patch.storageClass.empty())
            obj.attrs.storageClass = patch.storageClass;
        if (!patch.customTime.empty())
            obj.attrs.customTime = patch.customTime;
        if (!patch.retentionMode.empty())
            obj.attrs.retentionMode = patch.retentionMode;
        if (!patch.retentionRetainUntil.empty())
            obj.attrs.retentionRetainUntil = patch.retentionRetainUntil;
        if (!patch.acl.empty())
            obj.attrs.acl = patch.acl;
        for (const auto &[k, v] : patch.metadata)
            obj.attrs.metadata[k] = v;
        obj.attrs.updated = gcs_utils::currentTimestamp();

        return domain::Result<domain::Object>::success(obj);
    }

    domain::Result<domain::Object> MemoryStorageRepository::updateObject(const std::string &bucket,
                                                                         const std::string &name,
                                                                         const domain::ObjectAttrs &update)
    {
        std::unique_lock lock(mtx_);
        auto it = buckets_.find(bucket);
        if (it == buckets_.end())
            return domain::Result<domain::Object>::failure(domain::StorageError::BucketNotFound);
        int idx = findObject(it->second.activeObjects, name);
        if (idx < 0)
            return domain::Result<domain::Object>::failure(domain::StorageError::ObjectNotFound);

        auto &obj = it->second.activeObjects[idx];
        obj.attrs.metadata.clear();
        for (const auto &[k, v] : update.metadata)
            obj.attrs.metadata[k] = v;
        if (!update.contentType.empty())
            obj.attrs.contentType = update.contentType;
        if (!update.contentEncoding.empty())
            obj.attrs.contentEncoding = update.contentEncoding;
        if (!update.contentDisposition.empty())
            obj.attrs.contentDisposition = update.contentDisposition;
        if (!update.contentLanguage.empty())
            obj.attrs.contentLanguage = update.contentLanguage;
        if (!update.cacheControl.empty())
            obj.attrs.cacheControl = update.cacheControl;
        if (!update.customTime.empty())
            obj.attrs.customTime = update.customTime;
        if (!update.acl.empty())
            obj.attrs.acl = update.acl;
        obj.attrs.updated = gcs_utils::currentTimestamp();

        return domain::Result<domain::Object>::success(obj);
    }

    domain::Result<domain::Object> MemoryStorageRepository::composeObjects(
        const std::string &bucket, const std::vector<std::string> &sources,
        const std::string &destName, const std::string &contentType)
    {
        std::unique_lock lock(mtx_);
        auto it = buckets_.find(bucket);
        if (it == buckets_.end())
            return domain::Result<domain::Object>::failure(domain::StorageError::BucketNotFound);

        std::vector<uint8_t> combined;
        for (const auto &srcName : sources)
        {
            int idx = findObject(it->second.activeObjects, srcName);
            if (idx < 0)
                return domain::Result<domain::Object>::failure(domain::StorageError::ObjectNotFound);
            const auto &content = it->second.activeObjects[idx].content;
            combined.insert(combined.end(), content.begin(), content.end());
        }

        const std::string ts = gcs_utils::currentTimestamp();
        domain::Object dest;
        dest.attrs.bucketName = bucket;
        dest.attrs.name = destName;
        dest.attrs.contentType = contentType;
        dest.attrs.created = ts;
        dest.attrs.updated = ts;
        dest.content = std::move(combined);

        addObject(it->second, std::move(dest));
        int idx = findObject(it->second.activeObjects, destName);
        return domain::Result<domain::Object>::success(it->second.activeObjects[idx]);
    }

    domain::VoidResult MemoryStorageRepository::deleteAllFiles()
    {
        std::unique_lock lock(mtx_);
        buckets_.clear();
        return domain::VoidResult::success();
    }

} // namespace infrastructure
