#include <csignal>
#include <cassert>
#include <cstdint>
#include <fstream>
#include <thread>
#include <iostream>
static uint32_t ticks;
uint32_t millis() { return ticks; }
void delay(unsigned n) { ticks+=n; std::this_thread::yield(); }
extern "C" int lh_rs_pump() { return 0; }
#include <cstdarg>
struct FakeSerial {
  char line[200]{};
  void printf(const char* fmt,...) {
    va_list args;
    va_start(args,fmt);
    vsnprintf(line,sizeof(line),fmt,args);
    va_end(args);
  }
} Serial;
#define LH_RUST_HTTP 1
#include "matter_http.h"
int NetworkServer::pending=-1;
static MatterWebServer server(80);
static std::string payload;
static bool ended,aborted;
static std::string request(const std::string& input) {
  int fd[2];
  assert(socketpair(AF_UNIX,SOCK_STREAM,0,fd)==0);
  NetworkServer::pending=fd[0];
  const size_t initial=std::min(input.size(),size_t(512));
  assert(write(fd[1],input.data(),initial)==ssize_t(initial));
  std::thread sender([&]{
    for(size_t pos=initial;pos<input.size();) {
      auto n=write(fd[1],input.data()+pos,input.size()-pos);
      assert(n>0);
      pos+=n;
    }
    shutdown(fd[1],SHUT_WR);
  });
  server.handleClient();
  sender.join();
  std::string reply;
  char buf[256];
  for(ssize_t n;(n=read(fd[1],buf,sizeof(buf)))>0;) reply.append(buf,n);
  close(fd[1]);
  return reply;
}
#ifdef LH_NATIVE_ROUTES
static void stub(){server.send(404,"text/plain","missing");}
#include "native_bindings.h"
static bool deny=false;
static uint8_t lastPolicy=0;
#endif
int main(int argc,char** argv) {
#ifdef LH_NATIVE_ROUTES
  MatterWebServer setup(80);
  setup.setupRoutes();
  registerPortal(setup);
  setup.onNotFound(stub);
  setup.begin();
  registerDashboard(server);
  server.dashboardRoutes([](uint8_t policy){
    lastPolicy=policy;
    if (deny) server.send(401,"text/plain","denied");
    return !deny;
  });
#endif
  std::signal(SIGPIPE,SIG_IGN);
  server.on("/api/login",HTTP_POST,[]{
    assert(server.arg("plain")=="{}");
    assert(server.header("Cookie")=="s=123");
    server.sendHeader("Set-Cookie","s=456");
    server.send(200,"application/json","{}");
  });
  server.on("/api/status",HTTP_GET,[]{
    assert(server.header("Cookie").empty() && server.arg("plain").empty());
    assert(server.arg("memory")=="1");
    server.send(200,"text/plain","ready");
  });
  server.onNotFound([]{server.send(404,"text/plain","missing");});
  server.on("/api/ota",HTTP_POST,[]{
    assert(ended && !aborted);
    server.send(200,"text/plain","done");
  },[]{
    auto& chunk=server.upload();
    switch(chunk.status) {
      case 0: ended=aborted=false; payload.clear(); break;
      case 1: payload.append(reinterpret_cast<char*>(chunk.buf),chunk.currentSize); break;
      case 2: ended=true; break;
      case 3: aborted=true; break;
      default: assert(false);
    }
  });
  server.begin();
  int broken[2];
  assert(socketpair(AF_UNIX,SOCK_STREAM,0,broken)==0);
  server.client().socket=broken[0];
  server.beginDashboard(true);
  close(broken[1]);
  const uint8_t byte=42;
  assert(server.writeBytes(&byte,1,true)==0 && server.client().fd()<0);
  assert(strstr(Serial.line,"reason=socket") && strstr(Serial.line,"local_page=1"));

  auto a=request("POST /api/login HTTP/1.1\r\nHost: local\r\nCookie: s=123\r\nContent-Length: 2\r\n\r\n{}");
  assert(a.find("Set-Cookie: s=456\r\n\r\n{}")!=a.npos);
#ifdef LH_NATIVE_ROUTES
  assert(lastPolicy==4);
  deny=true;
  assert(request("GET /api/status HTTP/1.0\r\n\r\n").find("401")!=a.npos && lastPolicy==1);
  assert(request("GET /api/maintenance HTTP/1.0\r\n\r\n").find("401")!=a.npos && lastPolicy==2);
  assert(request("GET /wifi HTTP/1.0\r\n\r\n").find("404")!=a.npos);
  deny=false;
#endif
  auto b=request("GET /api/status?memory=1 HTTP/1.1\r\nHost: local\r\n\r\n");
  assert(b.find("Set-Cookie")==b.npos && b.find("Content-Length: 5\r\n\r\nready")!=b.npos);
  assert(request("GET /api/login HTTP/1.0\r\n\r\n").find("404")!=b.npos);
  std::string file(2048,'\0');
  if(argc>1) {
    std::ifstream in(argv[1],std::ios::binary);
    file.assign(std::istreambuf_iterator<char>(in),{});
    assert(file.size()>1000000);
  }
  for(bool raw:{true,false}) {
    std::string type=raw?"application/octet-stream":"multipart/form-data; boundary=TEST";
    auto body=raw?file:"--TEST\r\nContent-Disposition: form-data; name=\"firmware\"; filename=\"file\"\r\n\r\n"+file+"\r\n--TEST--\r\n";
    auto wire="POST /api/ota HTTP/1.1\r\nHost: local\r\nContent-Type: "+type+"\r\nContent-Length: "+std::to_string(body.size())+"\r\n\r\n"+body;
    assert(request(wire).find("done")!=a.npos && payload==file);
    wire.pop_back();
    assert(request(wire).find("400")!=a.npos && aborted && !ended);
  }
  std::cout<<"Dashboard socket and both upload formats passed. File bytes: "<<file.size()<<std::endl;
}
