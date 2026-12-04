#include "net.h"
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <algorithm>
#include <esp_heap_caps.h>
#include <mbedtls/platform.h>

static void *tlsCalloc(size_t count, size_t size) {
  if (size && count > SIZE_MAX / size) return nullptr;
  // All of TLS goes to PSRAM, not just the big record buffers: a handshake also makes hundreds of small
  // allocations (certificate parsing, bignums) and with a few fetches in a row they used to drain internal RAM
  // to a few hundred bytes, which is when the Wi-Fi driver ran out and rebooted the clock. Internal RAM is only
  // the fallback.
  if (void *buffer = heap_caps_calloc(count, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)) return buffer;
  return heap_caps_calloc(count, size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}

void netInitTls() {
  if (psramFound()) mbedtls_platform_set_calloc_free(tlsCalloc, heap_caps_free);
}

static void prep(NetworkClientSecure &client) {
  // Verify ESPN / Yahoo certificates against the root CA bundle built into the ESP32 core.
  client.useBuiltinCACertBundle();
}

// Read the whole body into PSRAM first, then parse. Parsing straight off the TLS stream gave up
// ("IncompleteInput") whenever the network paused mid-download on big responses like ESPN's.
static bool chunkedComplete(const char *buf, size_t len);
static char *readBody(HTTPClient &http, size_t &len, bool chunked = false) {
  NetworkClient *s = http.getStreamPtr();
  int expected = http.getSize();  // -1 if the server didn't say
  size_t cap = expected > 0 ? expected + 1 : 64 * 1024;
  char *buf = (char *)ps_malloc(cap);
  if (!buf) return nullptr;
  len = 0;
  uint32_t last = millis();
  while (expected < 0 || (int)len < expected) {
    int avail = s->available();
    if (avail > 0) {
      if (len + avail + 1 > cap) {
        size_t ncap = std::max(cap * 2, len + avail + 1);
        char *nb = (char *)ps_realloc(buf, ncap);
        if (!nb) break;
        buf = nb;
        cap = ncap;
      }
      len += s->readBytes(buf + len, avail);
      last = millis();
      if (chunked && chunkedComplete(buf, len)) break;  // a kept-alive connection never closes by itself
    } else if (!s->connected() || millis() - last > 15000) {
      break;  // server closed the connection, or nothing for 15 s
    } else {
      delay(2);
    }
  }
  buf[len] = 0;
  if (chunked) expected = -1;
  if (expected > 0 && (int)len < expected) Serial.printf("[net] short body: %u of %d bytes\n", (unsigned)len, expected);
  return buf;
}

// for the log: the query often holds an API key (TomTom), so leave it out
static String forLog(const String &url) {
  int q = url.indexOf('?');
  return q < 0 ? url : url.substring(0, q) + "?...";
}

// ---- connection reuse: one refresh pass makes several requests to the same host in a row (ESPN per league, Yahoo,
// Microsoft Graph...). Each new TLS connection costs a handshake of ~1-2 s and a burst of memory, so the last few
// hosts keep their connection open (HTTP/1.1 keep-alive) for a short while. Only one task at a time uses the
// pool; anyone else, and any retry, gets a fresh connection.
static const int POOL_N = 3;
static const uint32_t POOL_IDLE_MS = 20000;  // servers drop idle keep-alive connections after 5-60 s anyway
struct PoolConn {
  String host;
  NetworkClientSecure *client = nullptr;
  HTTPClient *http = nullptr;  // kept too: its destructor closes the connection
  uint32_t usedAt = 0;
};
static PoolConn pool[POOL_N];
static SemaphoreHandle_t poolMtx = nullptr;

static String hostOf(const String &url) {
  int a = url.indexOf("://");
  a = a < 0 ? 0 : a + 3;
  int b = a;
  while (b < (int)url.length() && url[b] != '/' && url[b] != '?') b++;
  return url.substring(a, b);
}
static void poolDrop(PoolConn &pc) {
  delete pc.http;
  pc.http = nullptr;
  if (pc.client) {
    pc.client->stop();
    delete pc.client;
  }
  pc.client = nullptr;
  pc.host = "";
}
static PoolConn &poolFor(const String &host) {  // call with poolMtx held
  PoolConn *oldest = &pool[0];
  for (auto &pc : pool) {
    if (pc.client && millis() - pc.usedAt > POOL_IDLE_MS) poolDrop(pc);  // let stale ones go, free their memory
    if (pc.client && pc.host == host) return pc;
  }
  for (auto &pc : pool) {
    if (!pc.client) {
      oldest = &pc;
      break;
    }
    if (pc.usedAt < oldest->usedAt) oldest = &pc;
  }
  poolDrop(*oldest);
  oldest->client = new NetworkClientSecure();
  oldest->http = new HTTPClient();
  prep(*oldest->client);
  oldest->host = host;
  return *oldest;
}

// Chunked bodies (HTTP/1.1): undo the chunk framing in place. Returns false if the framing is broken.
static bool dechunk(char *buf, size_t &len) {
  size_t in = 0, out = 0;
  for (;;) {
    size_t eol = in;
    while (eol + 1 < len && !(buf[eol] == '\r' && buf[eol + 1] == '\n')) eol++;
    if (eol + 1 >= len) return false;
    size_t n = strtoul(buf + in, nullptr, 16);
    in = eol + 2;
    if (n == 0) break;
    if (in + n > len) return false;
    memmove(buf + out, buf + in, n);
    out += n;
    in += n + 2;  // the chunk's trailing CRLF
  }
  len = out;
  buf[len] = 0;
  return true;
}
// chunked: everything up to and including the final "0" chunk and its blank line has arrived
static bool chunkedComplete(const char *buf, size_t len) {
  size_t in = 0;
  for (;;) {
    size_t eol = in;
    while (eol + 1 < len && !(buf[eol] == '\r' && buf[eol + 1] == '\n')) eol++;
    if (eol + 1 >= len) return false;
    size_t n = strtoul(buf + in, nullptr, 16);
    in = eol + 2;
    if (n == 0) return len >= in + 2 && buf[len - 2] == '\r' && buf[len - 1] == '\n';
    in += n + 2;
    if (in > len) return false;
  }
}

// One GET. pooled: over the kept-alive connection for this host (HTTP/1.1), else a one-off connection (HTTP/1.0,
// closed after). Returns the HTTP code; on 200 the body is in *body (PSRAM, caller frees).
static int getOnce(const String &url, const char *bearer, HTTPClient &http, NetworkClientSecure &client, bool pooled,
                   char **body, size_t &len) {
  http.useHTTP10(!pooled);  // HTTP/1.0: no chunked encoding, no keep-alive
  http.setReuse(pooled);
  http.setTimeout(20000);
  http.setUserAgent("PixelPressbox/1.0 (ESP32 desk clock)");  // Wikipedia and icanhazdadjoke ask for one
  if (!http.begin(client, url)) return -1;
  static const char *KEYS[] = {"Transfer-Encoding"};
  http.collectHeaders(KEYS, 1);
  http.addHeader("Accept", "application/json");
  if (bearer) http.addHeader("Authorization", String("Bearer ") + bearer);
  int code = http.GET();
  *body = nullptr;
  if (code == 200) {
    bool chunked = http.header("Transfer-Encoding").equalsIgnoreCase("chunked");
    *body = readBody(http, len, chunked);
    if (*body && chunked && !dechunk(*body, len)) {
      free(*body);
      *body = nullptr;
    }
    if (!*body) code = -3;
  }
  if (code != 200) client.stop();  // don't keep a connection in an unknown state
  http.end();                      // keeps the connection open when pooled and the server allows it
  return code;
}

int httpGetJson(const String &url, JsonDocument &doc, const JsonDocument *filter, const char *bearer) {
  if (!poolMtx) poolMtx = xSemaphoreCreateMutex();  // first call comes from setup / the net task
  char *body = nullptr;
  size_t len = 0;
  int code;
  bool pooled = poolMtx && xSemaphoreTake(poolMtx, 0) == pdTRUE;
  if (pooled) {
    PoolConn &pc = poolFor(hostOf(url));
    bool reused = pc.client->connected();
    code = getOnce(url, bearer, *pc.http, *pc.client, true, &body, len);
    if (code < 0 && reused) {  // the server had quietly closed the kept connection: once more on a new one
      pc.client->stop();
      code = getOnce(url, bearer, *pc.http, *pc.client, true, &body, len);
    }
    pc.usedAt = millis();
    if (!pc.client->connected()) poolDrop(pc);
    xSemaphoreGive(poolMtx);
  } else {
    NetworkClientSecure client;
    prep(client);
    HTTPClient http;
    code = getOnce(url, bearer, http, client, false, &body, len);
  }
  if (code == 200) {
    DeserializationError err = filter
        ? deserializeJson(doc, body, len, DeserializationOption::Filter(*filter),
                          DeserializationOption::NestingLimit(JSON_NESTING))
        : deserializeJson(doc, body, len, DeserializationOption::NestingLimit(JSON_NESTING));
    if (err) {
      Serial.printf("JSON error %s (%u bytes) for %s\n", err.c_str(), (unsigned)len, forLog(url).c_str());
      code = -2;
    }
  } else {
    Serial.printf("[net] HTTP %d for %s\n", code, forLog(url).c_str());
  }
  free(body);
  return code;
}

int httpPostFormJson(const String &url, const String &body, const String &authHeader, JsonDocument &doc) {
  NetworkClientSecure client;
  prep(client);
  HTTPClient http;
  http.useHTTP10(true);
  http.setTimeout(20000);
  http.setUserAgent("PixelPressbox/1.0 (ESP32 desk clock)");  // Wikipedia and icanhazdadjoke ask for one
  if (!http.begin(client, url)) return -1;
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  if (authHeader.length()) http.addHeader("Authorization", authHeader);
  int code = http.POST(body);
  if (code < 0) {
    char detail[160] = {};
    int tlsCode = client.lastError(detail, sizeof detail);
    Serial.printf("[net] POST transport error %d, TLS %d %s\n", code, tlsCode, detail);
  }
  if (code > 0) {
    size_t len = 0;
    char *resp = readBody(http, len);
    if (!resp) return http.end(), -3;
    DeserializationError err = deserializeJson(doc, resp, len, DeserializationOption::NestingLimit(JSON_NESTING));
    free(resp);
    if (err) code = -2;
  }
  http.end();
  return code;
}

String urlEncode(const String &s) {
  static const char *hex = "0123456789ABCDEF";
  String o;
  o.reserve(s.length() * 3);
  for (unsigned i = 0; i < s.length(); i++) {
    char c = s[i];
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.' || c == '~') o += c;
    else {
      o += '%';
      o += hex[((unsigned char)c) >> 4];
      o += hex[((unsigned char)c) & 15];
    }
  }
  return o;
}
