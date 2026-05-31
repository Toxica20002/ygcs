#pragma once
// Bucket use cases – business rules for bucket lifecycle.
// Depends only on domain layer.

#include "../core/IStorageRepository.h"

#include <memory>
#include <string>
#include <vector>

namespace usecases
{

    class BucketUseCases
    {
    public:
        explicit BucketUseCases(std::shared_ptr<domain::IStorageRepository> repo);

        /// Create a new bucket.
        /// Returns AlreadyExists if a bucket with that name exists.
        /// Returns InvalidName for names outside [3, 63] characters.
        domain::Result<domain::Bucket> createBucket(const std::string &name,
                                                    const domain::BucketAttrs &attrs);

        domain::Result<std::vector<domain::Bucket>> listBuckets();

        domain::Result<domain::Bucket> getBucket(const std::string &name);

        domain::Result<domain::Bucket> updateBucket(const std::string &name,
                                                    const domain::BucketAttrs &attrs);

        /// Delete a bucket.  Repository enforces BucketNotEmpty when objects remain.
        domain::VoidResult deleteBucket(const std::string &name);

    private:
        std::shared_ptr<domain::IStorageRepository> repo_;

        static bool isValidBucketName(const std::string &name);
    };

} // namespace usecases
