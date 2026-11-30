#pragma once
// Fake flash file system: there is none, so runs are only kept in memory.
#include <cstddef>
#include <cstdint>
class File {
 public:
  explicit operator bool() const { return false; }
  size_t read(uint8_t*, size_t) { return 0; }
  size_t write(const uint8_t*, size_t) { return 0; }
  void close() {}
};
struct FakeFS {
  bool begin(bool) { return false; }
  File open(const char*, const char*) { return File(); }
  bool exists(const char*) { return false; }
  bool remove(const char*) { return false; }
  bool rename(const char*, const char*) { return false; }
};
extern FakeFS LittleFS;
