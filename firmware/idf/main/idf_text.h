#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

// Checked text buffer. Capacity excludes the terminator, including for NVS reads.
class String {
  char *ptr = nullptr;
  size_t used = 0, cap = 0;

protected:
  void setLen(size_t n) {
    if (ptr && n <= cap) {
      ptr[n] = 0;
      used = n;
    }
  }

public:
  String() = default;
  String(const char *s) {
    if (s)
      concat(s);
  }
  String(const String &s) { concat(s); }
  String(String &&s) noexcept { swap(s); }
  explicit String(unsigned n) {
    char b[12];
    snprintf(b, sizeof b, "%u", n);
    concat(b);
  }
  ~String() { free(ptr); }
  void swap(String &s) {
    std::swap(ptr, s.ptr);
    std::swap(used, s.used);
    std::swap(cap, s.cap);
  }
  String &operator=(String s) {
    swap(s);
    return *this;
  }
  const char *c_str() const { return ptr ? ptr : ""; }
  char *begin() { return ptr; }
  size_t length() const { return used; }
  size_t size() const { return used; }
  bool isEmpty() const { return !used; }
  char operator[](size_t i) const { return i < used ? ptr[i] : 0; }
  bool reserve(size_t n) {
    if (n == SIZE_MAX)
      return false;
    if (ptr && n <= cap)
      return true;
    char *next = static_cast<char *>(realloc(ptr, n + 1));
    if (!next)
      return false;
    ptr = next;
    cap = n;
    ptr[used] = 0;
    return true;
  }
  bool concat(const char *s, size_t n) {
    if (!n)
      return true;
    if (!s || n > SIZE_MAX - used)
      return false;
    // A caller can append a slice of this same buffer across realloc.
    const uintptr_t offset = uintptr_t(s) - uintptr_t(ptr);
    const bool internal = ptr && offset <= used;
    if (internal && n > used - offset)
      return false;
    if (used + n > cap && !reserve((used + n) | 15) && !reserve(used + n))
      return false;
    memmove(ptr + used, internal ? ptr + offset : s, n);
    setLen(used + n);
    return true;
  }
  bool concat(const uint8_t *s, size_t n) { return concat(reinterpret_cast<const char *>(s), n); }
  bool concat(const char *s) { return s && concat(s, strlen(s)); }
  bool concat(const String &s) { return concat(s.c_str(), s.length()); }
  String &operator+=(char c) {
    concat(&c, 1);
    return *this;
  }
  String &operator+=(const char *s) {
    concat(s);
    return *this;
  }
  String &operator+=(const String &s) {
    concat(s);
    return *this;
  }
  friend String operator+(String a, const String &b) {
    a += b;
    return a;
  }
  bool operator==(const char *s) const {
    return s && used == strlen(s) && !memcmp(c_str(), s, used);
  }
  bool operator==(const String &s) const {
    return used == s.used && !memcmp(c_str(), s.c_str(), used);
  }
  bool startsWith(const char *s) const { return !strncmp(c_str(), s, strlen(s)); }
  void remove(size_t i) {
    if (i < used)
      setLen(i);
  }
  String substring(size_t a, size_t b) const {
    String out;
    if (a < b && a < used)
      out.concat(ptr + a, std::min(b, used) - a);
    return out;
  }
  void replace(const char *from, const char *to) {
    String result;
    const char *start = c_str();
    if (!*from)
      return;
    while (const char *pos = strstr(start, from)) {
      if (!result.concat(start, pos - start) || !result.concat(to))
        return;
      start = pos + strlen(from);
    }
    if (result.concat(start))
      swap(result);
  }
};
