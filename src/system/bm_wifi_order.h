#pragma once
#include <stddef.h>
#include <initializer_list>

// One entry per configured network, visible first. Do not lose hidden SSIDs.
template <size_t N>
size_t bmWifiOrder(const bool (&used)[N], const bool (&visible)[N], int last, int (&out)[N]) {
  size_t count = 0;
  for (bool seen : {true, false}) {
    if (last >= 0 && last < (int)N && used[last] && visible[last] == seen) out[count++] = last;
    for (int i = 0; i < (int)N; ++i)
      if (i != last && used[i] && visible[i] == seen) out[count++] = i;
  }
  return count;
}
