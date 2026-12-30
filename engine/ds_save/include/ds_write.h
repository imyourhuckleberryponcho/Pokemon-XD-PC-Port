#ifndef ENGINE_DS_WRITE_H
#define ENGINE_DS_WRITE_H

#include <ds_save.h>

#include <cstdint>
#include <string>
#include <vector>

namespace engine::ds {

struct Place {
  int box = 0, index = 0;
};

bool FindPlace(const std::vector<uint8_t>& file, Place& place, std::string& error);

bool AddToBoxes(const std::vector<uint8_t>& file, const PlainMon& mon, std::vector<uint8_t>& out, Place& place, std::string& error);

bool CheckAdded(const std::vector<uint8_t>& before, const std::vector<uint8_t>& after, const PlainMon& mon, const Place& place, std::string& error);

}

#endif
