#ifndef XD_EXTRA_SOURCES_H
#define XD_EXTRA_SOURCES_H

#include <launcher.h>

#include <vector>

namespace xd {

const std::vector<launcher::GameInfo::ExtraSource>& ExtraSources();
std::vector<launcher::PackGroup> LoadPackCatalog(const std::filesystem::path& assets, bool gen57Wanted);

}

#endif
