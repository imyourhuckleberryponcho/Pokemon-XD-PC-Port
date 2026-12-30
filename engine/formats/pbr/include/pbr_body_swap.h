#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace pbr {
namespace swap {

using Bytes = std::vector<uint8_t>;

enum class Attach { None = 0, Full = 1, ArmOnly = 2 };

struct OwnMotion {
  int slot;
  int motion;
  std::vector<int> times;
};

struct BattleJob {
  const Bytes* pkx;
  std::string key;
  bool attach;
  bool hold_arms;
  std::vector<OwnMotion> own;
  int ease = -1;
  int ease_frames = 0;
  Bytes out;
};

struct RetargetResult {
  Bytes model;
  std::string log;
};

Bytes fit_rider(const Bytes& scene, const std::string& key, const Bytes& source, const std::string& name);
RetargetResult retarget_model(const Bytes& body, const std::string& body_name, const Bytes& donor, const std::string& donor_key, Attach attach,
                              const Bytes* attach_from, const std::string& scale_text, std::vector<BattleJob>* jobs, const Bytes* rest_from = nullptr,
                              const std::string& rest_key = std::string(), bool native_field = false, bool tuck = false);

Bytes battle_from_own(const Bytes& own, const Bytes& donor, const Bytes& extra, const std::map<int, int>& places);

Bytes battle_aura(const Bytes& own, const Bytes& donor);

std::vector<long long> part_map(const Bytes& body, const std::string& body_name, const Bytes& donor, const std::string& donor_key);

}
}
