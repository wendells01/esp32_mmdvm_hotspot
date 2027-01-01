#include "src/mmdvm/bm_policy.h"
#include "src/system/bm_wifi_order.h"
#include <cassert>
#include <cstdio>
int main() {
  assert(bmHostAllowed("7242.master.brandmeister.network"));
  assert(bmHostAllowed("API.BRANDMEISTER.NETWORK"));
  assert(bmHostAllowed("44.148.230.201"));
  for (auto s : {"", "tgif.network", "master.brandmeister.network", "7242.master.brandmeister.network.example",
                 "invalid.brandmeister.network", "127.0.0.1", "7242.master.brandmeister.network:62031"})
    assert(!bmHostAllowed(s));
  assert(bmRetryMs(0) == 5000 && bmRetryMs(1) == 30000 && bmRetryMs(2) == 60000 && bmRetryMs(1000) == 120000);
  uint8_t d[60] = {};
  memcpy(d, "DMRD", 4);
  assert(!bmActivePacket(d, 54) && !bmActivePacket(d, 56) && bmActivePacket(d, 55));
  memcpy(d, "MSTPONG", 7);
  assert(!bmActivePacket(d, 6) && bmActivePacket(d, 11));
  assert(!bmActivePacket((const uint8_t*)"unknown", 7));
  BmAudio audio;
  for (int i = 0; i < 3; ++i) {
    assert(audio.prefill(true) == 6);
    audio.packets = 50;
    audio.start();
  }
  assert(audio.prefill(true) == 4 && audio.prefill(false) == 6);
  assert(BmAudio::stallMs(240, false) == 240);
  assert(BmAudio::stallMs(240, true) == 360);
  assert(BmAudio::stallMs(360, false) == 360);
  audio.fills = 1;
  audio.start();
  assert(audio.prefill(true) == 6);
  for (int mask = 0; mask < 64; ++mask) for (int scan = 0; scan < 64; ++scan)
    for (int last = -1; last <= 6; ++last) {
      bool used[6], visible[6];
      int order[6];
      for (int i = 0; i < 6; ++i) { used[i] = mask & (1 << i); visible[i] = scan & (1 << i); }
      auto n = bmWifiOrder(used, visible, last, order);
      assert(n <= 6);
      int seen = 0, prev = -1;
      for (size_t i = 0; i < n; ++i) {
        int slot = order[i];
        assert(slot >= 0 && slot < 6 && !(seen & (1 << slot)));
        seen |= 1 << slot;
        int score = (visible[slot] ? 0 : 10) + (slot == last ? 0 : slot + 1);
        assert(score > prev);
        prev = score;
      }
      assert(seen == mask);
    }
  puts("BM TFT: policy, jitter and 32768 Wi-Fi combinations passed");
}
