#include <game/peoplework.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace xd::people {

void LogAll(const char* where);
uint32_t ObjectOf(const void* work) { return work != nullptr ? static_cast<const PeopleWorkLayout*>(work)->objectID : 0u; }
bool InUse(const void* work) { return work != nullptr && static_cast<const PeopleWorkLayout*>(work)->used != 0 && static_cast<const PeopleWorkLayout*>(work)->model != nullptr; }
bool OwnsFile(const void* work) { return work != nullptr && static_cast<const PeopleWorkLayout*>(work)->ownsRes != 0; }
void DontOwnFile(void* work) {
  if (work != nullptr) static_cast<PeopleWorkLayout*>(work)->ownsRes = 0;
}

}

extern "C" {
void* peopleBiosGetWorkPtr(int32_t index);
int32_t peopleBiosGetMaxNum(void);
void floorFreeResource(uint32_t group, uint32_t id);
void* GSresGetResource(uint32_t group, uint32_t id);
}

namespace {
bool ShownByAnotherPerson(uint32_t objectID) {
  const int32_t n = peopleBiosGetMaxNum();
  for (int32_t i = 0; i < n; i++) {
    const auto* w = static_cast<const PeopleWorkLayout*>(peopleBiosGetWorkPtr(i));
    if (w != nullptr && w->used != 0 && w->active != 0 && w->model != nullptr && w->objectID == objectID) return true;
  }
  return false;
}
}

void xd::people::LogAll(const char* where) {
  static const bool on = std::getenv("XD_PEOPLE_LOG") != nullptr;
  if (!on) return;
  const int32_t n = peopleBiosGetMaxNum();
  for (int32_t i = 0; i < n; i++) {
    const auto* w = static_cast<const PeopleWorkLayout*>(peopleBiosGetWorkPtr(i));
    if (w != nullptr && w->used != 0) std::fprintf(stderr, "[people] %s: #%d group %u id %u file 0x%08X owns %d model %d active %d\n", where, i, w->groupID, w->peopleID, w->objectID, w->ownsRes, w->model != nullptr, w->active);
  }
}

extern "C" void PortXD_PeopleFreeResource(uint32_t group, uint32_t id) {
  static const bool guard = [] { const char* e = std::getenv("XD_FOLLOWER_SHARED_MODEL_GUARD"); return e == nullptr || e[0] != '0'; }();
  if (group == 0x9A && ShownByAnotherPerson(id) && !guard) std::fprintf(stderr, "[follower] a person's model file 0x%08X is shown by another person too: given back anyway (XD_FOLLOWER_SHARED_MODEL_GUARD=0)\n", id);
  if (guard && group == 0x9A && ShownByAnotherPerson(id)) {
    std::fprintf(stderr, "[follower] a person's model file 0x%08X is shown by another person too: not given back (the room frees it when it is left)\n", id);
    return;
  }
  const bool shown = !guard && group == 0x9A && ShownByAnotherPerson(id);
  floorFreeResource(group, id);
  if (shown && GSresGetResource(group, id) == nullptr)
    std::fprintf(stderr, "[follower] MODEL FILE GONE: a person still shows model 0x%08X but its file was given back (the game's own model change)\n", id);
}
