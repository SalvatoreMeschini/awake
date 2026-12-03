// Minimal growable array for trivially copyable types (std::vector is not used in this project).
// (C) 2026 Salvatore Meschini. MIT License.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <span>
#include <type_traits>

template <typename T>
class DynArray {
    static_assert(std::is_trivially_copyable_v<T>, "DynArray holds trivially copyable types only");

public:
    DynArray() noexcept = default;
    ~DynArray() { std::free(data_); }
    DynArray(const DynArray&) = delete;
    DynArray& operator=(const DynArray&) = delete;
    DynArray(DynArray&& o) noexcept : data_(o.data_), size_(o.size_), cap_(o.cap_) {
        o.data_ = nullptr;
        o.size_ = o.cap_ = 0;
    }
    DynArray& operator=(DynArray&& o) noexcept {
        if (this != &o) {
            std::free(data_);
            data_ = o.data_;
            size_ = o.size_;
            cap_ = o.cap_;
            o.data_ = nullptr;
            o.size_ = o.cap_ = 0;
        }
        return *this;
    }

    T* data() noexcept { return data_; }
    const T* data() const noexcept { return data_; }
    size_t size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }
    T& operator[](size_t i) noexcept { return data_[i]; }
    const T& operator[](size_t i) const noexcept { return data_[i]; }
    T* begin() noexcept { return data_; }
    T* end() noexcept { return data_ + size_; }
    const T* begin() const noexcept { return data_; }
    const T* end() const noexcept { return data_ + size_; }
    std::span<const T> span() const noexcept { return {data_, size_}; }

    void clear() noexcept { size_ = 0; }
    void reset() noexcept {
        std::free(data_);
        data_ = nullptr;
        size_ = cap_ = 0;
    }

    bool reserve(size_t n) noexcept {
        if (n <= cap_) return true;
        if (n > SIZE_MAX / sizeof(T)) return false;
        void* p = std::realloc(data_, n * sizeof(T));
        if (!p) return false;
        data_ = static_cast<T*>(p);
        cap_ = n;
        return true;
    }
    bool resize(size_t n) noexcept {
        if (!reserve(n)) return false;
        if (n > size_) std::memset(static_cast<void*>(data_ + size_), 0, (n - size_) * sizeof(T));
        size_ = n;
        return true;
    }
    bool push_back(const T& v) noexcept {
        if (size_ == cap_ && !reserve(cap_ < 8 ? 8 : cap_ * 2)) return false;
        data_[size_++] = v;
        return true;
    }
    bool append(const T* p, size_t n) noexcept {
        if (n == 0) return true;
        if (size_ + n > cap_) {
            size_t want = cap_ < 8 ? 8 : cap_ * 2;
            if (want < size_ + n) want = size_ + n;
            if (!reserve(want)) return false;
        }
        std::memcpy(static_cast<void*>(data_ + size_), p, n * sizeof(T));
        size_ += n;
        return true;
    }

private:
    T* data_ = nullptr;
    size_t size_ = 0;
    size_t cap_ = 0;
};
