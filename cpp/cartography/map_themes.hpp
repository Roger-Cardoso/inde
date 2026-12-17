#pragma once
#include <array>
#include <string_view>
namespace inde::carto {
enum class MapTheme { Boundaries, Biomes, Depths, Places, Relief, Hydro };
struct ThemeSpec {
  MapTheme id;
  std::string_view key, name, planned;
};
inline constexpr std::array<ThemeSpec, 6> map_themes{
    {{MapTheme::Boundaries, "boundaries", "Fronteiras internas",
      "Geração de divisões políticas e administrativas"},
     {MapTheme::Biomes, "biomes", "Biomas e ecorregiões",
      "Solos, espécies, ecótonos e detalhe regional"},
     {MapTheme::Depths, "depths", "Profundidades oceânicas",
      "Plataformas, dorsais e fossas especializadas"},
     {MapTheme::Places, "places", "Localidades",
      "Distribuição procedural de povoações"},
     {MapTheme::Relief, "relief", "Relevo terrestre",
      "Vulcanismo, formas glaciais, dunas e terrenos cársticos"},
     {MapTheme::Hydro, "hydro", "Rios e lagos",
      "Cheias mensais, marés, salinidade, deltas e detalhe regional"}}};
constexpr unsigned theme_bit(MapTheme id) {
  return 1U << static_cast<unsigned>(id);
}
inline const ThemeSpec &theme_spec(MapTheme id) {
  return map_themes.at(static_cast<std::size_t>(id));
}
} // namespace inde::carto
