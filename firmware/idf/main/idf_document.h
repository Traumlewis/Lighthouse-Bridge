#pragma once
#include "idf_text.h"
#include <limits>
#include <memory>
#include <string>
#include <type_traits>

// The Rust reader and writer borrow this pool. A view never owns its node.
// Input strings live in the request or in the document's owned input copy.
struct DocNode {
  const char *key;
  uintptr_t data;
  uint16_t len, first, next;
  uint8_t kind, reserved;
};
static_assert(sizeof(DocNode) == 2 * sizeof(uintptr_t) + 8);
constexpr size_t JSON_OBJECT_SIZE(size_t n) { return n * sizeof(DocNode); }
constexpr size_t JSON_ARRAY_SIZE(size_t n) { return JSON_OBJECT_SIZE(n); }
extern "C" uint8_t lh_document_parse(char *, size_t, DocNode *, DocNode *,
                                     uint16_t, uint16_t *, const DocNode *,
                                     uint16_t);
extern "C" bool lh_document_write(const DocNode *, const DocNode *, uint16_t,
                                  void *,
                                  bool (*)(void *, const uint8_t *, size_t));

struct DocPool {
  DocNode *nodes;
  size_t bytes;
  uint16_t used = 0, strings = 0;
  bool failed = false;
  DocNode *get(uint16_t i) const { return i ? nodes + i - 1 : nullptr; }
  DocNode *append(DocNode *parent, const char *key) {
    if (!parent || JSON_OBJECT_SIZE(used + 1) + strings > bytes) {
      failed = true;
      return nullptr;
    }
    auto *link = &parent->first;
    while (*link)
      link = &get(*link)->next;
    *link = ++used;
    auto *n = get(used);
    *n = {};
    n->key = key;
    return n;
  }
  const char *copy(const char *s, size_t len) {
    if (len >= bytes - strings - JSON_OBJECT_SIZE(used)) {
      failed = true;
      return nullptr;
    }
    strings += len + 1;
    auto *p = reinterpret_cast<char *>(nodes) + bytes - strings;
    memcpy(p, s, len + 1);
    return p;
  }
};
struct JsonString {
  const char *ptr;
  size_t length;
  size_t size() const { return length; }
  const char *c_str() const { return ptr; }
  explicit operator bool() const { return ptr != nullptr; }
};
struct JsonObject;
struct JsonArray;
using JsonObjectConst = JsonObject;
using JsonArrayConst = JsonArray;
class JsonVariantConst {
protected:
  DocPool *pool;
  DocNode *node;
  DocNode *parent = nullptr;
  const char *key = nullptr;
  void set(uint8_t kind, uintptr_t data = 0, size_t length = 0) {
    if (!node)
      node = pool->append(parent, key);
    if (node)
      *node = {node->key, data, uint16_t(length), 0, node->next, kind, 0};
  }
  void text(const char *s, size_t n, bool copy) {
    if (s && copy)
      s = pool->copy(s, n);
    set(s ? 3 : 0, reinterpret_cast<uintptr_t>(s), s ? n : 0);
  }

public:
  JsonVariantConst(DocPool *p, DocNode *n) : pool(p), node(n) {}
  bool isNull() const { return !node || !node->kind; }
  size_t size() const {
    size_t n = 0;
    for (auto *f = node ? pool->get(node->first) : nullptr; f;
         f = pool->get(f->next))
      ++n;
    return n;
  }
  JsonVariantConst operator[](const char *name) const {
    JsonVariantConst result(pool, nullptr);
    if (node && node->kind == 1) {
      for (auto *f = pool->get(node->first); f; f = pool->get(f->next))
        if (!strcmp(f->key, name))
          return {pool, f};
      result.parent = node;
      result.key = name;
    }
    return result;
  }
  JsonVariantConst operator[](int i) const { return (*this)[unsigned(i)]; }
  JsonVariantConst operator[](unsigned index) const {
    auto *f = node && node->kind == 2 ? pool->get(node->first) : nullptr;
    while (f && index--)
      f = pool->get(f->next);
    return {pool, f};
  }
  bool containsKey(const char *name) const {
    return (*this)[name].node != nullptr;
  }
  void remove(const char *name) {
    if (!node || node->kind != 1)
      return;
    auto *link = &node->first;
    while (auto *f = pool->get(*link)) {
      if (!strcmp(f->key, name)) {
        *link = f->next;
        return;
      }
      link = &f->next;
    }
  }
  template <class T> bool is() const {
    if (!node)
      return false;
    if constexpr (std::is_same_v<T, JsonObject>)
      return node->kind == 1;
    else if constexpr (std::is_same_v<T, JsonArray>)
      return node->kind == 2;
    else if constexpr (std::is_same_v<T, const char *>)
      return node->kind == 3;
    else if constexpr (std::is_same_v<T, bool>)
      return node->kind == 6;
    else if constexpr (std::is_integral_v<T>)
      return (node->kind == 4 &&
              node->data <= uintptr_t(std::numeric_limits<T>::max())) ||
             (node->kind == 5 && std::is_signed_v<T> &&
              node->data <= uintptr_t(std::numeric_limits<T>::max()) + 1);
    else
      return false;
  }
  template <class T> T as() const {
    if constexpr (std::is_same_v<T, JsonVariantConst>)
      return *this;
    else if constexpr (std::is_same_v<T, JsonObject> ||
                       std::is_same_v<T, JsonArray>)
      return T(pool, is<T>() ? node : nullptr);
    else if constexpr (std::is_same_v<T, const char *>)
      return is<T>() ? reinterpret_cast<const char *>(node->data) : nullptr;
    else if constexpr (std::is_same_v<T, JsonString>)
      return {as<const char *>(), is<const char *>() ? size_t(node->len) : 0};
    else if constexpr (std::is_same_v<T, String>) {
      String s;
      if (is<const char *>())
        s.concat(as<const char *>(), node->len);
      return s;
    } else
      return is<T>() ? T(node->kind == 5 ? 0 - node->data : node->data) : T{};
  }
  operator const char *() const { return as<const char *>(); }
  operator String() const { return as<String>(); }
  template <class T, std::enable_if_t<std::is_integral_v<T>, int> = 0>
  operator T() const {
    return as<T>();
  }
  bool operator==(const char *s) const { return !(*this != s); }
  bool operator==(int i) const { return !(*this != i); }
  bool operator!=(int i) const { return !is<int>() || as<int>() != i; }
  bool operator!=(const char *s) const {
    return !is<const char *>() || node->len != strlen(s) ||
           strcmp(as<const char *>(), s);
  }
  const char *operator|(const char *s) const {
    return is<const char *>() ? as<const char *>() : s;
  }
  template <class T, std::enable_if_t<std::is_integral_v<T>, int> = 0>
  void operator=(T n) {
    if constexpr (std::is_same_v<T, bool>)
      set(6, n);
    else if constexpr (std::is_signed_v<T>) {
      if (n < 0)
        set(5, 0 - uintptr_t(n));
      else
        set(4, n);
    } else
      set(4, n);
  }
  void operator=(std::nullptr_t) { set(0); }
  void operator=(const std::string &s) { text(s.c_str(), s.length(), true); }
  void operator=(const String &s) { text(s.c_str(), s.length(), true); }
  void operator=(const char *s) { text(s, s ? strlen(s) : 0, false); }
  template <size_t N> void operator=(char (&s)[N]) { text(s, strlen(s), true); }
  JsonArray createNestedArray(const char *);
  JsonObject createNestedObject(const char *name = nullptr);
};
struct JsonObject : JsonVariantConst {
  using JsonVariantConst::JsonVariantConst;
};
struct JsonArray : JsonVariantConst {
  using JsonVariantConst::JsonVariantConst;
  void add(int v) {
    JsonVariantConst item(pool, pool->append(node, nullptr));
    item = v;
  }
  struct Iterator {
    DocPool *pool;
    DocNode *current;
    bool operator!=(Iterator other) const { return current != other.current; }
    void operator++() { current = pool->get(current->next); }
    JsonVariantConst operator*() const { return {pool, current}; }
  };
  Iterator begin() const {
    return {pool, node ? pool->get(node->first) : nullptr};
  }
  Iterator end() const { return {pool, nullptr}; }
};
inline JsonArray JsonVariantConst::createNestedArray(const char *name) {
  auto field = (*this)[name];
  field.set(2);
  return field.as<JsonArray>();
}
inline JsonObject JsonVariantConst::createNestedObject(const char *name) {
  auto field = name ? (*this)[name]
                    : JsonVariantConst(pool, pool->append(node, nullptr));
  field.set(1);
  return field.as<JsonObject>();
}
struct JsonDocument : JsonVariantConst {
  DocPool storage;
  DocNode root{};
  String input;
  JsonDocument(DocNode *p, size_t bytes)
      : JsonVariantConst(&storage, &root), storage{p, p ? bytes : 0} {
    clear();
  }
  JsonDocument(const JsonDocument &) = delete;
  void clear() {
    storage.used = storage.strings = 0;
    storage.failed = false;
    root = {};
    root.kind = 1;
    input = String();
  }
  bool overflowed() const { return storage.failed; }
  size_t capacity() const { return storage.bytes; }
  template <class T> T to() {
    clear();
    root.kind = std::is_same_v<T, JsonObject> ? 1 : 2;
    return as<T>();
  }
  uint8_t parse(char *data, size_t n, const JsonDocument *filter = nullptr) {
    return lh_document_parse(data, n, &root, storage.nodes,
                             capacity() / sizeof(DocNode), &storage.used,
                             filter ? filter->storage.nodes : nullptr,
                             filter ? filter->storage.used : 0);
  }
  bool write(void *ctx, bool (*sink)(void *, const uint8_t *, size_t)) const {
    return !overflowed() &&
           lh_document_write(&root, storage.nodes, storage.used, ctx, sink);
  }
};
template <size_t N> struct StaticJsonDocument : JsonDocument {
  DocNode slots[(N + sizeof(DocNode) - 1) / sizeof(DocNode)]{};
  StaticJsonDocument() : JsonDocument(slots, N) {}
};
struct DynamicJsonDocument : JsonDocument {
  explicit DynamicJsonDocument(size_t n)
      : JsonDocument(new (std::nothrow)
                         DocNode[(n + sizeof(DocNode) - 1) / sizeof(DocNode)]{},
                     n) {}
  ~DynamicJsonDocument() { delete[] storage.nodes; }
};
namespace DeserializationError {
constexpr int NoMemory = 2;
}
namespace DeserializationOption {
struct Filter {
  const JsonDocument *doc;
  explicit Filter(const JsonDocument &d) : doc(&d) {}
};
} // namespace DeserializationOption
inline int deserializeJson(JsonDocument &doc, char *s) {
  doc.clear();
  return doc.parse(s, s ? strlen(s) : 0);
}
inline int deserializeJson(JsonDocument &doc, const String &s) {
  doc.clear();
  doc.input = s;
  return doc.input.length() == s.length()
             ? doc.parse(doc.input.begin(), s.length())
             : DeserializationError::NoMemory;
}
inline int deserializeJson(JsonDocument &doc, const char *s) {
  return deserializeJson(doc, String(s));
}
inline int deserializeJson(JsonDocument &doc, String &&s) {
  doc.clear();
  doc.input = std::move(s);
  return doc.parse(doc.input.begin(), doc.input.length());
}
inline int deserializeJson(JsonDocument &doc, char *s, size_t length) {
  doc.clear();
  return doc.parse(s, length);
}
inline int deserializeJson(JsonDocument &doc, String &s,
                           DeserializationOption::Filter filter) {
  doc.clear();
  return doc.parse(s.begin(), s.length(), filter.doc);
}
inline size_t measureJson(const JsonDocument &doc) {
  size_t n = 0;
  return doc.write(&n,
                   [](void *p, const uint8_t *, size_t len) {
                     *static_cast<size_t *>(p) += len;
                     return true;
                   })
             ? n
             : 0;
}
template <class Writer>
bool serializeJson(const JsonDocument &doc, Writer &out) {
  return doc.write(&out, [](void *p, const uint8_t *s, size_t n) {
    return static_cast<Writer *>(p)->write(s, n) == n;
  });
}
