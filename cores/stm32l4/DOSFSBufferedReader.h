#ifndef DOSFS_BUFFERED_READER_H
#define DOSFS_BUFFERED_READER_H

#include <dosfs_api.h>
#include <limits.h>
#include <stddef.h>
#include <string.h>

// Forward reads in small pieces from an ordinary read-only file. Each refill
// completes before returning, so other files can use the card between calls.
// Owns its handle. Use from one context and close before releasing the volume.
template<size_t Bytes>
class DOSFSBufferedReader {
    static_assert(Bytes >= F_SECTOR_SIZE && Bytes % F_SECTOR_SIZE == 0 &&
                  Bytes <= LONG_MAX, "Use a whole number of sectors");

public:
    DOSFSBufferedReader() = default;
    DOSFSBufferedReader(const DOSFSBufferedReader&) = delete;
    DOSFSBufferedReader& operator=(const DOSFSBufferedReader&) = delete;
    ~DOSFSBufferedReader() { close(); }

    bool open(const char *path) {
        if (file_ || !path) return false;
        file_ = f_open(path, "r");
        if (!file_) return false;
        length_ = static_cast<uint32_t>(f_length(file_));
        position_ = start_ = end_ = 0;
        error_ = f_error(file_);
        if (!error_) return true;
        close();
        return false;
    }

    bool close() {
        if (!file_) return true;
        int status = f_close(file_);
        file_ = nullptr;
        length_ = position_ = start_ = end_ = 0;
        if (!error_) error_ = status;
        return status == F_NO_ERROR;
    }

    uint32_t size() const { return length_; }
    uint32_t position() const { return position_; }
    int error() const { return error_; }

    bool seek(uint32_t offset) {
        if (!file_ || error_ || offset > length_) return false;
        if (offset >= start_ && offset <= end_) {
            position_ = offset;
            return true;
        }
        // f_seek takes a signed long. Use EOF for large offsets.
        const uint32_t back = length_ - offset;
        int status = offset <= LONG_MAX
                   ? f_seek(file_, static_cast<long>(offset), F_SEEK_SET)
                   : f_seek(file_, -static_cast<long>(back), F_SEEK_END);
        if (status) {
            error_ = status;
            return false;
        }
        position_ = start_ = end_ = offset;
        return true;
    }

    size_t read(uint8_t *dst, size_t count) {
        if (!file_ || !dst || error_) return 0;
        size_t copied = 0;
        while (copied < count && position_ < length_) {
            if (position_ == end_) {
                // Keep each sector aligned in memory even when DOSFS first
                // copies a partial sector after an unaligned seek.
                const size_t skip = position_ % F_SECTOR_SIZE;
                size_t n = Bytes - skip;
                if (n > length_ - position_) n = length_ - position_;
                long got = f_read(data_ + skip, 1, n, file_);
                error_ = f_error(file_);
                if (error_ || got != static_cast<long>(n)) {
                    // A partial refill may indicate a late transport error.
                    if (!error_) error_ = F_ERR_READ;
                    break;
                }
                start_ = position_;
                end_ += n;
            }
            size_t n = end_ - position_;
            if (n > count - copied) n = count - copied;
            const size_t index = (start_ % F_SECTOR_SIZE) + (position_ - start_);
            memcpy(dst + copied, data_ + index, n);
            position_ += n;
            copied += n;
        }
        return copied;
    }

private:
    F_FILE *file_ = nullptr;
    uint32_t position_ = 0;
    uint32_t length_ = 0;
    uint32_t end_ = 0;
    uint32_t start_ = 0;
    int error_ = F_NO_ERROR;
    alignas(4) uint8_t data_[Bytes];
};

#endif
