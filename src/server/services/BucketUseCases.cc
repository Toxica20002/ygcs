#include "BucketUseCases.h"

namespace usecases
{

    BucketUseCases::BucketUseCases(std::shared_ptr<domain::IStorageRepository> repo)
        : repo_(std::move(repo)) {}

    /*static*/ bool BucketUseCases::isValidBucketName(const std::string &name)
    {
        return name.size() >= 3 && name.size() <= 63;
    }

    domain::Result<domain::Bucket> BucketUseCases::createBucket(const std::string &name,
                                                                const domain::BucketAttrs &attrs)
    {
        if (!isValidBucketName(name))
            return domain::Result<domain::Bucket>::failure(domain::StorageError::InvalidName);

        // Business rule: reject if bucket already exists (mirrors GCS 409 behaviour)
        if (repo_->getBucket(name).ok())
            return domain::Result<domain::Bucket>::failure(domain::StorageError::AlreadyExists);

        return repo_->createBucket(name, attrs);
    }

    domain::Result<std::vector<domain::Bucket>> BucketUseCases::listBuckets()
    {
        return repo_->listBuckets();
    }

    domain::Result<domain::Bucket> BucketUseCases::getBucket(const std::string &name)
    {
        return repo_->getBucket(name);
    }

    domain::Result<domain::Bucket> BucketUseCases::updateBucket(const std::string &name,
                                                                const domain::BucketAttrs &attrs)
    {
        return repo_->updateBucket(name, attrs);
    }

    domain::VoidResult BucketUseCases::deleteBucket(const std::string &name)
    {
        return repo_->deleteBucket(name);
    }

} // namespace usecases
