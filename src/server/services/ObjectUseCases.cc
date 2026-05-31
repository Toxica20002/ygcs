#include "ObjectUseCases.h"
#include "../utils/time_helpers.h"

#include <algorithm>
#include <set>

namespace usecases
{

    // ── Constructor ─────────────────────────────────────────────────────────────

    ObjectUseCases::ObjectUseCases(std::shared_ptr<domain::IStorageRepository> repo)
        : repo_(std::move(repo)) {}

    // ── getObject ───────────────────────────────────────────────────────────────

    domain::Result<domain::Object> ObjectUseCases::getObject(const std::string &bucket,
                                                             const std::string &name,
                                                             int64_t generation)
    {
        if (generation != 0)
            return repo_->getObjectWithGeneration(bucket, name, generation);
        return repo_->getObject(bucket, name);
    }

    // ── listObjects ─────────────────────────────────────────────────────────────
    // Applies GCS list semantics: prefix, delimiter (virtual directories),
    // offset bounds, and page-token pagination.

    domain::Result<ListObjectsResult> ObjectUseCases::listObjects(const std::string &bucket,
                                                                  const ListObjectsParams &params)
    {
        auto raw = repo_->listObjects(bucket, params.prefix, params.versions);
        if (!raw.ok())
            return domain::Result<ListObjectsResult>::failure(raw.error);

        auto objects = raw.get();

        // Sort ascending by (name, generation) so versioned objects are ordered deterministically
        std::sort(objects.begin(), objects.end(),
                  [](const auto &a, const auto &b)
                  {
                      if (a.name != b.name) return a.name < b.name;
                      return a.generation < b.generation;
                  });

        // pageToken supersedes startOffset
        const bool usingPageToken = !params.pageToken.empty();
        const std::string &effectiveStart =
            params.pageToken.empty() ? params.startOffset : params.pageToken;

        // Parse a composite page token: "name\0generation" (null separator).
        // Plain-name tokens (no null byte) fall back to generation=0 for compat.
        std::string tokenName;
        int64_t tokenGen = 0;
        if (usingPageToken && !effectiveStart.empty())
        {
            auto sep = effectiveStart.find('\0');
            if (sep != std::string::npos)
            {
                tokenName = effectiveStart.substr(0, sep);
                try { tokenGen = std::stoll(effectiveStart.substr(sep + 1)); } catch (...) {}
            }
            else
            {
                tokenName = effectiveStart;
            }
        }

        std::vector<domain::ObjectAttrs> filtered;
        std::set<std::string> prefixSet;

        for (const auto &obj : objects)
        {
            if (!params.delimiter.empty())
            {
                // Extract the portion of the name after the prefix
                std::string suffix = obj.name.substr(params.prefix.size());
                size_t delimPos = suffix.find(params.delimiter);
                if (delimPos != std::string::npos)
                {
                    std::string commonPrefix =
                        params.prefix + suffix.substr(0, delimPos + params.delimiter.size());
                    bool inRange = true;
                    if (!effectiveStart.empty() && commonPrefix < effectiveStart)
                        inRange = false;
                    if (!params.endOffset.empty() && commonPrefix >= params.endOffset)
                        inRange = false;
                    if (inRange)
                        prefixSet.insert(commonPrefix);
                    continue;
                }
            }
            if (!effectiveStart.empty())
            {
                if (usingPageToken)
                {
                    // Skip items strictly before the page token (name, generation) pair
                    if (obj.name < tokenName) continue;
                    if (obj.name == tokenName && obj.generation < tokenGen) continue;
                }
                else
                {
                    if (obj.name < effectiveStart) continue;
                }
            }
            if (!params.endOffset.empty() && obj.name >= params.endOffset)
                continue;
            filtered.push_back(obj);
        }

        // Pagination — encode next token as "name\0generation" to handle same-name versions
        ListObjectsResult result;
        if (params.maxResults > 0 &&
            static_cast<int>(filtered.size()) > params.maxResults)
        {
            const auto &pivot = filtered[params.maxResults];
            result.nextPageToken = pivot.name + '\0' + std::to_string(pivot.generation);
            filtered.resize(static_cast<size_t>(params.maxResults));
        }
        result.items = std::move(filtered);
        result.prefixes = std::vector<std::string>(prefixSet.begin(), prefixSet.end());

        return domain::Result<ListObjectsResult>::success(std::move(result));
    }

    // ── deleteObject ─────────────────────────────────────────────────────────────

    domain::VoidResult ObjectUseCases::deleteObject(const std::string &bucket,
                                                    const std::string &name)
    {
        return repo_->deleteObject(bucket, name);
    }

    // ── patchObject ──────────────────────────────────────────────────────────────

    domain::Result<domain::Object> ObjectUseCases::patchObject(const std::string &bucket,
                                                               const std::string &name,
                                                               const domain::ObjectAttrs &patch)
    {
        return repo_->patchObject(bucket, name, patch);
    }

    // ── updateObject ─────────────────────────────────────────────────────────────

    domain::Result<domain::Object> ObjectUseCases::updateObject(const std::string &bucket,
                                                                const std::string &name,
                                                                const domain::ObjectAttrs &attrs)
    {
        return repo_->updateObject(bucket, name, attrs);
    }

    // ── createObject ─────────────────────────────────────────────────────────────

    domain::Result<domain::Object> ObjectUseCases::createObject(domain::Object obj)
    {
        const std::string ts = gcs_utils::currentTimestamp();
        if (obj.attrs.created.empty())
            obj.attrs.created = ts;
        if (obj.attrs.updated.empty())
            obj.attrs.updated = ts;
        return repo_->createObject(std::move(obj));
    }

    // ── composeObject ─────────────────────────────────────────────────────────────

    domain::Result<domain::Object> ObjectUseCases::composeObject(const std::string &bucket,
                                                                 const std::string &destName,
                                                                 const std::vector<std::string> &sources,
                                                                 const std::string &contentType)
    {
        return repo_->composeObjects(bucket, sources, destName, contentType);
    }

    // ── rewriteObject ─────────────────────────────────────────────────────────────

    domain::Result<domain::Object> ObjectUseCases::rewriteObject(const std::string &srcBucket,
                                                                 const std::string &srcName,
                                                                 const std::string &dstBucket,
                                                                 const std::string &dstName,
                                                                 const domain::ObjectAttrs &metaOverride)
    {
        // Destination bucket must exist
        // (We rely on the repo refusing createObject if bucket is missing,
        //  but we give a clearer error here.)
        auto srcResult = repo_->getObject(srcBucket, srcName);
        if (!srcResult.ok())
        {
            if (srcResult.error == domain::StorageError::BucketNotFound)
                return domain::Result<domain::Object>::failure(domain::StorageError::SrcBucketNotFound);
            return domain::Result<domain::Object>::failure(srcResult.error);
        }

        domain::Object copy = srcResult.get();
        copy.attrs.bucketName = dstBucket;
        copy.attrs.name = dstName;
        const std::string ts = gcs_utils::currentTimestamp();
        copy.attrs.created = ts;
        copy.attrs.updated = ts;
        copy.attrs.generation = 0; // will be assigned by repo
        copy.attrs.crc32c = {};
        copy.attrs.md5Hash = {};
        copy.attrs.etag = {};
        copy.attrs.size = 0;

        // Apply optional metadata overrides
        if (!metaOverride.contentType.empty())
            copy.attrs.contentType = metaOverride.contentType;
        if (!metaOverride.contentEncoding.empty())
            copy.attrs.contentEncoding = metaOverride.contentEncoding;
        if (!metaOverride.contentDisposition.empty())
            copy.attrs.contentDisposition = metaOverride.contentDisposition;
        if (!metaOverride.contentLanguage.empty())
            copy.attrs.contentLanguage = metaOverride.contentLanguage;
        if (!metaOverride.cacheControl.empty())
            copy.attrs.cacheControl = metaOverride.cacheControl;
        if (!metaOverride.metadata.empty())
        {
            copy.attrs.metadata = metaOverride.metadata;
        }

        return repo_->createObject(std::move(copy));
    }

} // namespace usecases
