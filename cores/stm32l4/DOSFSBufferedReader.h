#ifndef DOSFS_BUFFERED_READER_H
#define DOSFS_BUFFERED_READER_H
#define DOSFS_BUFFERED_READER_PREFETCH 1
#define DOSFS_BUFFERED_READER_EXTERNAL 1
#define DOSFS_BUFFERED_READER_MINIMUM 1
#define DOSFS_BUFFERED_READER_IS_OPEN 1
#define DOSFS_BUFFERED_READER_CACHED_BYTES 1

#include <dosfs_api.h>
#include <limits.h>
#include <stddef.h>
#include <string.h>

namespace dosfs_reader {

// A fixed reader owns its buffer and needs no runtime size or pointer.
template<size_t Bytes>
struct Fixed {
    static_assert(Bytes >= F_SECTOR_SIZE && Bytes % F_SECTOR_SIZE == 0 &&
                  Bytes <= LONG_MAX, "Use a whole number of sectors");

    alignas(4) uint8_t data[Bytes];
    static constexpr size_t capacity = Bytes;
    static constexpr size_t readBatch = 4096;
    bool needsSeek() const { return false; }
    size_t index(uint32_t pos) const { return pos % Bytes; }
    void reset(uint32_t) {}
};

struct External {
    // Limit ordinary refills so other streams get a turn when several
    // windows run dry together, including during playback without writes.
    static constexpr size_t readBatch = 2048;
    uint8_t *data = nullptr;
    size_t capacity = 0;
    uint32_t origin = 0;
    // A real origin is sector-aligned. While a seek is pending the
    // window is empty, so this value is never used for indexing.
    bool needsSeek() const { return origin == UINT32_MAX; }
    void requireSeek() { origin = UINT32_MAX; }

    size_t index(uint32_t pos) const { return (pos - origin) % capacity; }
    void reset(uint32_t offset) {
        // Start on a fresh sector to avoid splitting the first refill.
        origin = offset - offset % F_SECTOR_SIZE;
    }
};

// Forward reads in small pieces from an ordinary read-only file. Each refill
// completes before returning, so other files can use the card between calls.
// Owns its handle. Close before releasing the volume. Only readCached()
// may interrupt a foreground prefetch(), on the same core.
template<class Buffer>
class Reader {
public:
    Reader() = default;
    Reader(const Reader&) = delete;
    Reader& operator=(const Reader&) = delete;
    ~Reader() { close(); }

    bool open(const char *path) {
        if (file_ || !path) return false;
        file_ = f_open(path, "r");
        if (!file_) return false;
        buffer_.reset(0);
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

    bool isOpen() const { return file_ != nullptr; }
    uint32_t size() const { return length_; }
    uint32_t position() const { return __atomic_load_n(&position_, __ATOMIC_ACQUIRE); }
    int error() const { return error_; }

    // Bytes available without file I/O. Inspect from the consumer or
    // while it is paused. Only count data published by a completed read.
    uint32_t cachedBytes() const {
        if (!file_ || error_) return 0;
        const uint32_t pos = position();
        return __atomic_load_n(&end_, __ATOMIC_ACQUIRE) - pos;
    }

    bool seek(uint32_t offset) {
        if (!file_ || error_ || offset > length_) return false;
        if (offset >= start_ && offset <= end_) {
            position_ = offset;
            return true;
        }
        if (!seekFile(offset)) return false;
        position_ = start_ = end_ = offset;
        return true;
    }

private:
    bool seekFile(uint32_t offset) {
        // f_seek takes a signed long. Use EOF for large offsets.
        const uint32_t back = length_ - offset;
        int status = offset <= LONG_MAX
                   ? f_seek(file_, static_cast<long>(offset), F_SEEK_SET)
                   : f_seek(file_, -static_cast<long>(back), F_SEEK_END);
        if (status) {
            error_ = status;
            return false;
        }
        buffer_.reset(offset);
        return true;
    }

public:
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
    bool prefetch() { return prefetchAtLeast(F_SECTOR_SIZE); }

    size_t read(uint8_t *dst, size_t count) {
        if (!file_ || !dst || error_ || !buffer_.capacity) return 0;
        size_t copied = 0;
        while (copied < count && position_ < length_) {
            if (position_ == end_ && !append(Buffer::readBatch)) break;
            size_t n = end_ - position_;
            if (n > count - copied) n = count - copied;
            copy(dst + copied, position_, n);
            copied += n;
        }
        return copied;
    }

private:
    void copy(uint8_t *dst, uint32_t pos, size_t n) {
        const size_t index = buffer_.index(pos);
        const size_t tail = buffer_.capacity - index;
        const size_t first = n < tail ? n : tail;
        memcpy(dst, buffer_.data + index, first);
        if (first < n) memcpy(dst + first, buffer_.data, n - first);
        __atomic_store_n(&position_, pos + n, __ATOMIC_RELEASE);
    }

    bool append(size_t limit) {
        if (buffer_.needsSeek() && !seekFile(end_)) return false;
        // The circular window maps file offsets directly to slots. A partial
        // sector after seek still leaves the next full sector word aligned.
        const size_t index = buffer_.index(end_);
        size_t n = limit - (index % F_SECTOR_SIZE);
        if (n > buffer_.capacity - index) n = buffer_.capacity - index;
        if (n > length_ - end_) n = length_ - end_;
        const long got = f_read(buffer_.data + index, 1, n, file_);
        error_ = f_error(file_);
        if (error_ || got != static_cast<long>(n)) {
            if (!error_) error_ = F_ERR_READ;
            return false;
        }
        const uint32_t next = end_ + n;
        if (next - start_ > buffer_.capacity) start_ = next - buffer_.capacity;
        __atomic_store_n(&end_, next, __ATOMIC_RELEASE);
        return true;
    }

protected:
    bool prefetchAtLeast(size_t minimum) {
        if (!file_ || error_ || !buffer_.capacity) return false;
        if (minimum > 2048) minimum = 2048;
        if (minimum > buffer_.capacity) minimum = buffer_.capacity;
        const size_t free = buffer_.capacity - (end_ - position());
        const size_t batch = free - free % F_SECTOR_SIZE;
        if (!batch || batch < minimum || end_ == length_) return true;
        return append(batch < 2048 ? batch : 2048);
    }

    F_FILE *file_ = nullptr;
    uint32_t position_ = 0;
    uint32_t length_ = 0;
    uint32_t end_ = 0;
    uint32_t start_ = 0;
    int error_ = F_NO_ERROR;
    Buffer buffer_;
};

} // namespace dosfs_reader

template<size_t Bytes>
class DOSFSBufferedReader : public dosfs_reader::Reader<dosfs_reader::Fixed<Bytes>> {};

// Storage belongs to the caller. Bind a non-overlapping, word-aligned
// slice before reading. Rebind only while all access to this reader,
// including interrupt consumers, is excluded. No file I/O occurs in bind.
class DOSFSExternalReader : public dosfs_reader::Reader<dosfs_reader::External> {
public:
    size_t capacity() const { return buffer_.capacity; }

    // Batch small refills by waiting for at least minimum bytes of free
    // whole sectors, capped at one read or the window size. A wrap or the
    // file tail can still shorten the actual read. The default is one sector.
    using dosfs_reader::Reader<dosfs_reader::External>::prefetch;
    bool prefetch(size_t minimum) { return prefetchAtLeast(minimum); }

    bool bind(uint8_t *data, size_t bytes) {
        if (!data || reinterpret_cast<uintptr_t>(data) % 4 ||
            !bytes || bytes % F_SECTOR_SIZE || bytes > LONG_MAX) return false;
        if (buffer_.data == data && buffer_.capacity == bytes) return true;

        // A redivision can reuse every byte in the old window. Retain the
        // logical cursor and seek only if unread bytes advanced the handle.
        if (position_ != end_) buffer_.requireSeek();
        else if (!buffer_.needsSeek()) buffer_.reset(position_);
        start_ = end_ = position_;
        buffer_.data = data;
        buffer_.capacity = bytes;
        return true;
    }
};

#endif
