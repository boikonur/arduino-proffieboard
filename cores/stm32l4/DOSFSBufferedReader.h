#ifndef DOSFS_BUFFERED_READER_H
#define DOSFS_BUFFERED_READER_H
#define DOSFS_BUFFERED_READER_PREFETCH 1

#include <dosfs_api.h>
#include <limits.h>
#include <stddef.h>
#include <string.h>

// Forward reads in small pieces from an ordinary read-only file. Each refill
// completes before returning, so other files can use the card between calls.
// Owns its handle. Close before releasing the volume. Only readCached()
// may interrupt a foreground prefetch(), on the same core.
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
    uint32_t position() const { return __atomic_load_n(&position_, __ATOMIC_ACQUIRE); }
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

    // The consumer may be a higher priority interrupt on the same core.
    // It may interrupt prefetch(), but never open, read, seek or close.
    // Do not advance on a miss or call the filesystem from this method.
    size_t readCached(uint8_t *dst, size_t count) {
        const uint32_t pos = position();
        const uint32_t end = __atomic_load_n(&end_, __ATOMIC_ACQUIRE);
        if (!file_ || !dst || count > end - pos) return 0;
        if (count) copy(dst, pos, count);
        return count;
    }

    // One foreground read per call. Leave the current range intact until
    // all data has arrived. Reuse only sectors the consumer has finished.
    bool prefetch() {
        if (!file_ || error_) return false;
        const uint32_t free = Bytes - (end_ - position());
        const uint32_t batch = Bytes < 2048 ? Bytes : 2048;
        if (free < batch || end_ == length_) return true;
        return append(batch);
    }

    size_t read(uint8_t *dst, size_t count) {
        if (!file_ || !dst || error_) return 0;
        size_t copied = 0;
        while (copied < count && position_ < length_) {
            if (position_ == end_ && !append(Bytes < 4096 ? Bytes : 4096)) break;
            size_t n = end_ - position_;
            if (n > count - copied) n = count - copied;
            copy(dst + copied, position_, n);
            copied += n;
        }
        return copied;
    }

private:
    void copy(uint8_t *dst, uint32_t pos, size_t n) {
        const size_t index = pos % Bytes;
        const size_t first = n < Bytes - index ? n : Bytes - index;
        memcpy(dst, data_ + index, first);
        if (first < n) memcpy(dst + first, data_, n - first);
        __atomic_store_n(&position_, pos + n, __ATOMIC_RELEASE);
    }

    bool append(size_t limit) {
        // The circular window maps file offsets directly to slots. A partial
        // sector after seek still leaves the next full sector word aligned.
        const size_t index = end_ % Bytes;
        size_t n = limit - (index % F_SECTOR_SIZE);
        if (n > Bytes - index) n = Bytes - index;
        if (n > length_ - end_) n = length_ - end_;
        const long got = f_read(data_ + index, 1, n, file_);
        error_ = f_error(file_);
        if (error_ || got != static_cast<long>(n)) {
            if (!error_) error_ = F_ERR_READ;
            return false;
        }
        const uint32_t next = end_ + n;
        if (next - start_ > Bytes) start_ = next - Bytes;
        __atomic_store_n(&end_, next, __ATOMIC_RELEASE);
        return true;
    }

    F_FILE *file_ = nullptr;
    uint32_t position_ = 0;
    uint32_t length_ = 0;
    uint32_t end_ = 0;
    uint32_t start_ = 0;
    int error_ = F_NO_ERROR;
    alignas(4) uint8_t data_[Bytes];
};

#endif
