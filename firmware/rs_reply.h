#pragma once

extern "C" bool lh_api_reply(void*, bool (*)(void*, const uint8_t*, size_t), int32_t, const char*);

struct ApiReply {
  uint8_t bytes[128];
  size_t used = 0;

  static bool append(void* context, const uint8_t* data, size_t count) {
    auto& reply = *static_cast<ApiReply*>(context);
    if (count > sizeof(reply.bytes) - reply.used) return false;
    memcpy(reply.bytes + reply.used, data, count);
    reply.used += count;
    return true;
  }
};

static void sendApiReply(int code, const char* reason) {
  ApiReply reply;
  server.sendHeader("Cache-Control", "no-store");
  if (!lh_api_reply(&reply, ApiReply::append, code, reason)) {
    server.send(500, "application/json", "{\"error\":\"OUT_OF_MEMORY\"}");
    return;
  }
  server.setContentLength(reply.used);
  server.send(code, "application/json; charset=utf-8", "");
  if (server.writeBytes(reply.bytes, reply.used, false) != reply.used) server.client().stop();
}

void fail(int code, const char* reason) { sendApiReply(code, reason); }
void radioAccepted() { sendApiReply(202, nullptr); }
