#pragma once
// Domain error types – no framework dependencies.

#include <optional>

namespace domain
{

    enum class StorageError
    {
        None,
        InProgress, // resumable upload is still accumulating chunks
        BucketNotFound,
        SrcBucketNotFound, // source bucket not found (rewrite/copy)
        BucketNotEmpty,
        ObjectNotFound,
        PreconditionFailed,
        AlreadyExists,
        InvalidName,
        Generic
    };

    inline const char *storageErrorMessage(StorageError e)
    {
        switch (e)
        {
        case StorageError::InProgress:
            return "upload in progress";
        case StorageError::SrcBucketNotFound:
            return "source bucket not found";
        case StorageError::BucketNotFound:
            return "bucket not found";
        case StorageError::BucketNotEmpty:
            return "bucket must be empty prior to deletion";
        case StorageError::ObjectNotFound:
            return "object not found";
        case StorageError::PreconditionFailed:
            return "Precondition failed";
        case StorageError::AlreadyExists:
            return "already exists";
        case StorageError::InvalidName:
            return "invalid name";
        default:
            return "generic error";
        }
    }

    template <typename T>
    struct Result
    {
        std::optional<T> value;
        StorageError error = StorageError::None;

        bool ok() const { return value.has_value(); }
        const T &get() const { return *value; }
        T &get() { return *value; }

        static Result<T> success(T v)
        {
            Result<T> r;
            r.value = std::move(v);
            return r;
        }
        static Result<T> failure(StorageError err)
        {
            Result<T> r;
            r.error = err;
            return r;
        }
    };

    struct VoidResult
    {
        StorageError error = StorageError::None;
        bool ok() const { return error == StorageError::None; }
        static VoidResult success() { return {}; }
        static VoidResult failure(StorageError e) { return {e}; }
    };

} // namespace domain
