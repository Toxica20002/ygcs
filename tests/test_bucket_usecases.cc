// Tests for usecases::BucketUseCases
#include <drogon/drogon_test.h>
#include "services/BucketUseCases.h"
#include "repositories/MemoryStorageRepository.h"

using namespace usecases;
using namespace domain;

// Helper: fresh use-case instance backed by an in-memory repo.
static BucketUseCases makeUC() {
    return BucketUseCases(
        std::make_shared<infrastructure::MemoryStorageRepository>());
}

// ── Create ────────────────────────────────────────────────────────────────────

DROGON_TEST(BucketUseCases_CreateValid)
{
    auto uc = makeUC();
    BucketAttrs attrs;
    auto result = uc.createBucket("my-bucket", attrs);
    CHECK(result.ok());
    CHECK(result.get().name == std::string("my-bucket"));
}

DROGON_TEST(BucketUseCases_CreateNameTooShort)
{
    auto uc = makeUC();
    BucketAttrs attrs;
    // name length 2 is below the minimum of 3
    auto result = uc.createBucket("ab", attrs);
    CHECK(!result.ok());
    CHECK(result.error == StorageError::InvalidName);
}

DROGON_TEST(BucketUseCases_CreateNameTooLong)
{
    auto uc = makeUC();
    BucketAttrs attrs;
    // name length 64 exceeds the maximum of 63
    auto result = uc.createBucket(std::string(64, 'x'), attrs);
    CHECK(!result.ok());
    CHECK(result.error == StorageError::InvalidName);
}

DROGON_TEST(BucketUseCases_CreateDuplicate)
{
    auto uc = makeUC();
    BucketAttrs attrs;
    uc.createBucket("bucket-a", attrs);
    auto second = uc.createBucket("bucket-a", attrs);
    CHECK(!second.ok());
    CHECK(second.error == StorageError::AlreadyExists);
}

DROGON_TEST(BucketUseCases_CreateWithVersioning)
{
    auto uc = makeUC();
    BucketAttrs attrs;
    attrs.versioningEnabled = true;
    auto result = uc.createBucket("versioned-bucket", attrs);
    CHECK(result.ok());
    CHECK(result.get().versioningEnabled);
}

// ── List ─────────────────────────────────────────────────────────────────────

DROGON_TEST(BucketUseCases_ListEmpty)
{
    auto uc = makeUC();
    auto result = uc.listBuckets();
    CHECK(result.ok());
    CHECK(result.get().empty());
}

DROGON_TEST(BucketUseCases_ListAfterCreate)
{
    auto uc = makeUC();
    BucketAttrs attrs;
    uc.createBucket("bucket-1", attrs);
    uc.createBucket("bucket-2", attrs);
    auto result = uc.listBuckets();
    CHECK(result.ok());
    CHECK(static_cast<int>(result.get().size()) == 2);
}

// ── Get ──────────────────────────────────────────────────────────────────────

DROGON_TEST(BucketUseCases_GetExists)
{
    auto uc = makeUC();
    BucketAttrs attrs;
    uc.createBucket("test-bucket", attrs);
    auto result = uc.getBucket("test-bucket");
    CHECK(result.ok());
    CHECK(result.get().name == std::string("test-bucket"));
}

DROGON_TEST(BucketUseCases_GetNotFound)
{
    auto uc = makeUC();
    auto result = uc.getBucket("nonexistent");
    CHECK(!result.ok());
    CHECK(result.error == StorageError::BucketNotFound);
}

// ── Update ────────────────────────────────────────────────────────────────────

DROGON_TEST(BucketUseCases_UpdateVersioning)
{
    auto uc = makeUC();
    BucketAttrs attrs;
    attrs.versioningEnabled = false;
    uc.createBucket("update-test", attrs);

    BucketAttrs updated;
    updated.versioningEnabled = true;
    auto result = uc.updateBucket("update-test", updated);
    CHECK(result.ok());
    CHECK(result.get().versioningEnabled);
}

// ── Delete ────────────────────────────────────────────────────────────────────

DROGON_TEST(BucketUseCases_DeleteEmpty)
{
    auto uc = makeUC();
    BucketAttrs attrs;
    uc.createBucket("to-delete", attrs);
    auto result = uc.deleteBucket("to-delete");
    CHECK(result.ok());

    // Bucket must no longer exist.
    CHECK(!uc.getBucket("to-delete").ok());
}

DROGON_TEST(BucketUseCases_DeleteNotFound)
{
    auto uc = makeUC();
    auto result = uc.deleteBucket("ghost-bucket");
    CHECK(!result.ok());
    CHECK(result.error == StorageError::BucketNotFound);
}
