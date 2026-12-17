#pragma once
#include <array>
#include <cstdint>
#include <string_view>
namespace inde::carto {
struct BiomeSpec {
  int id;
  std::string_view name;
  std::uint32_t colour;
};
inline constexpr std::array<BiomeSpec, 15> biome_catalog{{
    {0, "Água / sem classificação terrestre", 0xaccfd8},
    {1, "Florestas tropicais e subtropicais úmidas de folhas largas", 0x38A700},
    {2, "Florestas tropicais e subtropicais secas de folhas largas", 0xCCCD65},
    {3, "Florestas tropicais e subtropicais de coníferas", 0x88CE66},
    {4, "Florestas temperadas de folhas largas e mistas", 0x00734C},
    {5, "Florestas temperadas de coníferas", 0x458970},
    {6, "Florestas boreais / taiga", 0x7AB6F5},
    {7, "Campos, savanas e áreas arbustivas tropicais e subtropicais",
     0xFEAA01},
    {8, "Campos, savanas e áreas arbustivas temperadas", 0xFEFF73},
    {9, "Campos e savanas inundáveis", 0xBEE7FF},
    {10, "Campos e áreas arbustivas montanas", 0xD6C39D},
    {11, "Tundra", 0x9ED7C2},
    {12, "Florestas, bosques e áreas arbustivas mediterrâneas", 0xFE0000},
    {13, "Desertos e áreas arbustivas xéricas", 0xCC6767},
    {14, "Manguezais", 0xFE01C4},
}};
} // namespace inde::carto
