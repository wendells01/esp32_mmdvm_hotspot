#pragma once
#include <stdint.h>
#include <string.h>
#include <strings.h>

// Only the built-in BM HAMNET address, the default hub and numbered BM masters.
// Never send the personal hotspot password challenge to an arbitrary imported host.
inline bool bmHostAllowed(const char *host) {
  if (!host) return false;
  if (!strcasecmp(host, "api.brandmeister.network") || !strcmp(host, "44.148.230.201")) return true;
  unsigned n = 0;
  while (host[n] >= '0' && host[n] <= '9') ++n;
  return n >= 3 && n <= 5 && !strcasecmp(host + n, ".master.brandmeister.network");
}

inline unsigned bmRetryMs(unsigned refusals) {
  return refusals == 0 ? 5000 : refusals == 1 ? 30000 : refusals == 2 ? 60000 : 120000;
}

// Adapt only between calls. One poor call restores the original cushion.
struct BmAudio {
  uint32_t gaps = 0, fills = 0, drops = 0, packets = 0;
  uint8_t clean = 0;
  void start() {
    if (gaps || fills || drops) clean = 0;
    else if (packets >= 50 && clean < 3) ++clean;
    packets = gaps = fills = drops = 0;
  }
  static unsigned stallMs(unsigned prefillMs, bool alreadyFilled) {
    return alreadyFilled ? 360 : prefillMs;
  }
  unsigned prefill(bool adaptive) const { return adaptive && clean >= 3 ? 4 : 6; }
};

inline bool bmActivePacket(const uint8_t *p, int n) {
  return (n >= 7 && !memcmp(p, "MSTPONG", 7)) || (n == 55 && !memcmp(p, "DMRD", 4));
}
