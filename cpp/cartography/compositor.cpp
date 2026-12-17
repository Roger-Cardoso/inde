#include "compositor.hpp"
#include "inde/persistence/sqlite_cartography_repository.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <glibmm/ustring.h>
#include <numbers>
#include <set>
#include <tuple>

namespace inde::carto {
namespace {
constexpr double pi = std::numbers::pi, rad = pi / 180;
double my(double lat) {
  return .5 -
         std::asinh(std::tan(std::clamp(lat, -85.0, 85.0) * rad)) / (2 * pi);
}
double lat(double y) { return std::atan(std::sinh(pi * (1 - 2 * y))) / rad; }
bool enabled(unsigned mask, Layer l) {
  return (mask & (1U << static_cast<unsigned>(l))) != 0;
}
double ms(std::chrono::steady_clock::time_point a,
          std::chrono::steady_clock::time_point b) {
  return std::chrono::duration<double, std::milli>(b - a).count();
}
bool inside(Point p, const std::vector<Point> &ring) {
  bool yes = false;
  if (ring.empty())
    return false;
  for (std::size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++) {
    auto a = ring[i], b = ring[j];
    if ((a.y > p.y) != (b.y > p.y) &&
        p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x)
      yes = !yes;
  }
  return yes;
}
void stroke_path(const Cairo::RefPtr<Cairo::Context> &cr, const Prepared &p) {
  cr->begin_new_path();
  for (const auto &part : p.screen_paths) {
    if (part.empty())
      continue;
    cr->move_to(part[0].x, part[0].y);
    for (std::size_t i = 1; i < part.size(); ++i)
      cr->line_to(part[i].x, part[i].y);
    if (p.closed)
      cr->close_path();
  }
}
} // namespace
namespace {
void paint_backdrop(const Cairo::RefPtr<Cairo::Context> &cr, const Frame &frame,
                    std::stop_token stop = {}) {
  if (stop.stop_requested())
    throw std::runtime_error("Composição cancelada.");
  cr->set_source_rgb(.68, .83, .87);
  cr->paint();
  if (!frame.terrain.empty()) {
    auto image = Cairo::ImageSurface::create(
        reinterpret_cast<unsigned char *>(
            const_cast<std::uint32_t *>(frame.terrain.data())),
        Cairo::Surface::Format::ARGB32, frame.terrain_width,
        frame.terrain_height, frame.terrain_width * 4);
    auto p = Cairo::SurfacePattern::create(image);
    p->set_filter(Cairo::SurfacePattern::Filter::BILINEAR);
    cr->save();
    cr->scale(static_cast<double>(frame.width) / frame.terrain_width,
              static_cast<double>(frame.height) / frame.terrain_height);
    cr->set_source(p);
    cr->paint();
    cr->restore();
  }
  if (frame.vector_tiles && !frame.land_alpha.empty()) {
    auto mask_surface = Cairo::ImageSurface::create(
        const_cast<unsigned char *>(frame.land_alpha.data()),
        Cairo::Surface::Format::A8, frame.terrain_width, frame.terrain_height,
        frame.mask_stride);
    auto mask = Cairo::SurfacePattern::create(mask_surface);
    mask->set_matrix(Cairo::scaling_matrix(
        static_cast<double>(frame.terrain_width) / frame.width,
        static_cast<double>(frame.terrain_height) / frame.height));
    const Projection projection(frame.camera, frame.width, frame.height,
                                frame.mercator);
    if (frame.biomes && frame.ecology && !frame.ecology_stale) {
      cr->push_group();
      cr->push_group();
      paint_atlas(cr, frame.atlas, projection, frame.ecology.get(),
                  frame.hydro && !frame.hydro_stale ? frame.hydro.get()
                                                    : nullptr,
                  frame.biome_landscape, 1, frame.ecoregions,
                  frame.biome_filter, false, false, false, stop);
      cr->pop_group_to_source();
      cr->paint_with_alpha(frame.ecology_opacity);
      cr->pop_group_to_source();
      cr->mask(mask);
    }
    if (frame.hydro && !frame.hydro_stale &&
        (frame.mask & (1U << static_cast<unsigned>(Layer::Water)))) {
      cr->push_group();
      paint_atlas(cr, frame.atlas, projection, nullptr, frame.hydro.get(),
                  false, 1, false, 0, true, frame.hydro_basins,
                  frame.dry_season, stop);
      cr->pop_group_to_source();
      cr->mask(mask);
    }
  }
  if (stop.stop_requested())
    throw std::runtime_error("Composição cancelada.");
}
} // namespace
namespace {
void paint_scene(const Cairo::RefPtr<Cairo::Context> &, const Frame &,
                 std::stop_token);
}
Projection::Projection(Camera c, int w, int h, bool m)
    : camera(c), width(w), height(h), mercator(m) {
  project::geo::validate(c.center);
  if (w < 1 || h < 1 || w > 8192 || h > 8192 || !std::isfinite(c.zoom) ||
      c.zoom < .5 || c.zoom > 16384 || std::abs(c.center.latitude) > 85)
    throw std::runtime_error("Câmera fora do domínio do compositor.");
  pixels = (mercator ? std::min(w, h) : std::min(w, 2 * h)) * c.zoom;
}
Point Projection::screen(Coordinate c) const {
  return {width / 2.0 +
              normalize(c.longitude - camera.center.longitude) / 360 * pixels,
          height / 2.0 + (mercator
                              ? (my(c.latitude) - my(camera.center.latitude))
                              : (camera.center.latitude - c.latitude) / 360) *
                             pixels};
}
Coordinate Projection::coordinate(Point p) const {
  return {
      normalize(camera.center.longitude + (p.x - width / 2.0) * 360 / pixels),
      mercator ? std::clamp(lat(my(camera.center.latitude) +
                                (p.y - height / 2.0) / pixels),
                            -85.0, 85.0)
               : std::clamp(camera.center.latitude -
                                (p.y - height / 2.0) * 360 / pixels,
                            -85.0, 85.0)};
}
std::vector<project::geo::Bounds> Projection::bounds() const {
  const double south = coordinate({0, static_cast<double>(height)}).latitude,
               north = coordinate({0, 0}).latitude,
               half = width * 180.0 / pixels;
  if (half >= 180)
    return {{-180, south, 180, north}};
  const double w = camera.center.longitude - half,
               e = camera.center.longitude + half;
  if (w < -180)
    return {{w + 360, south, 180, north}, {-180, south, e, north}};
  if (e > 180)
    return {{w, south, 180, north}, {-180, south, e - 360, north}};
  return {{w, south, e, north}};
}
void SceneBuilder::clear() {
  geometry_reads_.clear();
  clear_scene();
}
void SceneBuilder::clear_scene() {
  terrain_cache_.clear();
  atlas_cache_.clear();
  feature_cache_.clear();
  context_.clear();
  generated_cache_.reset();
  generation_key_.clear();
  ecology_cache_ = {};
  ecology_epoch_ = -1;
  ecology_preview_cache_.reset();
  ecology_key_.clear();
  hydro_cache_ = {};
  hydro_epoch_ = -1;
  hydro_preview_cache_.reset();
  hydro_key_.clear();
}
Frame SceneBuilder::build(const Request &input, std::stop_token stop) {
  auto request = input;
  const auto started = std::chrono::steady_clock::now();
  geometry_reads_.reset_stats(stop);
  Frame out;
  out.ticket = request.ticket;
  out.project_id = request.project_id;
  out.camera = request.camera;
  out.width = request.width;
  out.height = request.height;
  out.mask = request.mask;
  out.relief = request.relief;
  out.depths = request.depths;
  out.biomes = request.biomes;
  out.vector_tiles = request.vector_tiles;
  out.mercator = request.mercator;
  try {
    if (request.display_quality < 0 || request.display_quality > 2 ||
        !std::isfinite(request.device_scale) || request.device_scale < 1 ||
        request.device_scale > 4)
      throw std::runtime_error("Qualidade da vista inválida.");
    Repository repo(request.project);
    auto catalog = repo.catalog();
    if (catalog.project_id != request.project_id)
      throw std::runtime_error("O Projeto mudou durante a leitura.");
    geometry_reads_.bind_scope(
        std::filesystem::weakly_canonical(request.project).string() + ":" +
        catalog.project_id);
    out.epoch = catalog.epoch;
    out.catalog = catalog;
    if (request.world_id.empty() && !catalog.worlds.empty())
      request.world_id = catalog.worlds.front().id;
    if (request.restore_view && !request.generation) {
      auto view = repo.view(request.world_id);
      request.camera = view.camera;
      request.mask = view.mask;
      request.relief = view.relief;
      request.depths = view.depths;
      request.biomes = view.biomes;
      request.display_quality = view.display_quality;
      request.ecoregions = view.ecoregions;
      request.ecology_opacity = view.ecology_opacity;
      request.biome_landscape = view.biome_landscape;
      out.biomes = view.biomes;
      request.hydro_basins = view.hydro_basins;
      request.dry_season = view.dry_season;
      out.depths = view.depths;
      request.mercator = view.mercator;
      out.mercator = view.mercator;
      out.relief = view.relief;
      out.camera = view.camera;
      out.mask = view.mask;
      out.restored = view;
    }
    const Projection projection(request.camera, request.width, request.height,
                                request.mercator);
    auto world =
        std::find_if(catalog.worlds.begin(), catalog.worlds.end(),
                     [&](const auto &w) { return w.id == request.world_id; });
    if (world == catalog.worlds.end() && request.generation &&
        catalog.worlds.empty()) {
      catalog.worlds.push_back(
          {"generation-preview",
           "Novo mundo",
           {},
           false,
           static_cast<double>(request.generation->radius_m)});
      world = catalog.worlds.begin();
    }
    if (world == catalog.worlds.end())
      throw std::runtime_error("Escolha um mundo disponível ou abra Gerar "
                               "mundo para criar o primeiro.");
    out.world = *world;
    const auto context =
        request.project.string() + catalog.project_id + world->id;
    if (context_ != context) {
      clear_scene();
      context_ = context;
    }
    persistence::SqliteCartographyRepository store;
    auto planets = store.planets(request.project);
    auto source_planet =
        std::find_if(planets.begin(), planets.end(),
                     [&](const auto &p) { return p.id == world->planet_id; });
    if (source_planet != planets.end()) {
      out.source_planet = *source_planet;
      out.parent_terrain_revision = source_planet->terrain_revision;
    }
    if (!world->earth && out.source_planet && !request.generation) {
      const bool cells =
          (request.mask & (1U << static_cast<unsigned>(Layer::Water))) ||
          request.ecology_generation || request.ecology_override ||
          request.biomes;
      if (hydro_epoch_ != out.epoch) {
        hydro_cache_ =
            HydroRepository(request.project).active(world->id, cells);
        hydro_epoch_ = out.epoch;
      } else if (cells && hydro_cache_.layer &&
                 hydro_cache_.layer->cells.empty())
        hydro_cache_ = HydroRepository(request.project).active(world->id, true);
      out.hydro = hydro_cache_.layer;
      out.hydro_binding_revision = hydro_cache_.binding_revision;
      out.hydro_stale = out.hydro && (out.hydro->stale ||
                                      out.hydro->terrain_revision !=
                                          out.source_planet->terrain_revision);
      if (request.hydro_generation) {
        if (request.brush || request.ecology_generation ||
            request.ecology_override)
          throw std::runtime_error(
              "Finalize a outra prévia antes de gerar hidrografia.");
        Hydrology recipe;
        recipe.options = *request.hydro_generation;
        recipe.guides = request.hydro_guides;
        const auto key = out.source_planet->id +
                         std::to_string(out.source_planet->terrain_revision) +
                         hydro_metadata(recipe);
        if (!hydro_preview_cache_ || hydro_key_ != key) {
          auto terrain =
              load_terrain(request.project, out.source_planet->id, stop);
          auto layer = std::make_shared<Hydrology>(generate_hydrology(
              terrain, *request.hydro_generation, request.hydro_guides, stop));
          layer->world_id = world->id;
          layer->data_sha = hydrology_hash(*layer);
          hydro_preview_cache_ = std::move(layer);
          hydro_key_ = key;
        }
        out.hydro = hydro_preview_cache_;
        out.hydro_preview = true;
        out.hydro_stale = false;
      } else {
        hydro_preview_cache_.reset();
        hydro_key_.clear();
      }
      if (request.brush || request.terrain_override)
        out.hydro_stale = static_cast<bool>(out.hydro);
    }
    if (!world->earth && out.source_planet && !request.generation) {
      EcologyRepository eco_repo(request.project);
      if (ecology_epoch_ != out.epoch) {
        ecology_cache_ = eco_repo.active(
            world->id,
            request.biomes || request.ecology_generation.has_value());
        ecology_epoch_ = out.epoch;
      } else if ((request.biomes || request.ecology_generation) &&
                 ecology_cache_.layer && ecology_cache_.layer->cells.empty())
        ecology_cache_ = eco_repo.active(world->id, true);
      out.ecology_binding_revision = ecology_cache_.binding_revision;
      out.ecology = ecology_cache_.layer;
      out.ecology_stale =
          out.ecology &&
          (out.ecology->stale || out.ecology->terrain_revision !=
                                     out.source_planet->terrain_revision);
      if (out.ecology && !out.ecology->hydro_sha.empty() &&
          (!out.hydro || out.hydro_stale ||
           out.ecology->hydro_sha != out.hydro->data_sha ||
           out.ecology->options != out.hydro->options.climate))
        out.ecology_stale = true;
      if (request.ecology_override) {
        out.ecology = request.ecology_override;
        out.ecology_preview = true;
        out.ecology_stale = out.ecology->terrain_revision !=
                            out.source_planet->terrain_revision;
      } else if (request.ecology_generation) {
        if (request.brush)
          throw std::runtime_error(
              "Finalize a prévia de relevo antes de gerar biomas.");
        const auto key = out.source_planet->id + ":" +
                         std::to_string(out.source_planet->terrain_revision) +
                         ecology_options_json(*request.ecology_generation) +
                         (out.hydro && !out.hydro_stale ? out.hydro->data_sha
                                                        : std::string{}) +
                         std::to_string(out.epoch);
        if (!ecology_preview_cache_ || key != ecology_key_) {
          auto terrain =
              load_terrain(request.project, out.source_planet->id, stop);
          auto candidate = std::make_shared<Ecology>(regenerate_ecology(
              terrain, *request.ecology_generation,
              request.ecology_basis ? request.ecology_basis.get()
                                    : ecology_cache_.layer.get(),
              out.hydro && !out.hydro_stale ? out.hydro.get() : nullptr, stop));
          candidate->world_id = world->id;
          ecology_preview_cache_ = std::move(candidate);
          ecology_key_ = key;
        }
        out.ecology = ecology_preview_cache_;
        out.ecology_preview = true;
        out.ecology_stale = false;
      } else {
        ecology_preview_cache_.reset();
        ecology_key_.clear();
      }
      if (request.brush || request.terrain_override)
        out.ecology_stale = static_cast<bool>(out.ecology);
    }
    if (!request.generation) {
      generated_cache_.reset();
      generation_key_.clear();
    }
    std::size_t frame_feature_bytes = 0;
    std::vector<Placement> placements;
    for (auto p : catalog.placements)
      if (p.world_id == world->id && p.enabled &&
          (!request.generation ||
           (!world->earth && request.generation_copy_regions))) {
        if (request.preview && request.preview->id == p.id)
          p = *request.preview;
        placements.push_back(p);
      }
    if (request.preview && request.preview->id.empty())
      placements.push_back(*request.preview);
    std::map<std::string, Region> regions;
    for (const auto &placement : placements) {
      if (stop.stop_requested())
        throw std::runtime_error("Leitura cancelada.");
      const bool comparing = !request.compare_placement.empty() &&
                             placement.id == request.compare_placement;
      auto r = repo.region(placement.region_id, !comparing, request.mask,
                           projection.bounds(),
                           request.cache_geometry ? &geometry_reads_ : nullptr);
      if (!request.compare_placement.empty() &&
          placement.id == request.compare_placement && !r.parent_id.empty())
        r = repo.origin(r.id, request.mask,
                        request.cache_geometry ? &geometry_reads_ : nullptr);
      regions.emplace(r.id, std::move(r));
    }
    for (const auto &placement : placements) {
      std::string id = placement.region_id;
      auto found = regions.find(id);
      if (found == regions.end()) {
        auto original =
            std::find_if(catalog.regions.begin(), catalog.regions.end(),
                         [&](const auto &r) { return r.id == id; });
        if (original == catalog.regions.end() || original->parent_id.empty())
          continue;
        found = regions.find(original->parent_id);
        if (found == regions.end())
          continue;
      }
      const auto &region = found->second;
      Region metadata;
      metadata.id = region.id;
      metadata.name = region.name;
      metadata.parent_id = region.parent_id;
      metadata.source = region.source;
      metadata.geographic = region.geographic;
      metadata.frozen = region.frozen;
      metadata.width_m = region.width_m;
      metadata.height_m = region.height_m;
      metadata.revision = region.revision;
      auto mapped = placement;
      mapped.region_id = region.id;
      for (const auto &f : region.features) {
        if (stop.stop_requested())
          throw std::runtime_error("Preparação cancelada.");
        if (!enabled(request.mask, f.layer))
          continue;
        if ((f.kind==Kind::Biome || f.kind==Kind::Ecoregion) && !request.biomes) continue;
        if (f.kind==Kind::Contour && !request.relief) continue;
        if (f.kind==Kind::DepthContour && !request.depths) continue;
        Prepared p;
        p.feature = f;
        p.region = metadata;
        p.placement = mapped;
        p.closed = area_kind(f.kind);
        if (request.vector_tiles) {
          auto geometry = feature_cache_.prepare(
              f, region, mapped, *world, projection, request.display_quality,
              request.device_scale, stop);
          const auto &stats = geometry.stats;
          auto &total = out.metrics.features;
          total.source_hits += stats.source_hits;
          total.source_misses += stats.source_misses;
          total.tile_hits += stats.tile_hits;
          total.tile_misses += stats.tile_misses;
          total.source_bytes = stats.source_bytes;
          total.tile_bytes = stats.tile_bytes;
          total.draw_vertices += stats.draw_vertices;
          total.original_vertices += stats.original_vertices;
          for (const auto &tile : geometry.tiles)
            frame_feature_bytes += tile->bytes;
          if (frame_feature_bytes > 64 * 1024 * 1024)
            throw std::runtime_error(
                "Quadro excede orçamento de blocos de feições.");
          p.screen_paths = std::move(geometry.screen_paths);
          p.vertex_origins = std::move(geometry.origins);
          p.tiles = std::move(geometry.tiles);
          p.closed = geometry.closed;
          for (const auto &part : f.paths)
            out.metrics.decoded_bytes += part.size() * sizeof(Point);
          for (const auto &part : p.screen_paths)
            out.metrics.vertices += part.size();
          if (out.metrics.decoded_bytes > 16 * 1024 * 1024 ||
              out.metrics.vertices > 300000)
            throw std::runtime_error("Vista excede o orçamento de feições.");
          if (geometry.visible)
            out.items.push_back(std::move(p));
          else
            ++out.metrics.culled_features;
          continue;
        }
        bool visible = false;
        double minx = 1e20, miny = 1e20, maxx = -1e20, maxy = -1e20;
        for (const auto &part : f.paths) {
          std::vector<Point> points;
          for (auto xy : part) {
            auto screen = projection.screen(
                to_world(xy, region, mapped, world->radius_m));
            if (!points.empty() &&
                std::abs(screen.x - points.back().x) > projection.pixels / 2) {
              p.closed = false;
              p.screen_paths.push_back(std::move(points));
              points.clear();
            }
            points.push_back(screen);
            minx = std::min(minx, screen.x);
            maxx = std::max(maxx, screen.x);
            miny = std::min(miny, screen.y);
            maxy = std::max(maxy, screen.y);
            ++out.metrics.vertices;
          }
          if (!points.empty())
            p.screen_paths.push_back(std::move(points));
        }
        visible = maxx >= -20 && minx <= request.width + 20 && maxy >= -20 &&
                  miny <= request.height + 20;
        out.metrics.decoded_bytes +=
            f.paths.size() * sizeof(std::vector<Point>);
        for (const auto &part : f.paths)
          out.metrics.decoded_bytes += part.size() * sizeof(Point);
        if (out.metrics.decoded_bytes > 16 * 1024 * 1024 ||
            out.metrics.vertices > 150000)
          throw std::runtime_error(
              "Vista excede o orçamento vetorial desta demonstração.");
        if (visible)
          out.items.push_back(std::move(p));
        else
          ++out.metrics.culled_features;
      }
    }
    out.metrics.read_ms = ms(started, std::chrono::steady_clock::now());
    if (request.generation) {
      if (request.brush)
        throw std::runtime_error("Finalize uma prévia antes de iniciar outra.");
      const auto &p = *request.generation;
      AuthoringInputs inputs;
      const auto &options = request.authoring;
      if (p.generator != 3 &&
          (options.guide_vectors || options.preserve_locks ||
           options.preserve_region))
        throw std::runtime_error(
            "Preservação e orientação vetorial exigem o gerador 3.");
      if (options.guide_vectors || options.preserve_region) {
        auto placement =
            std::find_if(catalog.placements.begin(), catalog.placements.end(),
                         [&](const auto &a) {
                           return a.id == options.placement_id &&
                                  a.world_id == world->id && a.enabled;
                         });
        if (placement == catalog.placements.end() ||
            !request.generation_copy_regions)
          throw std::runtime_error(
              "Escolha uma região ativa e leve suas inserções à alternativa.");
        inputs.placement = *placement;
        inputs.region = repo.region(placement->region_id);
      }
      if (options.preserve_locks) {
        if (!out.source_planet)
          throw std::runtime_error(
              "Este mundo não possui relevo para preservar.");
        inputs.locks =
            store.terrain_locks(request.project, out.source_planet->id);
      }
      const auto source_locks = locks_hash(inputs.locks);
      const auto key =
          std::to_string(p.generator) + ":" + std::to_string(out.epoch) + ":" +
          std::to_string(out.parent_terrain_revision) + ":" +
          authoring_recipe(options, {}) + source_locks + ":" + p.id + ":" +
          std::to_string(p.seed) + ":" + std::to_string(p.water_percent) + ":" +
          std::to_string(p.fragmentation) + ":" + std::to_string(p.height_m) +
          ":" + std::to_string(p.depth_m) + ":" + std::to_string(p.detail) +
          ":" + std::to_string(p.radius_m);
      if (!generated_cache_ || generation_key_ != key) {
        const auto start = std::chrono::steady_clock::now();
        if (options.preserve_locks || options.preserve_region)
          inputs.source = load_terrain(request.project, world->planet_id, stop);
        std::shared_ptr<project::geo::GeneratedPlanet> candidate;
        if (p.generator == 3) {
          auto authored = generate_authored(p, options, inputs, stop);
          candidate = std::make_shared<project::geo::GeneratedPlanet>(
              std::move(authored.terrain));
          authoring_report_cache_ = authored.report;
        } else {
          candidate = std::make_shared<project::geo::GeneratedPlanet>(
              project::geo::generate(p, stop));
          authoring_report_cache_ = {};
        }
        terrain_cache_.clear();
        atlas_cache_.clear();
        if (stop.stop_requested())
          throw std::runtime_error("Geração cancelada.");
        generation_stats_cache_ = generation_stats(*candidate);
        generated_cache_ = std::move(candidate);
        generation_key_ = key;
        out.metrics.generation_ms = ms(start, std::chrono::steady_clock::now());
      } else
        out.metrics.generation_cache_hit = true;
      out.authoring_report = authoring_report_cache_;
      if (options.preserve_region && inputs.region) {
        const auto &r = *inputs.region;
        std::vector<Point> outline;
        for (Point xy : std::vector<Point>{{0, 0},
                                           {r.width_m, 0},
                                           {r.width_m, r.height_m},
                                           {0, r.height_m},
                                           {0, 0}})
          outline.push_back(projection.screen(to_world(
              xy, r, inputs.placement, static_cast<double>(p.radius_m))));
        out.preservation_outlines.push_back(std::move(outline));
      }
      for (const auto &lock : inputs.locks) {
        std::vector<Point> outline;
        const double lat = lock.center.latitude * std::numbers::pi / 180,
                     lon = lock.center.longitude * std::numbers::pi / 180,
                     d = lock.radius_degrees * std::numbers::pi / 180;
        for (int n = 0; n <= 64; ++n) {
          const double a = 2 * std::numbers::pi * n / 64,
                       phi = std::asin(std::clamp(
                           std::sin(lat) * std::cos(d) +
                               std::cos(lat) * std::sin(d) * std::cos(a),
                           -1., 1.));
          const auto c = Coordinate{
              normalize(
                  (lon +
                   std::atan2(std::sin(a) * std::sin(d) * std::cos(lat),
                              std::cos(d) - std::sin(lat) * std::sin(phi))) *
                  180 / std::numbers::pi),
              phi * 180 / std::numbers::pi};
          outline.push_back(projection.screen(c));
        }
        out.preservation_outlines.push_back(std::move(outline));
      }
      out.generated = generated_cache_;
      out.generated_stats = generation_stats_cache_;
      out.world.name = "Prévia — " + p.name;
      out.world.earth = false;
    }
    if ((!world->earth || request.generation) &&
        (enabled(request.mask, Layer::Terrain) ||
         (request.biomes && out.ecology && !out.ecology_stale) ||
         (enabled(request.mask, Layer::Water) && out.hydro &&
          !out.hydro_stale)) &&
        (!world->planet_id.empty() || request.generation)) {
      auto planet =
          std::find_if(planets.begin(), planets.end(),
                       [&](const auto &p) { return p.id == world->planet_id; });
      if (planet == planets.end() && !request.generation)
        throw std::runtime_error("Terreno do mundo ausente.");
      if (planet != planets.end()) {
        out.source_planet = *planet;
        out.parent_terrain_revision = planet->terrain_revision;
      }
      project::geo::Planet active =
          request.generation ? out.generated->planet : *planet;
      const auto *terrain_planet = &active;
      out.terrain_revision = active.terrain_revision;
      if (request.terrain_override) {
        if (request.terrain_override->planet_id != terrain_planet->id)
          throw std::runtime_error(
              "Prévia de ajuste pertence a outro terreno.");
        const auto &patch = *request.terrain_override;
        const project::geo::TerrainBrush footprint{
            patch.planet_id, patch.center, patch.radius_degrees, 50,
            project::geo::TerrainEditMode::Raise};
        for (const auto &lock :
             store.terrain_locks(request.project, terrain_planet->id))
          if (project::geo::overlaps(footprint, lock))
            throw std::runtime_error("Ajuste intersecta terreno protegido: " +
                                     lock.name);
        out.terrain_preview = patch;
      } else if (request.brush) {
        for (const auto &lock :
             store.terrain_locks(request.project, terrain_planet->id))
          if (project::geo::overlaps(*request.brush, lock))
            throw std::runtime_error(
                "Pincel intersecta uma região protegida: " + lock.name);
        std::vector<project::geo::TerrainChunk> all;
        for (int at = 0; at <= terrain_planet->detail; ++at) {
          auto keys_at = project::geo::visible_chunks({}, at);
          for (std::size_t offset = 0; offset < keys_at.size(); offset += 32) {
            if (stop.stop_requested())
              throw std::runtime_error("Prévia cancelada.");
            auto end = std::min(keys_at.size(), offset + 32);
            std::vector<project::geo::ChunkKey> batch(
                keys_at.begin() + static_cast<std::ptrdiff_t>(offset),
                keys_at.begin() + static_cast<std::ptrdiff_t>(end));
            auto read =
                store.chunks(request.project, terrain_planet->id, batch);
            all.insert(all.end(), read.begin(), read.end());
          }
        }
        out.terrain_preview = project::geo::preview_terrain_edit(
            *terrain_planet, all, *request.brush);
      }
      const int level = terrain_planet->detail;
      std::set<project::geo::ChunkKey> keys;
      for (auto bounds : projection.bounds()) {
        const double pad = 360.0 / (project::geo::chunk_side * (2 << level));
        bounds.west = std::max(-180.0, bounds.west - pad);
        bounds.east = std::min(180.0, bounds.east + pad);
        bounds.south = std::max(-90.0, bounds.south - pad);
        bounds.north = std::min(90.0, bounds.north + pad);
        for (auto key : project::geo::visible_chunks(bounds, level))
          keys.insert(key);
      }
      std::vector<project::geo::ChunkKey> missing;
      std::map<project::geo::ChunkKey, project::geo::TerrainChunk> chunks;
      const auto prefix = terrain_planet->id + ":" +
                          std::to_string(terrain_planet->terrain_revision) +
                          ":";
      for (auto key : keys) {
        const auto cache_key = prefix + std::to_string(key.level) + ":" +
                               std::to_string(key.x) + ":" +
                               std::to_string(key.y);
        auto hit =
            std::find_if(terrain_cache_.begin(), terrain_cache_.end(),
                         [&](const auto &e) { return e.key == cache_key; });
        if (hit == terrain_cache_.end())
          missing.push_back(key);
        else {
          chunks.emplace(key, hit->value);
          terrain_cache_.splice(terrain_cache_.begin(), terrain_cache_, hit);
          ++out.metrics.cache_hits;
        }
      }
      if (!missing.empty()) {
        std::vector<project::geo::TerrainChunk> read;
        if (out.generated) {
          for (const auto &c : out.generated->chunks)
            if (std::find(missing.begin(), missing.end(), c.key) !=
                missing.end())
              read.push_back(c);
        } else
          for (std::size_t offset = 0; offset < missing.size(); offset += 32) {
            if (stop.stop_requested())
              throw std::runtime_error("Leitura cancelada.");
            const auto end = std::min(missing.size(), offset + 32);
            std::vector<project::geo::ChunkKey> batch(
                missing.begin() + static_cast<std::ptrdiff_t>(offset),
                missing.begin() + static_cast<std::ptrdiff_t>(end));
            auto loaded =
                store.chunks(request.project, terrain_planet->id, batch);
            read.insert(read.end(), loaded.begin(), loaded.end());
          }
        if (read.size() != missing.size())
          throw std::runtime_error(
              "Bloco de terreno ausente; a vista não foi regenerada.");
        for (auto &c : read) {
          const auto key = c.key;
          const auto name = prefix + std::to_string(key.level) + ":" +
                            std::to_string(key.x) + ":" + std::to_string(key.y);
          chunks.emplace(key, c);
          terrain_cache_.push_front({name, std::move(c)});
          while (terrain_cache_.size() * sizeof(project::geo::TerrainChunk) >
                 2 * 1024 * 1024)
            terrain_cache_.pop_back();
        }
        out.metrics.loaded_chunks = read.size();
      }
      if (out.terrain_preview)
        for (const auto &delta : out.terrain_preview->chunks)
          if (chunks.contains(delta.key))
            chunks[delta.key] = delta.after;
      const bool tiled =
          request.vector_tiles &&
          ((request.biomes && out.ecology && !out.ecology_stale) ||
           (out.hydro && !out.hydro_stale &&
            enabled(request.mask, Layer::Water)));
      auto raster = raster_terrain(
          *terrain_planet, chunks, request.camera.center, projection.pixels,
          request.width, request.height, request.relief, request.mercator, stop,
          request.depths,
          !tiled && request.biomes && out.ecology && !out.ecology_stale
              ? out.ecology.get()
              : nullptr,
          request.ecology_opacity, request.ecoregions, request.biome_filter,
          out.hydro && !out.hydro_stale &&
                  (request.mask &
                   (1U << static_cast<unsigned>(Layer::Water))) &&
                  (!tiled || request.hydro_basins)
              ? out.hydro.get()
              : nullptr,
          request.hydro_basins, enabled(request.mask, Layer::Terrain),
          request.biome_landscape,
          request.device_scale * (request.display_quality == 2 ? 2 : 1),
          request.vector_tiles ? request.display_quality : 0, tiled, !tiled);
      out.terrain_width = raster.width;
      out.terrain_height = raster.height;
      out.terrain = std::move(raster.pixels);
      out.land_alpha = std::move(raster.land_alpha);
      out.mask_stride = raster.mask_stride;
      out.vector_tiles = tiled;
      if (tiled) {
        out.atlas = atlas_cache_.prepare(
            projection,
            request.biomes && !out.ecology_stale ? out.ecology : nullptr,
            enabled(request.mask, Layer::Water) && !out.hydro_stale ? out.hydro
                                                                    : nullptr,
            request.display_quality, request.device_scale, stop);
        const auto warming = std::chrono::steady_clock::now();
        prewarm_atlas(
            out.atlas, projection,
            request.biomes && !out.ecology_stale ? out.ecology.get() : nullptr,
            out.hydro && !out.hydro_stale ? out.hydro.get() : nullptr,
            request.biome_landscape, request.ecoregions, request.biome_filter,
            enabled(request.mask, Layer::Water) && out.hydro &&
                !out.hydro_stale,
            request.dry_season, request.device_scale, stop,
            request.hydro_basins);
        out.metrics.atlas = out.atlas.stats;
        out.metrics.atlas.prepare_ms +=
            ms(warming, std::chrono::steady_clock::now());
      }
      out.metrics.terrain_bytes = out.terrain.size() * sizeof(std::uint32_t);
      out.metrics.cache_bytes =
          terrain_cache_.size() * sizeof(project::geo::TerrainChunk);
    }
    if (!out.vector_tiles && out.hydro && !out.hydro_stale &&
        (request.mask & (1U << static_cast<unsigned>(Layer::Water)))) {
      for (const auto &reach : out.hydro->reaches) {
        if ((request.camera.zoom < 1.5 && reach.order < 4) ||
            (request.camera.zoom < 3 && reach.order < 3) ||
            (request.camera.zoom < 6 && reach.order < 2))
          continue;
        HydroStroke line;
        line.reach = reach.id;
        line.width = std::clamp(.25 + reach.order * .08 +
                                    std::log1p(reach.flow_m3s) * .04,
                                .4, 1.7);
        if (request.dry_season && reach.flow_m3s > 0)
          line.width *= std::sqrt(
              std::clamp(reach.dry_flow_m3s / reach.flow_m3s, .05, 1.));
        line.seasonal =
            request.dry_season && reach.dry_flow_m3s < reach.flow_m3s * .3;
        std::optional<Point> lake_exit;
        for (auto cell : reach.cells) {
          auto xy = projection.screen(hydro_coordinate(*out.hydro, cell));
          if (out.hydro->cells[cell].lake) {
            if (line.points.size() > 1) {
              line.points.push_back(xy);
              out.hydro_lines.push_back(line);
            }
            line.points.clear();
            lake_exit = xy;
            continue;
          }
          if (line.points.empty() && lake_exit &&
              std::abs(xy.x - lake_exit->x) < out.width * .6)
            line.points.push_back(*lake_exit);
          lake_exit.reset();
          if (!line.points.empty() &&
              std::abs(xy.x - line.points.back().x) > out.width * .6) {
            if (line.points.size() > 1)
              out.hydro_lines.push_back(line);
            line.points.clear();
          }
          if (line.points.empty() ||
              std::hypot(xy.x - line.points.back().x,
                         xy.y - line.points.back().y) > 1.5 ||
              cell == reach.cells.back())
            line.points.push_back(xy);
        }
        if (line.points.size() > 1)
          out.hydro_lines.push_back(std::move(line));
      }
    }
    std::erase_if(out.hydro_lines, [&](const auto &line) {
      if (line.points.empty())
        return true;
      double minx = line.points.front().x, maxx = minx,
             miny = line.points.front().y, maxy = miny;
      for (auto p : line.points) {
        minx = std::min(minx, p.x);
        maxx = std::max(maxx, p.x);
        miny = std::min(miny, p.y);
        maxy = std::max(maxy, p.y);
      }
      return maxx < -8 || maxy < -8 || minx > out.width + 8 ||
             miny > out.height + 8;
    });
    for (auto &line : out.hydro_lines)
      for (int pass = 0; pass < 2 && line.points.size() > 2; ++pass) {
        std::vector<Point> smooth;
        smooth.push_back(line.points.front());
        for (std::size_t i = 1; i < line.points.size(); ++i) {
          const auto a = line.points[i - 1], b = line.points[i];
          smooth.push_back({a.x * .75 + b.x * .25, a.y * .75 + b.y * .25});
          smooth.push_back({a.x * .25 + b.x * .75, a.y * .25 + b.y * .75});
        }
        smooth.push_back(line.points.back());
        line.points = std::move(smooth);
      }
    out.biome_landscape = request.biome_landscape;
    out.ecoregions = request.ecoregions;
    out.ecology_opacity = request.ecology_opacity;
    out.biome_filter = request.biome_filter;
    out.hydro_basins = request.hydro_basins;
    out.dry_season = request.dry_season;
    out.display_quality = request.display_quality;
    for (auto xy : request.editor_points)
      out.editor_points.push_back(projection.screen({xy.x, xy.y}));
    if (Repository(request.project).catalog().epoch != out.epoch)
      throw std::runtime_error(
          "O mapa mudou durante a preparação; solicite a nova revisão.");
    std::stable_sort(out.items.begin(), out.items.end(),
                     [](const auto &a, const auto &b) {
                       const auto order = [](Layer l) {
                         switch (l) {
                         case Layer::Context:
                           return 0;
                         case Layer::Areas:
                           return 1;
                         case Layer::Water:
                           return 2;
                         case Layer::Roads:
                           return 3;
                         case Layer::Boundaries:
                           return 4;
                         default:
                           return 5;
                         }
                       };
                       return order(a.feature.layer) < order(b.feature.layer);
                     });
    if (request.vector_tiles) {
      const double density = std::min({std::clamp(request.device_scale, 1., 4.),
                                       4096. / out.width, 3072. / out.height});
      const int width = std::max(
                    1, static_cast<int>(std::floor(out.width * density))),
                height = std::max(
                    1, static_cast<int>(std::floor(out.height * density)));
      auto backdrop = Cairo::ImageSurface::create(
          Cairo::Surface::Format::ARGB32, width, height);
      cairo_surface_set_device_scale(backdrop->cobj(),
                                     static_cast<double>(width) / out.width,
                                     static_cast<double>(height) / out.height);
      paint_scene(Cairo::Context::create(backdrop), out, stop);
      backdrop->flush();
      out.backdrop = std::move(backdrop);
    }
    out.metrics.prepare_ms = ms(started, std::chrono::steady_clock::now());
  } catch (const std::exception &e) {
    out.items.clear();
    out.terrain.clear();
    out.error = e.what();
  }
  out.metrics.reads = geometry_reads_.stats();
  return out;
}

double distance_to_segment(Point p, Point a, Point b) {
  const double dx = b.x - a.x, dy = b.y - a.y, len = dx * dx + dy * dy,
               t = len ? std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / len,
                                    0.0, 1.0)
                       : 0;
  return std::hypot(p.x - a.x - t * dx, p.y - a.y - t * dy);
}
const Prepared *pick(const Frame &frame, Point at, double radius) {
  const Prepared *best = nullptr;
  double distance = radius;
  for (auto it = frame.items.rbegin(); it != frame.items.rend(); ++it) {
    if (it->feature.kind == Kind::Land)
      continue;
    bool area_inside = false;
    for (const auto &p : it->screen_paths) {
      if (p.size() == 1) {
        const double d = std::hypot(p[0].x - at.x, p[0].y - at.y);
        if (d < distance) {
          best = &*it;
          distance = d;
        }
      } else {
        for (std::size_t i = 1; i < p.size(); ++i) {
          const double d = distance_to_segment(at, p[i - 1], p[i]);
          if (d < distance) {
            best = &*it;
            distance = d;
          }
        }
        if (it->closed && inside(at, p))
          area_inside = !area_inside;
      }
    }
    if (area_inside && !best)
      best = &*it;
  }
  return best;
}
std::optional<std::pair<std::size_t, std::size_t>>
pick_vertex(const Prepared &p, Point at, double radius) {
  for (std::size_t part = 0; part < p.screen_paths.size(); ++part)
    for (std::size_t v = 0; v < p.screen_paths[part].size(); ++v)
      if (std::hypot(p.screen_paths[part][v].x - at.x,
                     p.screen_paths[part][v].y - at.y) <= radius)
        return p.vertex_origins.size() == p.screen_paths.size() &&
                       p.vertex_origins[part].size() ==
                           p.screen_paths[part].size()
                   ? p.vertex_origins[part][v]
                   : std::pair(part, v);
  return {};
}
Camera fit_region(const Region &r, const Placement &p, const World &w,
                  int width, int height, bool mercator) {
  if (r.geographic) {
    std::vector<double> longitudes;
    double south=85,north=-85;
    for (const auto &f:r.features) for (const auto &part:f.paths) for (auto xy:part) {
      longitudes.push_back(xy.x<0?xy.x+360:xy.x);
      south=std::min(south,xy.y);north=std::max(north,xy.y);
    }
    if (longitudes.empty()) return {p.anchor,5};
    std::sort(longitudes.begin(),longitudes.end());
    double gap=-1,start=longitudes.front();
    for (std::size_t i=0;i<longitudes.size();++i) {
      const double next=longitudes[(i+1)%longitudes.size()]+(i+1==longitudes.size()?360:0);
      if (next-longitudes[i]>gap) {gap=next-longitudes[i];start=next;}
    }
    const double span=360-gap;
    const Coordinate center{normalize(start+span/2),mercator?lat((my(south)+my(north))/2):(south+north)/2};
    Projection unit({center,1},width,height,mercator);
    const double halfx=std::max(span,.0001)*unit.pixels/720;
    const double halfy=std::max(.000001,std::abs(unit.screen({center.longitude,north}).y-height/2.0));
    return {center,std::clamp(std::min(width/(2.4*halfx),height/(2.4*halfy)),.5,16384.)};
  }
  const auto center =
      to_world({r.width_m / 2, r.height_m / 2}, r, p, w.radius_m);
  Projection unit({center, 1}, width, height, mercator);
  double halfx = 0, halfy = 0;
  for (Point xy : std::vector<Point>{
           {0, 0}, {r.width_m, 0}, {0, r.height_m}, {r.width_m, r.height_m}}) {
    auto s = unit.screen(to_world(xy, r, p, w.radius_m));
    halfx = std::max(halfx, std::abs(s.x - width / 2.0));
    halfy = std::max(halfy, std::abs(s.y - height / 2.0));
  }
  return {center, std::clamp(std::min(width / (2.4 * std::max(halfx, .001)),
                                      height / (2.4 * std::max(halfy, .001))),
                             .5, 16384.0)};
}
namespace {
void paint_item(const Cairo::RefPtr<Cairo::Context> &cr, const Prepared &p,
                const Frame &frame, std::stop_token stop) {
  if (!p.tiles.empty()) {
    paint_feature_tiles(
        cr, p.tiles, p.feature.kind,
        Projection(frame.camera, frame.width, frame.height, frame.mercator),
        stop);
    return;
  }
  cr->set_line_join(Cairo::Context::LineJoin::ROUND);
  cr->set_line_cap(Cairo::Context::LineCap::ROUND);
  stroke_path(cr, p);
  switch (p.feature.kind) {
  case Kind::Lake:
  case Kind::Biome:
    cr->set_fill_rule(Cairo::Context::FillRule::EVEN_ODD);
    if (p.feature.kind==Kind::Lake) cr->set_source_rgba(.30,.62,.76,.8);
    else cr->set_source_rgba(.40,.68,.32,.45);
    cr->fill_preserve();
    cr->set_line_width(.8); cr->stroke();
    break;
  case Kind::Ecoregion:
  case Kind::Contour:
  case Kind::DepthContour:
    if (p.feature.kind==Kind::Ecoregion) cr->set_source_rgba(.25,.45,.20,.7);
    else if (p.feature.kind==Kind::Contour) cr->set_source_rgba(.48,.36,.22,.7);
    else cr->set_source_rgba(.20,.43,.63,.7);
    cr->set_line_width(.9); cr->stroke();
    break;
  case Kind::Label:
    cr->begin_new_path();
    break;
  case Kind::Land:
    cr->set_source_rgb(.96, .94, .87);
    cr->set_fill_rule(Cairo::Context::FillRule::EVEN_ODD);
    cr->fill_preserve();
    cr->set_source_rgba(.4, .4, .35, .6);
    cr->set_line_width(.8);
    cr->stroke();
    break;
  case Kind::Ridge:
    cr->set_source_rgba(.45, .32, .20, .28);
    cr->fill_preserve();
    cr->set_source_rgb(.43, .32, .22);
    cr->set_line_width(1.2);
    cr->stroke();
    break;
  case Kind::Territory:
    cr->set_source_rgba(.66, .44, .2, .14);
    cr->fill_preserve();
    cr->set_source_rgb(.65, .35, .12);
    cr->set_dash(std::vector<double>{6, 4}, 0);
    cr->set_line_width(1.4);
    cr->stroke();
    cr->unset_dash();
    break;
  case Kind::River:
    cr->set_source_rgb(.12, .43, .65);
    cr->set_line_width(2.6);
    cr->stroke();
    break;
  case Kind::Road:
    cr->set_source_rgb(.55, .32, .18);
    cr->set_line_width(2);
    cr->stroke();
    break;
  case Kind::Boundary:
    cr->set_source_rgba(.40, .24, .57, .9);
    cr->set_line_width(1.4);
    cr->stroke();
    break;
  case Kind::City:
  case Kind::Bridge:
    for (const auto &part : p.screen_paths)
      if (!part.empty()) {
        const auto xy = part[0];
        cr->begin_new_path();
        if (p.feature.kind == Kind::City) {
          cr->arc(xy.x, xy.y, 5, 0, 2 * pi);
          cr->set_source_rgb(.22, .16, .13);
        } else {
          cr->rectangle(xy.x - 5, xy.y - 4, 10, 8);
          cr->set_source_rgb(.5, .23, .14);
        }
        cr->fill_preserve();
        cr->set_source_rgb(1, 1, .94);
        cr->set_line_width(1.4);
        cr->stroke();
      }
    break;
  }
}
void paint_scene(const Cairo::RefPtr<Cairo::Context> &cr, const Frame &frame,
                 std::stop_token stop) {
  paint_backdrop(cr, frame, stop);
  cr->save();
  cr->set_line_cap(Cairo::Context::LineCap::ROUND);
  cr->set_line_join(Cairo::Context::LineJoin::ROUND);
  for (const auto &line : frame.hydro_lines) {
    if (line.points.empty())
      continue;
    cr->set_source_rgba(.12, .43, .65, line.seasonal ? .45 : .7);
    cr->set_line_width(line.width);
    if (line.seasonal)
      cr->set_dash(std::vector<double>{4, 4}, 0);
    else
      cr->unset_dash();
    cr->move_to(line.points.front().x, line.points.front().y);
    for (std::size_t i = 1; i < line.points.size(); ++i)
      cr->line_to(line.points[i].x, line.points[i].y);
    cr->stroke();
  }
  cr->unset_dash();
  if (frame.hydro && !frame.hydro_stale &&
      (frame.mask & (1U << static_cast<unsigned>(Layer::Water)))) {
    Projection projection(frame.camera, frame.width, frame.height,
                          frame.mercator);
    for (const auto &g : frame.hydro->guides) {
      if (g.lake && frame.hydro->options.version >= 2) {
        cr->save();
        cr->begin_new_path();
        bool crossed = false;
        for (const auto &ring : g.paths) {
          bool first = true, part_crossed = false;
          double previous = 0;
          for (auto xy : ring) {
            const auto at = projection.screen({xy.x, xy.y});
            if (first || std::abs(at.x - previous) > projection.pixels * .5) {
              if (!first)
                part_crossed = true;
              cr->move_to(at.x, at.y);
            } else
              cr->line_to(at.x, at.y);
            first = false;
            previous = at.x;
          }
          if (!part_crossed)
            cr->close_path();
          crossed |= part_crossed;
        }
        cr->set_fill_rule(Cairo::Context::FillRule::EVEN_ODD);
        if (g.mode == "information" && !crossed) {
          cr->set_source_rgba(.43, .69, .79, .5);
          cr->fill_preserve();
        }
        cr->set_source_rgba(.12, .40, .57, g.mode == "fixed" ? .8 : .42);
        cr->set_line_width(g.mode == "fixed" ? 1.4 : .75);
        cr->stroke();
        cr->restore();
        continue;
      }
      for (const auto &path : g.paths) {
        bool first = true;
        double previous = 0;
        for (auto xy : path) {
          auto at = projection.screen({xy.x, xy.y});
          if (first || std::abs(at.x - previous) > frame.width * .6)
            cr->move_to(at.x, at.y);
          else
            cr->line_to(at.x, at.y);
          first = false;
          previous = at.x;
        }
        cr->set_source_rgba(.1, .4, .7, .8);
        if (g.lake) {
          cr->close_path();
          cr->set_source_rgba(.3, .6, .8, .35);
          cr->fill_preserve();
          cr->set_source_rgba(.1, .4, .7, .8);
        }
        if (g.seasonal)
          cr->set_dash(std::vector<double>{5, 4}, 0);
        cr->set_line_width(g.mode == "fixed" ? 2.5 : 1.5);
        cr->stroke();
        cr->unset_dash();
      }
    }
  }
  if (!frame.editor_points.empty()) {
    cr->set_source_rgb(.75, .24, .12);
    cr->set_line_width(2);
    bool first = true;
    for (auto xy : frame.editor_points) {
      if (first)
        cr->move_to(xy.x, xy.y);
      else
        cr->line_to(xy.x, xy.y);
      first = false;
    }
    cr->stroke();
    for (auto xy : frame.editor_points) {
      cr->arc(xy.x, xy.y, 4, 0, 2 * std::numbers::pi);
      cr->fill();
    }
  }
  cr->restore();
  cr->save();
  cr->set_source_rgba(.1, .52, .4, .85);
  cr->set_line_width(1.6);
  cr->set_dash(std::vector<double>{7, 4}, 0);
  for (const auto &outline : frame.preservation_outlines) {
    bool first = true;
    double previous = 0;
    for (const auto &xy : outline) {
      if (first || std::abs(xy.x - previous) > frame.width * .5)
        cr->move_to(xy.x, xy.y);
      else
        cr->line_to(xy.x, xy.y);
      first = false;
      previous = xy.x;
    }
    cr->stroke();
  }
  cr->restore();
  for (const auto &p : frame.items) {
    if (stop.stop_requested())
      throw std::runtime_error("Composição cancelada.");
    paint_item(cr, p, frame, stop);
  }
}
} // namespace
void paint(const Cairo::RefPtr<Cairo::Context> &cr, const Frame &frame,
           const std::string &selected, bool vertices) {
  cr->save();
  cr->set_source_rgb(.68, .83, .87);
  cr->paint();
  if (!frame.error.empty()) {
    cr->set_source_rgb(.35, .12, .1);
    cr->set_font_size(15);
    cr->move_to(24, 42);
    cr->show_text(frame.error);
    cr->restore();
    return;
  }
  if (frame.backdrop) {
    cr->set_source(frame.backdrop, 0, 0);
    cr->paint();
  } else
    paint_scene(cr, frame, {});
  for (const auto &p : frame.items) {
    if (p.feature.id == selected) {
      stroke_path(cr, p);
      cr->set_source_rgba(.87, .15, .12, .8);
      cr->set_line_width(3);
      cr->stroke();
      if (vertices)
        for (const auto &part : p.screen_paths)
          for (auto xy : part) {
            cr->rectangle(xy.x - 3, xy.y - 3, 6, 6);
            cr->set_source_rgb(1, .9, .35);
            cr->fill_preserve();
            cr->set_source_rgb(.55, .1, .1);
            cr->set_line_width(1);
            cr->stroke();
          }
    }
  }
  if (enabled(frame.mask, Layer::Labels)) {
    std::vector<std::array<double, 4>> labels;
    std::vector<const Prepared *> candidates;
    for (const auto &p : frame.items)
      if (p.feature.id == selected)
        candidates.push_back(&p);
    for (const auto &p : frame.items)
      if (p.feature.id != selected)
        candidates.push_back(&p);
    for (const auto *candidate : candidates) {
      const auto &p = *candidate;
      if (p.feature.kind == Kind::Land ||
          (p.feature.kind == Kind::Boundary && p.feature.id != selected) ||
          p.screen_paths.empty() || p.screen_paths[0].empty())
        continue;
      const auto at = p.screen_paths[0][0];
      if (at.x < 0 || at.y < 0 || at.x > frame.width || at.y > frame.height)
        continue;
      cr->select_font_face("DejaVu Sans", Cairo::ToyFontFace::Slant::NORMAL,
                           Cairo::ToyFontFace::Weight::BOLD);
      cr->set_font_size(12);
      const auto text = Glib::ustring(p.feature.name).substr(0, 100).raw();
      Cairo::TextExtents extents;
      cr->get_text_extents(text, extents);
      const double x = std::clamp(
                       at.x + 8, 4.0,
                       std::max(4.0, frame.width - extents.width - 6)),
                   y = std::max(18.0, at.y - 8);
      const std::array<double, 4> box{x - 3, y - extents.height - 3,
                                      x + extents.width + 3, y + 3};
      bool collides = false;
      for (const auto &v : labels)
        if (v[2] >= box[0] && v[0] <= box[2] && v[3] >= box[1] &&
            v[1] <= box[3])
          collides = true;
      if (collides)
        continue;
      labels.push_back(box);
      if (labels.size() > 80)
        break;
      cr->move_to(x, y);
      cr->text_path(text);
      cr->set_source_rgba(1, 1, .96, .95);
      cr->set_line_width(3);
      cr->stroke_preserve();
      cr->set_source_rgb(.19, .17, .13);
      cr->fill();
    }
  }
  cr->set_source_rgba(1, 1, .97, .9);
  cr->rectangle(12, frame.height - 38, frame.width - 24, 26);
  cr->fill();
  cr->set_source_rgb(.2, .23, .24);
  cr->set_font_size(11);
  cr->move_to(20, frame.height - 21);
  cr->show_text(frame.world.earth
                    ? "Referência geográfica do Projeto · fontes e licenças em "
                      "Regiões / Origem e limites · sem uso cadastral"
                    : "Mundo fictício · campo de elevação de resolução global "
                      "limitada · vetores autorais · inserção esférica local");
  cr->restore();
}
} // namespace inde::carto
