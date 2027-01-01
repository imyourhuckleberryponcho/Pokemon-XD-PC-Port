#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <sys/mman.h>
#endif

class BigCopy {
public:
  BigCopy() = default;
  BigCopy(const BigCopy&) = delete;
  BigCopy& operator=(const BigCopy&) = delete;
  BigCopy(BigCopy&& o) noexcept { swap(o); }
  BigCopy& operator=(BigCopy&& o) noexcept {
    if (this != &o) {
      release();
      swap(o);
    }
    return *this;
  }
  ~BigCopy() { release(); }

  bool resize(size_t size) {
    if (size == size_) return true;
    release();
    if (size == 0) return true;
    data_ = static_cast<uint8_t*>(Take(size));
    if (data_ == nullptr) return false;
    size_ = size;
    return true;
  }
  bool assign(const void* from, size_t size) {
    if (!resize(size)) return false;
    if (size != 0) std::memcpy(data_, from, size);
    return true;
  }
  void release() {
    if (data_ != nullptr) Give(data_, size_);
    data_ = nullptr;
    size_ = 0;
  }
  uint8_t* data() { return data_; }
  const uint8_t* data() const { return data_; }
  size_t size() const { return size_; }
  bool empty() const { return size_ == 0; }

private:
  void swap(BigCopy& o) {
    std::swap(data_, o.data_);
    std::swap(size_, o.size_);
  }
  static bool Refused() {
    static const bool refused = [] {
      const char* v = std::getenv("XD_TEST_NO_BIG_COPY");
      return v != nullptr && v[0] == '1';
    }();
    return refused;
  }
  static void* Take(size_t size) {
    if (Refused()) return nullptr;
#ifdef _WIN32
    return VirtualAlloc(nullptr, size, MEM_RESERVE | MEM_COMMIT | MEM_TOP_DOWN, PAGE_READWRITE);
#else
    void* p = mmap(reinterpret_cast<void*>(uintptr_t{0x1000000000ull}), size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) return nullptr;
    if (reinterpret_cast<uintptr_t>(p) < uintptr_t{0x100000000ull}) {
      munmap(p, size);
      return nullptr;
    }
    return p;
#endif
  }
  static void Give(void* p, size_t size) {
#ifdef _WIN32
    (void)size;
    VirtualFree(p, 0, MEM_RELEASE);
#else
    munmap(p, size);
#endif
  }

  uint8_t* data_ = nullptr;
  size_t size_ = 0;
};
