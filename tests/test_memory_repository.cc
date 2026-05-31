// Tests for infrastructure::MemoryStorageRepository – direct repo-level behaviour.
#include <drogon/drogon_test.h>
#include "repositories/MemoryStorageRepository.h"

using namespace infrastructure;
using namespace domain;

static MemoryStorageRepository makeRepo() { return {}; }

static Object makeObject(const std::string& bucket,
                          const std::string& name,
                          const std::string& content) {
    Object obj;
    obj.attrs.bucketName = bucket;
    obj.attrs.name       = name;
    obj.content          = std::vector<uint8_t>(content.begin(), content.end());
    return obj;
}

// ── Bucket CRUD ───────────────────────────────────────────────────────────────

DROGON_TEST(MemoryRepo_CreateAndGetBucket)
{
    auto repo = makeRepo();
    BucketAttrs attrs;
    auto cr = repo.createBucket("my-bucket", attrs);
    CHECK(cr.ok());
    CHECK(cr.get().name == std::string("my-bucket"));

    auto gr = repo.getBucket("my-bucket");
    CHECK(gr.ok());
    CHECK(gr.get().name == std::string("my-bucket"));
}

DROGON_TEST(MemoryRepo_GetBucketNotFound)
{
    auto repo = makeRepo();
    auto result = repo.getBucket("missing");
    CHECK(!result.ok());
    CHECK(result.error == StorageError::BucketNotFound);
}

DROGON_TEST(MemoryRepo_DeleteEmptyBucket)
{
    auto repo = makeRepo();
    BucketAttrs attrs;
    repo.createBucket("bkt", attrs);
    auto dr = repo.deleteBucket("bkt");
    CHECK(dr.ok());
    CHECK(!repo.getBucket("bkt").ok());
}

DROGON_TEST(MemoryRepo_DeleteNonEmptyBucket)
{
    auto repo = makeRepo();
    BucketAttrs attrs;
    repo.createBucket("bkt", attrs);
    repo.createObject(makeObject("bkt", "file.txt", "data"));

    auto dr = repo.deleteBucket("bkt");
    CHECK(!dr.ok());
    CHECK(dr.error == StorageError::BucketNotEmpty);
}

DROGON_TEST(MemoryRepo_UpdateBucket)
{
    auto repo = makeRepo();
    BucketAttrs attrs;
    attrs.versioningEnabled = false;
    repo.createBucket("bkt", attrs);

    BucketAttrs updated;
    updated.versioningEnabled = true;
    auto result = repo.updateBucket("bkt", updated);
    CHECK(result.ok());
    CHECK(result.get().versioningEnabled);
}

// ── Object CRUD ───────────────────────────────────────────────────────────────

DROGON_TEST(MemoryRepo_CreateAndGetObject)
{
    auto repo = makeRepo();
    BucketAttrs attrs;
    repo.createBucket("bkt", attrs);

    auto cr = repo.createObject(makeObject("bkt", "file.txt", "hello"));
    CHECK(cr.ok());
    CHECK(cr.get().attrs.name == std::string("file.txt"));
    CHECK(!cr.get().attrs.crc32c.empty());
    CHECK(!cr.get().attrs.md5Hash.empty());
    CHECK(cr.get().attrs.size == static_cast<int64_t>(5));
    CHECK(cr.get().attrs.generation != 0);
}

DROGON_TEST(MemoryRepo_GetObjectNotFound)
{
    auto repo = makeRepo();
    BucketAttrs attrs;
    repo.createBucket("bkt", attrs);
    auto result = repo.getObject("bkt", "missing.txt");
    CHECK(!result.ok());
    CHECK(result.error == StorageError::ObjectNotFound);
}

DROGON_TEST(MemoryRepo_DeleteObject)
{
    auto repo = makeRepo();
    BucketAttrs attrs;
    repo.createBucket("bkt", attrs);
    repo.createObject(makeObject("bkt", "del.txt", "data"));

    auto dr = repo.deleteObject("bkt", "del.txt");
    CHECK(dr.ok());
    CHECK(!repo.getObject("bkt", "del.txt").ok());
}

DROGON_TEST(MemoryRepo_ListObjects)
{
    auto repo = makeRepo();
    BucketAttrs attrs;
    repo.createBucket("bkt", attrs);
    repo.createObject(makeObject("bkt", "a.txt", "a"));
    repo.createObject(makeObject("bkt", "b.txt", "b"));

    auto result = repo.listObjects("bkt", "", false);
    CHECK(result.ok());
    CHECK(static_cast<int>(result.get().size()) == 2);
}

DROGON_TEST(MemoryRepo_ListObjectsWithPrefix)
{
    auto repo = makeRepo();
    BucketAttrs attrs;
    repo.createBucket("bkt", attrs);
    repo.createObject(makeObject("bkt", "img/cat.jpg", "c"));
    repo.createObject(makeObject("bkt", "img/dog.jpg", "d"));
    repo.createObject(makeObject("bkt", "doc.txt", "d"));

    auto result = repo.listObjects("bkt", "img/", false);
    CHECK(result.ok());
    CHECK(static_cast<int>(result.get().size()) == 2);
}

// ── Versioning ────────────────────────────────────────────────────────────────

DROGON_TEST(MemoryRepo_VersioningArchivesOldObject)
{
    auto repo = makeRepo();
    BucketAttrs attrs;
    attrs.versioningEnabled = true;
    repo.createBucket("bkt", attrs);

    auto v1 = repo.createObject(makeObject("bkt", "file.txt", "v1"));
    CHECK(v1.ok());
    int64_t gen1 = v1.get().attrs.generation;

    auto v2 = repo.createObject(makeObject("bkt", "file.txt", "v2"));
    CHECK(v2.ok());
    int64_t gen2 = v2.get().attrs.generation;

    CHECK(gen1 != gen2);

    // Live version is v2.
    auto live = repo.getObject("bkt", "file.txt");
    CHECK(live.ok());
    std::string liveContent(live.get().content.begin(), live.get().content.end());
    CHECK(liveContent == std::string("v2"));

    // Old generation is still accessible.
    auto archived = repo.getObjectWithGeneration("bkt", "file.txt", gen1);
    CHECK(archived.ok());
    std::string archivedContent(archived.get().content.begin(), archived.get().content.end());
    CHECK(archivedContent == std::string("v1"));
}

// ── Compose ───────────────────────────────────────────────────────────────────

DROGON_TEST(MemoryRepo_ComposeObjects)
{
    auto repo = makeRepo();
    BucketAttrs attrs;
    repo.createBucket("bkt", attrs);
    repo.createObject(makeObject("bkt", "part1", "foo"));
    repo.createObject(makeObject("bkt", "part2", "bar"));

    auto result = repo.composeObjects("bkt", {"part1", "part2"}, "combined", "text/plain");
    CHECK(result.ok());
    std::string content(result.get().content.begin(), result.get().content.end());
    CHECK(content == std::string("foobar"));
    CHECK(result.get().attrs.contentType == std::string("text/plain"));
}

// ── deleteAllFiles ────────────────────────────────────────────────────────────

DROGON_TEST(MemoryRepo_DeleteAllFiles)
{
    auto repo = makeRepo();
    BucketAttrs attrs;
    repo.createBucket("bkt1", attrs);
    repo.createBucket("bkt2", attrs);
    repo.createObject(makeObject("bkt1", "f1.txt", "data"));
    repo.createObject(makeObject("bkt2", "f2.txt", "data"));

    auto dr = repo.deleteAllFiles();
    CHECK(dr.ok());

    // deleteAllFiles removes all bucket data; buckets no longer exist.
    CHECK(!repo.getBucket("bkt1").ok());
    CHECK(!repo.getBucket("bkt2").ok());

    // listBuckets should return empty after wiping everything.
    auto buckets = repo.listBuckets();
    CHECK(buckets.ok());
    CHECK(buckets.get().empty());
}
