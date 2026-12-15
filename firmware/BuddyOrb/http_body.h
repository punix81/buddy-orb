#pragma once
#include <HTTPClient.h>

// Une seule requete active par firmware. HTTPClient decode aussi le chunked.
class JsonBody : public Stream {
  char data[6145];
  size_t used = 0;
 public:
  size_t write(uint8_t c) override { return write(&c, 1); }
  size_t write(const uint8_t* p, size_t n) override {
    if (n >= sizeof(data) - used || memchr(p, 0, n)) return 0;
    memcpy(data + used, p, n);
    used += n;
    return n;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
  const char* receive(HTTPClient& http) {
    used = 0;
    int size = http.getSize();
    if (size >= int(sizeof(data)) || http.writeToStream(this) <= 0 ||
        (size >= 0 && size != int(used))) return "";
    data[used] = 0;
    return data;
  }
};

inline const char* readJsonBody(HTTPClient& http) {
  static JsonBody body;
  return body.receive(http);
}
