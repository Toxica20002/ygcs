#include "UploadUseCases.h"
#include "../utils/time_helpers.h"

#include <random>

namespace usecases
{

    // ── Internal helpers ─────────────────────────────────────────────────────────

    /*static*/ std::string UploadUseCases::generateUploadId()
    {
        static std::mt19937_64 rng(std::random_device{}());
        static std::mutex rngMtx;
        std::uniform_int_distribution<uint64_t> dist;
        char buf[40];
        std::lock_guard<std::mutex> lock(rngMtx);
        std::snprintf(buf, sizeof(buf), "%016llx%016llx",
                      static_cast<unsigned long long>(dist(rng)),
                      static_cast<unsigned long long>(dist(rng)));
        return buf;
    }

    // ── Constructor ──────────────────────────────────────────────────────────────

    UploadUseCases::UploadUseCases(std::shared_ptr<domain::IStorageRepository> repo)
        : repo_(std::move(repo)) {}

    // ── simpleUpload ─────────────────────────────────────────────────────────────

    domain::Result<domain::Object> UploadUseCases::simpleUpload(const std::string &bucket,
                                                                const std::string &name,
                                                                const std::string &contentType,
                                                                const std::vector<uint8_t> &data)
    {
        const std::string ts = gcs_utils::currentTimestamp();
        domain::Object obj;
        obj.attrs.bucketName = bucket;
        obj.attrs.name = name;
        obj.attrs.contentType = contentType;
        obj.attrs.created = ts;
        obj.attrs.updated = ts;
        obj.content = data;
        return repo_->createObject(std::move(obj));
    }

    // ── simpleUploadWithMeta ──────────────────────────────────────────────────────

    domain::Result<domain::Object> UploadUseCases::simpleUploadWithMeta(const std::string &bucket,
                                                                        domain::ObjectAttrs meta,
                                                                        const std::vector<uint8_t> &data)
    {
        const std::string ts = gcs_utils::currentTimestamp();
        meta.bucketName = bucket;
        if (meta.created.empty())
            meta.created = ts;
        if (meta.updated.empty())
            meta.updated = ts;

        domain::Object obj;
        obj.attrs = std::move(meta);
        obj.content = data;
        return repo_->createObject(std::move(obj));
    }

    // ── multipartUpload ──────────────────────────────────────────────────────────

    domain::Result<domain::Object> UploadUseCases::multipartUpload(const std::string &bucket,
                                                                   domain::ObjectAttrs meta,
                                                                   const std::vector<uint8_t> &content)
    {
        const std::string ts = gcs_utils::currentTimestamp();
        meta.bucketName = bucket;
        if (meta.created.empty())
            meta.created = ts;
        if (meta.updated.empty())
            meta.updated = ts;

        domain::Object obj;
        obj.attrs = std::move(meta);
        obj.content = content;
        return repo_->createObject(std::move(obj));
    }

    // ── initResumable ─────────────────────────────────────────────────────────────

    std::string UploadUseCases::initResumable(const std::string &bucket,
                                              const domain::ObjectAttrs &meta)
    {
        ResumableSession session;
        session.bucketName = bucket;
        session.meta = meta;
        session.meta.bucketName = bucket;

        const std::string id = generateUploadId();
        std::lock_guard<std::mutex> lock(sessionsMtx_);
        sessions_[id] = std::move(session);
        return id;
    }

    // ── appendChunk ───────────────────────────────────────────────────────────────

    domain::Result<domain::Object> UploadUseCases::appendChunk(const std::string &uploadId,
                                                               const std::vector<uint8_t> &chunk,
                                                               bool isLastChunk)
    {
        std::lock_guard<std::mutex> lock(sessionsMtx_);
        auto it = sessions_.find(uploadId);
        if (it == sessions_.end())
            return domain::Result<domain::Object>::failure(domain::StorageError::ObjectNotFound);

        auto &session = it->second;
        session.accumulated.insert(session.accumulated.end(), chunk.begin(), chunk.end());

        if (!isLastChunk)
            return domain::Result<domain::Object>::failure(domain::StorageError::InProgress);

        // Commit the object
        const std::string ts = gcs_utils::currentTimestamp();
        domain::Object obj;
        obj.attrs = session.meta;
        obj.attrs.created = ts;
        obj.attrs.updated = ts;
        obj.content = std::move(session.accumulated);
        sessions_.erase(it);

        return repo_->createObject(std::move(obj));
    }

    // ── uploadedBytes ─────────────────────────────────────────────────────────────

    int64_t UploadUseCases::uploadedBytes(const std::string &uploadId)
    {
        std::lock_guard<std::mutex> lock(sessionsMtx_);
        auto it = sessions_.find(uploadId);
        if (it == sessions_.end())
            return -1;
        return static_cast<int64_t>(it->second.accumulated.size());
    }

    // ── cancelUpload ──────────────────────────────────────────────────────────────

    bool UploadUseCases::cancelUpload(const std::string &uploadId)
    {
        std::lock_guard<std::mutex> lock(sessionsMtx_);
        return sessions_.erase(uploadId) > 0;
    }

    // ── clearSessions ─────────────────────────────────────────────────────────────

    void UploadUseCases::clearSessions()
    {
        std::lock_guard<std::mutex> lock(sessionsMtx_);
        sessions_.clear();
    }

} // namespace usecases
