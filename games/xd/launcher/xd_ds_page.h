#ifndef XD_DS_PAGE_H
#define XD_DS_PAGE_H

#include <launcher.h>

#include <filesystem>
#include <string>

namespace xd::dspage {

bool Open(const std::filesystem::path& cardRoot, const std::filesystem::path& file, const std::string& discPath,
          launcher::GameInfo::Saves::DsView& out, std::string& error);

launcher::GameInfo::Saves::TradeResult Bring(const std::filesystem::path& cardRoot, const std::filesystem::path& file,
                                             const std::string& discPath, int row);

bool SendOpen(const std::filesystem::path& cardRoot, const std::filesystem::path& file, const std::string& discPath,
              launcher::GameInfo::Saves::DsView& out, std::string& error);

launcher::GameInfo::Saves::TradeResult Send(const std::filesystem::path& cardRoot, const std::filesystem::path& file,
                                            const std::string& discPath, int row);

}

#endif
