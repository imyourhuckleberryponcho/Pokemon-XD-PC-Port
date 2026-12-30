#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace engine::make {
struct MotionKey {
  int slot, bone, channel, frame;
  double offset;
};
struct SkinWeightStroke {
  int source,target,percent;
  double radius;
  std::vector<std::array<double,3>> points;
};
struct SkinRecipe {
  int textureSize = 128;
  std::map<int, std::string> clips;
  std::vector<MotionKey> keys;
  double scale = 1;
  int yaw = 0, pitch = 0;
  bool fitHeight = false;
  bool autoRig = false;
  std::vector<int> boneMap;
  std::map<int, std::pair<int, int>> weightEdits;
  std::vector<SkinWeightStroke> weightStrokes;
};
struct SkinBoneMatch {
  std::string name;
  int parent = -1;
  int suggested = -1;
};
struct SkinBoneReview {
  std::vector<int> baseParents;
  std::vector<SkinBoneMatch> source;
};
SkinBoneReview InspectSkinBones(const std::vector<uint8_t>& base, const std::vector<uint8_t>& glb);
std::vector<std::string> SkinClips(const std::vector<uint8_t>& file);
std::vector<uint8_t> ExportSkin(const std::vector<uint8_t>& base, const std::vector<uint8_t>& glb, const SkinRecipe& recipe);
std::vector<uint8_t> ApplySkin(const std::vector<uint8_t>& base, std::vector<uint8_t> asset);
}
