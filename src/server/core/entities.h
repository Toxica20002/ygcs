#pragma once
// Domain entities – pure data structures with no framework dependencies.

#include <chrono>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace domain
{

    struct BucketAttrs
    {
        bool versioningEnabled = false;
        bool defaultEventBasedHold = false;
    };

    struct Bucket
    {
        std::string name;
        bool versioningEnabled = false;
        std::chrono::system_clock::time_point timeCreated;
        bool defaultEventBasedHold = false;
    };

    struct ACLRule
    {
        std::string entity;
        std::string entityId;
        std::string role;
        std::string domain;
        std::string email;
    };

    struct ObjectAttrs
    {
        std::string bucketName;
        std::string name;
        int64_t size = 0;
        std::string storageClass = "STANDARD";
        std::string contentType;
        std::string contentEncoding;
        std::string contentDisposition;
        std::string contentLanguage;
        std::string cacheControl;
        std::string crc32c;
        std::string md5Hash;
        std::string etag;
        std::vector<ACLRule> acl;
        std::map<std::string, std::string> metadata;
        std::string created;
        std::string deleted;
        std::string updated;
        std::string customTime;
        int64_t generation = 0;
        std::string retentionMode;
        std::string retentionRetainUntil;

        std::string idNoGen() const { return bucketName + "/" + name; }
        std::string id() const { return idNoGen() + "#" + std::to_string(generation); }
    };

    struct Object
    {
        ObjectAttrs attrs;
        std::vector<uint8_t> content;
    };

} // namespace domain
