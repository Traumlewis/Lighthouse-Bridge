#pragma once
#include <unistd.h>
#include <string>
#include <cstring>
#include <cstdint>
#include <utility>
enum HTTPMethod { HTTP_GET, HTTP_POST };
class String : public std::string {
public:
  using std::string::string;
  bool reserve(size_t n) { std::string::reserve(n); return true; }
  bool concat(const String& s) { append(s); return true; }
  bool concat(const char* p,size_t n) { append(p,n); return true; }
};
struct NetworkClient {
  int socket=-1;
  int fd() const { return socket; }
  void stop() { if (socket>=0) close(socket); socket=-1; }
};
struct NetworkServer {
  static int pending;
  explicit NetworkServer(uint16_t) {}
  void begin() {}
  NetworkClient accept() { return {std::exchange(pending,-1)}; }
};
