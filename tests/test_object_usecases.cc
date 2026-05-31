// Tests for usecases::ObjectUseCases
#include <drogon/drogon_test.h>
#include "services/BucketUseCases.h"
#include "services/ObjectUseCases.h"
#include "repositories/MemoryStorageRepository.h"

using namespace usecases;
using namespace domain;

// Helper: repo + both use-case instances sharing the same repo.
struct ObjFixture {
    std::shared_ptr<infrastructure::MemoryStorageRepository> repo;
    BucketUseCases bucketUC;
    ObjectUseCases objectUC;

    ObjFixture()
        : repo(std::make_shared<infrastructure::MemoryStorageRepository>()),
          bucketUC(repo),
          objectUC(repo) {}

    // Convenience: create a bucket and assert success.
    void createBucket(const std::string& name) {
        BucketAttrs attrs;
        auto r = bucketUC.createBucket(name, attrs);
        (void)r;
    }

    // Convenience: create an object with string content.
    Result<Object> createObject(const std::string& bucket,
                                const std::string& name,
                                const std::string& content,
                                const std::string& contentType = "text/plain") {
        Object obj;
        obj.attrs.bucketName  = bucket;
        obj.attrs.name        = name;
        obj.attrs.contentType = contentType;
        obj.content           = std::vector<uint8_t>(content.begin(), content.end());
        return objectUC.createObject(std::move(obj));
    }
};

// ── Create / Get ──────────────────────────────────────────────────────────────

DROGON_TEST(ObjectUseCases_CreateAndGet)
{
    ObjFixture f;
    f.createBucket("bkt");
    auto cr = f.createObject("bkt", "hello.txt", "hello world");
    CHECK(cr.ok());

    auto gr = f.objectUC.getObject("bkt", "hello.txt");
    CHECK(gr.ok());
    std::string content(gr.get().content.begin(), gr.get().content.end());
    CHECK(content == std::string("hello world"));
    CHECK(gr.get().attrs.contentType == std::string("text/plain"));
}

DROGON_TEST(ObjectUseCases_GetNotFound)
{
    ObjFixture f;
    f.createBucket("bkt");
    auto result = f.objectUC.getObject("bkt", "missing.txt");
    CHECK(!result.ok());
    CHECK(result.error == StorageError::ObjectNotFound);
}

DROGON_TEST(ObjectUseCases_GetFromMissingBucket)
{
    ObjFixture f;
    auto result = f.objectUC.getObject("no-such-bucket", "file.txt");
    CHECK(!result.ok());
    CHECK(result.error == StorageError::BucketNotFound);
}

// ── Delete ────────────────────────────────────────────────────────────────────

DROGON_TEST(ObjectUseCases_DeleteObject)
{
    ObjFixture f;
    f.createBucket("bkt");
    f.createObject("bkt", "to-del.txt", "data");

    auto dr = f.objectUC.deleteObject("bkt", "to-del.txt");
    CHECK(dr.ok());

    // Must no longer be retrievable.
    CHECK(!f.objectUC.getObject("bkt", "to-del.txt").ok());
}

DROGON_TEST(ObjectUseCases_DeleteNotFound)
{
    ObjFixture f;
    f.createBucket("bkt");
    auto dr = f.objectUC.deleteObject("bkt", "ghost.txt");
    CHECK(!dr.ok());
    CHECK(dr.error == StorageError::ObjectNotFound);
}

// ── List ──────────────────────────────────────────────────────────────────────

DROGON_TEST(ObjectUseCases_ListAll)
{
    ObjFixture f;
    f.createBucket("bkt");
    f.createObject("bkt", "a.txt", "a");
    f.createObject("bkt", "b.txt", "b");
    f.createObject("bkt", "c.txt", "c");

    ListObjectsParams params;
    auto result = f.objectUC.listObjects("bkt", params);
    CHECK(result.ok());
    CHECK(static_cast<int>(result.get().items.size()) == 3);
}

DROGON_TEST(ObjectUseCases_ListWithPrefix)
{
    ObjFixture f;
    f.createBucket("bkt");
    f.createObject("bkt", "images/cat.jpg", "c");
    f.createObject("bkt", "images/dog.jpg", "d");
    f.createObject("bkt", "docs/readme.txt", "r");

    ListObjectsParams params;
    params.prefix = "images/";
    auto result = f.objectUC.listObjects("bkt", params);
    CHECK(result.ok());
    CHECK(static_cast<int>(result.get().items.size()) == 2);
}

DROGON_TEST(ObjectUseCases_ListWithDelimiter)
{
    ObjFixture f;
    f.createBucket("bkt");
    f.createObject("bkt", "a/x.txt", "x");
    f.createObject("bkt", "a/y.txt", "y");
    f.createObject("bkt", "b/z.txt", "z");
    f.createObject("bkt", "root.txt", "r");

    ListObjectsParams params;
    params.delimiter = "/";
    auto result = f.objectUC.listObjects("bkt", params);
    CHECK(result.ok());
    // "root.txt" is the only non-prefixed item.
    CHECK(static_cast<int>(result.get().items.size()) == 1);
    CHECK(result.get().items[0].name == std::string("root.txt"));
    // "a/" and "b/" should be virtual prefixes.
    CHECK(static_cast<int>(result.get().prefixes.size()) == 2);
}

DROGON_TEST(ObjectUseCases_ListPagination)
{
    ObjFixture f;
    f.createBucket("bkt");
    for (int i = 0; i < 5; ++i)
        f.createObject("bkt", "file-" + std::to_string(i) + ".txt", "data");

    ListObjectsParams params;
    params.maxResults = 3;
    auto page1 = f.objectUC.listObjects("bkt", params);
    CHECK(page1.ok());
    CHECK(static_cast<int>(page1.get().items.size()) == 3);
    CHECK(!page1.get().nextPageToken.empty());

    params.pageToken  = page1.get().nextPageToken;
    params.maxResults = 3;
    auto page2 = f.objectUC.listObjects("bkt", params);
    CHECK(page2.ok());
    CHECK(static_cast<int>(page2.get().items.size()) == 2);
    CHECK(page2.get().nextPageToken.empty());
}

// ── Patch ─────────────────────────────────────────────────────────────────────

DROGON_TEST(ObjectUseCases_PatchContentType)
{
    ObjFixture f;
    f.createBucket("bkt");
    f.createObject("bkt", "data.bin", "bytes", "application/octet-stream");

    ObjectAttrs patch;
    patch.contentType = "image/png";
    auto result = f.objectUC.patchObject("bkt", "data.bin", patch);
    CHECK(result.ok());
    CHECK(result.get().attrs.contentType == std::string("image/png"));
}

// ── Compose ───────────────────────────────────────────────────────────────────

DROGON_TEST(ObjectUseCases_Compose)
{
    ObjFixture f;
    f.createBucket("bkt");
    f.createObject("bkt", "part1", "Hello, ");
    f.createObject("bkt", "part2", "World!");

    auto result = f.objectUC.composeObject("bkt", "combined",
                                           {"part1", "part2"},
                                           "text/plain");
    CHECK(result.ok());
    std::string content(result.get().content.begin(), result.get().content.end());
    CHECK(content == std::string("Hello, World!"));
}

// ── Rewrite ───────────────────────────────────────────────────────────────────

DROGON_TEST(ObjectUseCases_Rewrite)
{
    ObjFixture f;
    f.createBucket("src-bkt");
    f.createBucket("dst-bkt");
    f.createObject("src-bkt", "original.txt", "original content");

    ObjectAttrs override;
    override.contentType = "text/html";
    auto result = f.objectUC.rewriteObject("src-bkt", "original.txt",
                                            "dst-bkt", "copy.txt",
                                            override);
    CHECK(result.ok());
    CHECK(result.get().attrs.bucketName == std::string("dst-bkt"));
    CHECK(result.get().attrs.name == std::string("copy.txt"));
    CHECK(result.get().attrs.contentType == std::string("text/html"));
    std::string content(result.get().content.begin(), result.get().content.end());
    CHECK(content == std::string("original content"));
}
