#pragma once

#include "publication_service.hpp"

namespace inde::publication {
std::string read_publication_file(const std::filesystem::path &, std::uintmax_t limit);
void write_publication_file(const std::filesystem::path &, std::string_view contents);
std::string publication_domain(const std::string &origin);
V pages_manifest(const O &files);
inline constexpr auto pages_manifest_name = ".literature-publicacao.json";

class SitePackage {
public:
  explicit SitePackage(std::filesystem::path destination);
  ~SitePackage();
  SitePackage(const SitePackage &) = delete;
  SitePackage &operator=(const SitePackage &) = delete;

  void put(const std::filesystem::path &relative, std::string_view contents);
  void put_json(const std::filesystem::path &relative, const V &value);
  const O &files() const { return files_; }
  void finish(const Site &, std::string_view engine, bool comic, bool pages);

private:
  std::filesystem::path destination_, staging_;
  O files_;
};
}
