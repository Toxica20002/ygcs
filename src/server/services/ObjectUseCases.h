#pragma once
// Object use cases – business rules for object lifecycle.
// The list-objects filtering (delimiter, pagination, offsets) lives here
// rather than in the HTTP adapter.

#include "../core/IStorageRepository.h"

#include <memory>
#include <set>
#include <string>
#include <vector>

namespace usecases
{

    // ── List parameters & result ────────────────────────────────────────────────

    struct ListObjectsParams
    {
        std::string prefix;
        std::string delimiter;
        std::string startOffset;
        std::string endOffset;
        std::string pageToken; // supersedes startOffset when non-empty
        int maxResults = 0;    // 0 = unlimited
        bool versions = false;
    };

    struct ListObjectsResult
    {
        std::vector<domain::ObjectAttrs> items;
        std::vector<std::string> prefixes;
        std::string nextPageToken;
    };

    // ── Use-case class ──────────────────────────────────────────────────────────

    class ObjectUseCases
    {
    public:
        explicit ObjectUseCases(std::shared_ptr<domain::IStorageRepository> repo);

        /// Returns object metadata + content (or ObjectNotFound).
        /// Pass generation = 0 to fetch the live version.
        domain::Result<domain::Object> getObject(const std::string &bucket,
                                                 const std::string &name,
                                                 int64_t generation = 0);

        /// Filtered, paginated object listing (mirrors GCS ListObjects semantics).
        domain::Result<ListObjectsResult> listObjects(const std::string &bucket,
                                                      const ListObjectsParams &params);

        domain::VoidResult deleteObject(const std::string &bucket, const std::string &name);

        /// Partial metadata update (only non-empty fields in patch are applied).
        domain::Result<domain::Object> patchObject(const std::string &bucket,
                                                   const std::string &name,
                                                   const domain::ObjectAttrs &patch);

        /// Full metadata replacement.
        domain::Result<domain::Object> updateObject(const std::string &bucket,
                                                    const std::string &name,
                                                    const domain::ObjectAttrs &attrs);

        domain::Result<domain::Object> createObject(domain::Object obj);

        /// Compose multiple source objects into a single destination object.
        domain::Result<domain::Object> composeObject(const std::string &bucket,
                                                     const std::string &destName,
                                                     const std::vector<std::string> &sources,
                                                     const std::string &contentType);

        /// Copy/rewrite an object across buckets (optionally overriding metadata).
        domain::Result<domain::Object> rewriteObject(const std::string &srcBucket,
                                                     const std::string &srcName,
                                                     const std::string &dstBucket,
                                                     const std::string &dstName,
                                                     const domain::ObjectAttrs &metaOverride);

    private:
        std::shared_ptr<domain::IStorageRepository> repo_;
    };

} // namespace usecases
