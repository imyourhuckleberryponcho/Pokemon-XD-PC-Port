#include "../audio/big_copy.h"

#include <vector>

static int sFailed = 0;
static void check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) sFailed++;
}

int main() {
  std::vector<uint8_t> from(0x01000000);
  for (size_t i = 0; i < from.size(); i++) from[i] = static_cast<uint8_t>(i * 7 + (i >> 11));
  BigCopy a;
  check(a.empty() && a.data() == nullptr, "empty at first");
  check(a.assign(from.data(), from.size()) && a.size() == from.size(), "16 MB taken");
  check(std::memcmp(a.data(), from.data(), from.size()) == 0, "the same bytes");
  check(reinterpret_cast<uintptr_t>(a.data()) >= 0x100000000ull, "above 4 GB");
  const uint8_t* at = a.data();
  check(a.assign(from.data() + 1, from.size() - 1) && a.data()[0] == from[1], "another size");
  check(a.assign(from.data(), from.size()), "and back");
  at = a.data();
  check(a.resize(from.size()) && a.data() == at, "the same size keeps its memory");
  BigCopy b = std::move(a);
  check(b.data() == at && a.empty(), "moved");
  check(!b.resize(SIZE_MAX / 2) && b.empty() && b.data() == nullptr, "an impossible size is refused, not the end");
  check(b.assign(from.data(), 100) && b.data()[99] == from[99], "usable again after that");
  bool all = true;
  for (int i = 0; i < 2000; i++) {
    BigCopy c;
    all = all && c.resize(0x02800000);
  }
  check(all, "2000 times 40 MB, given back each time");
  std::printf(sFailed == 0 ? "ALL OK\n" : "%d FAILED\n", sFailed);
  return sFailed == 0 ? 0 : 1;
}
