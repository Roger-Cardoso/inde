#pragma once

#include "map_themes.hpp"
#include <cstdint>
#include <filesystem>
#include <memory>
#include <stop_token>
#include <string>
#include <vector>

namespace inde::carto {
struct EarthPoint { double x{}, y{}; };
struct EarthBox {
  double left{}, top{}, right{}, bottom{};
  bool intersects(const EarthBox &) const;
  bool contains(EarthPoint) const;
};
EarthPoint earth_project(double latitude, double longitude);
EarthPoint earth_unproject(EarthPoint); // x = longitude, y = latitude

enum class EarthStyle { Land, Lake, Country, Place, Biome, Ecoregion, Relief, Depth, River, HydroLake, Adm1, Adm2 };
struct EarthFeature {
  EarthBox bounds;
  EarthStyle style{};
  int value{};
  std::int64_t source_id{};
  std::string name, color;
  std::vector<std::vector<EarthPoint>> paths;
};
using EarthBlock = std::vector<EarthFeature>;

struct EarthRequest {
  EarthBox viewport;
  int zoom{};
  unsigned layers{};
  bool adm2{true};
};

struct EarthFrame {
  std::vector<std::shared_ptr<const EarthBlock>> blocks;
  unsigned layers{};
};

class EarthArchive {
public:
  EarthArchive(std::filesystem::path root, const std::filesystem::path &catalog);
  ~EarthArchive();
  EarthArchive(const EarthArchive &) = delete;
  EarthArchive &operator=(const EarthArchive &) = delete;

  EarthFrame load(const EarthRequest &, std::stop_token = {});

private:
  struct Data;
  std::unique_ptr<Data> data_;
};
}
