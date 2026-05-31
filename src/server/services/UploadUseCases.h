#pragma once
// Upload use cases – manages all upload strategies and resumable upload state.
// Resumable upload sessions live here (not in the HTTP adapter).

#include "../core/IStorageRepository.h"

#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace usecases
{

    // Represents an in-progress resumable upload session.
    struct ResumableSession
    {
        domain::ObjectAttrs meta;
        std::string bucketName;
        std::vector<uint8_t> accumulated;
        bool complete = false;
    };

    class UploadUseCases
    {
    public:
        explicit UploadUseCases(std::shared_ptr<domain::IStorageRepository> repo);

        // ── Simple upload ────────────────────────────────────────────────────────
        domain::Result<domain::Object> simpleUpload(const std::string &bucket,
                                                    const std::string &name,
                                                    const std::string &contentType,
                                                    const std::vector<uint8_t> &data);

        // Full-metadata variant (carries CacheControl, ContentDisposition, etc.)
        domain::Result<domain::Object> simpleUploadWithMeta(const std::string &bucket,
                                                            domain::ObjectAttrs meta,
                                                            const std::vector<uint8_t> &data);

        // ── Multipart upload ─────────────────────────────────────────────────────
        /// Caller has already parsed the MIME parts; meta + data are passed in.
        domain::Result<domain::Object> multipartUpload(const std::string &bucket,
                                                       domain::ObjectAttrs meta,
                                                       const std::vector<uint8_t> &content);

        // ── Resumable upload lifecycle ───────────────────────────────────────────
        /// Initialise a session; returns the upload ID.
        std::string initResumable(const std::string &bucket, const domain::ObjectAttrs &meta);

        /// Append a chunk.  When isLastChunk == true the object is committed.
        /// Returns ok() with the final Object on completion,
        /// failure(InProgress) while still accumulating chunks,
        /// or failure(ObjectNotFound) if the ID is unknown.
        domain::Result<domain::Object> appendChunk(const std::string &uploadId,
                                                   const std::vector<uint8_t> &chunk,
                                                   bool isLastChunk);

        /// Returns the number of bytes received so far, or -1 if ID is unknown.
        int64_t uploadedBytes(const std::string &uploadId);

        /// Cancel / delete a session.  Returns false if unknown.
        bool cancelUpload(const std::string &uploadId);

        /// Clear all in-progress sessions (called by /_internal/delete_all).
        void clearSessions();

        /// Stateless unique ID generator (32 hex chars).
        static std::string generateUploadId();

    private:
        std::shared_ptr<domain::IStorageRepository> repo_;
        std::map<std::string, ResumableSession> sessions_;
        std::mutex sessionsMtx_;
    };

} // namespace usecases
