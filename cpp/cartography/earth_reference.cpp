#include "earth_reference.hpp"
#include "earth_render.hpp"
#include "region_authoring.hpp"

#include "inde/persistence/json.hpp"
#include "inde/ui/accessibility.hpp"
#include <algorithm>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <fstream>
#include <gdk/gdkkeysyms.h>
#include <iomanip>
#include <locale>
#include <mutex>
#include <optional>
#include <sstream>
#include <thread>

namespace inde::ui {
namespace {
namespace fs = std::filesystem;
namespace json = persistence::json;
using namespace carto;
EarthViewport view(const EarthReferenceState &state, int width, int height) {
  return earth_viewport(state.latitude, state.longitude, state.zoom, width,
                        height);
}
fs::path reference_resources() {
  if (const auto *override = std::getenv("INDE_CARTOGRAPHY_REAL_RESOURCES"))
    return override;
  if (const auto *resources = std::getenv("INDE_PUBLICACAO_RECURSOS"))
    return fs::path(resources) / "recursos/cartografia-referencia";
  std::error_code error;
  const auto executable = fs::canonical("/proc/self/exe", error);
  return executable.parent_path() / "cartografia-referencia";
}
double number(const json::Value &value) {
  if (const auto *i = std::get_if<std::int64_t>(&value.storage()))
    return static_cast<double>(*i);
  return std::get<double>(value.storage());
}
const char *source(EarthStyle style) {
  switch (style) {
  case EarthStyle::Adm1:
  case EarthStyle::Adm2:
    return "geoBoundaries";
  case EarthStyle::Biome:
  case EarthStyle::Ecoregion:
    return "RESOLVE Ecoregions 2017";
  case EarthStyle::Relief:
  case EarthStyle::Depth:
    return "NOAA ETOPO 2022";
  case EarthStyle::River:
    return "RiverATLAS";
  case EarthStyle::HydroLake:
    return "HydroLAKES";
  case EarthStyle::Place:
    return "GeoNames";
  default:
    return "Tiny World · OpenStreetMap";
  }
}
std::string coordinate(EarthPoint geo) {
  std::ostringstream out;
  out.imbue(std::locale::classic());
  out << std::fixed << std::setprecision(4) << geo.y << "°, " << geo.x << "°";
  return out.str();
}
} // namespace

struct EarthReferenceWorkspace::Worker {
  struct Job {
    std::uint64_t revision;
    fs::path root, catalog;
    EarthRequest request;
  };
  struct Result {
    std::uint64_t revision;
    EarthFrame frame;
    std::string error;
  };
  Glib::Dispatcher updated;
  std::mutex mutex;
  std::condition_variable_any available;
  std::optional<Job> pending;
  std::optional<Result> result;
  std::stop_source decoding;
  std::jthread thread;

  Worker() : thread([this](std::stop_token stop) { run(stop); }) {}
  ~Worker() {
    thread.request_stop();
    {
      std::scoped_lock lock(mutex);
      decoding.request_stop();
    }
    thread.join();
  }
  void run(std::stop_token stop) {
    std::unique_ptr<EarthArchive> archive;
    fs::path active;
    while (!stop.stop_requested()) {
      std::unique_lock lock(mutex);
      if (!available.wait(lock, stop, [this] { return pending.has_value(); }))
        return;
      auto job = std::move(*pending);
      pending.reset();
      decoding = std::stop_source{};
      const auto token = decoding.get_token();
      lock.unlock();
      Result next{job.revision, {}, {}};
      try {
        if (!archive || active != job.root) {
          archive = std::make_unique<EarthArchive>(job.root, job.catalog);
          active = job.root;
        }
        next.frame = archive->load(job.request, token);
      } catch (const std::exception &error) {
        archive.reset();
        next.error = error.what();
      }
      if (token.stop_requested())
        continue;
      lock.lock();
      result = std::move(next);
      lock.unlock();
      if (!stop.stop_requested())
        updated.emit();
    }
  }
};

EarthReferenceWorkspace::EarthReferenceWorkspace()
    : Gtk::Box(Gtk::Orientation::VERTICAL, 4),
      worker_(std::make_unique<Worker>()) {
  set_hexpand(true);
  set_vexpand(true);
  resources_ = reference_resources();
  root_ = resources_ / "mapas";
  preferences_ =
      fs::path(g_get_user_config_dir()) / "inde/cartography-reference.json";
  load_state();

  status_.set_xalign(0);
  status_.set_wrap(true);
  status_.set_selectable(true);
  attribution_.set_xalign(0);
  attribution_.set_wrap(true);
  attribution_.set_selectable(true);
  attribution_.add_css_class("dim-label");
  append(controls_);
  controls_.append(preset_);
  controls_.append(adm2_);
  controls_.append(biome_);
  controls_.append(author_);
  author_.set_sensitive(false);
  author_.set_name("atlas-author-region");
  author_.signal_clicked().connect([this] { cut_requested_.emit(); });
  set_accessible_label(preset_, "Enquadramentos do atlas real");
  preset_.append("0", "Ir para…");
  preset_.append("1", "Brasil");
  preset_.append("2", "Andes");
  preset_.append("3", "Atlântico");
  preset_.append("4", "Mundo");
  preset_.set_active(0);
  preset_.signal_changed().connect([this] {
    static constexpr std::array<std::array<double, 3>, 4> targets{
        {{-22, -44, 7}, {-15, -75, 7}, {0, -30, 4}, {0, 0, 2}}};
    const auto index = preset_.get_active_row_number();
    if (index <= 0)
      return;
    const auto &target = targets.at(static_cast<std::size_t>(index - 1));
    go(target[0], target[1], target[2]);
    preset_.set_active(0);
  });
  set_accessible_label(biome_, "Filtrar bioma");
  biome_.append("0", "Todos os biomas");
  const std::array names{"Florestas tropicais úmidas",
                         "Florestas tropicais secas",
                         "Florestas tropicais de coníferas",
                         "Florestas temperadas de folhas largas e mistas",
                         "Florestas temperadas de coníferas",
                         "Florestas boreais e taiga",
                         "Savanas tropicais",
                         "Campos e savanas temperados",
                         "Campos e savanas inundáveis",
                         "Campos e matagais montanos",
                         "Tundra",
                         "Florestas e matagais mediterrâneos",
                         "Desertos e matagais xéricos",
                         "Manguezais"};
  for (std::size_t i = 0; i < names.size(); ++i)
    biome_.append(std::to_string(i + 1), names[i]);
  if (biome_.get_active_row_number() < 0)
    biome_.set_active(0);
  adm2_.set_active(true);
  append(canvas_);
  append(status_);
  append(attribution_);
  canvas_.set_hexpand(true);
  canvas_.set_vexpand(true);
  canvas_.set_focusable(true);
  canvas_.set_content_height(240);
  set_accessible_label(canvas_, "Mapa real. Arraste ou use as setas para "
                                "deslocar. Use mais e menos para ampliar.");
  canvas_.set_draw_func(sigc::mem_fun(*this, &EarthReferenceWorkspace::draw));
  canvas_.signal_resize().connect([this](int, int) { queue(); });
  worker_->updated.connect(
      sigc::mem_fun(*this, &EarthReferenceWorkspace::receive));
  adm2_.signal_toggled().connect([this] { queue(); });
  biome_.signal_changed().connect([this] { canvas_.queue_draw(); });

  const auto drag = Gtk::GestureDrag::create();
  drag->set_button(1);
  drag->signal_drag_begin().connect([this](double x, double y) {
    drag_start_ = earth_project(state_.latitude, state_.longitude);
    drag_pixel_ = {x, y};
    canvas_.grab_focus();
  });
  const auto displace = [this](double dx, double dy) {
    const auto scale = 256 * std::exp2(state_.zoom);
    const auto geo = earth_unproject(
        {drag_start_.x - dx / scale, drag_start_.y - dy / scale});
    state_.longitude = std::remainder(geo.x, 360.);
    state_.latitude = std::clamp(geo.y, -85., 85.);
    canvas_.queue_draw();
  };
  drag->signal_drag_update().connect(displace);
  drag->signal_drag_end().connect([this, displace](double x, double y) {
    if (std::hypot(x, y) >= 3) {
      displace(x, y);
      save_state();
      queue();
      return;
    }
    const auto geo = earth_unproject(drag_start_);
    state_.longitude = geo.x;
    state_.latitude = geo.y;
    canvas_.queue_draw();
    inspect(drag_pixel_.x, drag_pixel_.y);
  });
  canvas_.add_controller(drag);
  const auto scroll = Gtk::EventControllerScroll::create();
  scroll->set_flags(Gtk::EventControllerScroll::Flags::VERTICAL |
                    Gtk::EventControllerScroll::Flags::DISCRETE);
  scroll->signal_scroll().connect(
      [this](double, double dy) {
        if (dy)
          zoom(dy < 0 ? 1 : -1);
        return true;
      },
      false);
  canvas_.add_controller(scroll);
  const auto keys = Gtk::EventControllerKey::create();
  keys->signal_key_pressed().connect(
      [this](guint key, guint, Gdk::ModifierType) {
        if (key == GDK_KEY_plus || key == GDK_KEY_equal ||
            key == GDK_KEY_KP_Add) {
          zoom(1);
          return true;
        }
        if (key == GDK_KEY_minus || key == GDK_KEY_KP_Subtract) {
          zoom(-1);
          return true;
        }
        const auto dx = key == GDK_KEY_Left    ? -100
                        : key == GDK_KEY_Right ? 100
                                               : 0;
        const auto dy = key == GDK_KEY_Up     ? -100
                        : key == GDK_KEY_Down ? 100
                                              : 0;
        if (!dx && !dy)
          return false;
        const auto camera =
            view(state_, canvas_.get_width(), canvas_.get_height());
        const auto geo = earth_unproject(
            camera.world(camera.width / 2 + dx, camera.height / 2 + dy));
        go(geo.y, geo.x, state_.zoom);
        return true;
      },
      false);
  canvas_.add_controller(keys);
  update_controls();
}

EarthReferenceWorkspace::~EarthReferenceWorkspace() { close(); }
void EarthReferenceWorkspace::open() {
  if (open_)
    return;
  open_ = true;
  queue();
}
void EarthReferenceWorkspace::close() {
  if (!open_)
    return;
  open_ = false;
  ++revision_;
  debounce_.disconnect();
  {
    std::scoped_lock lock(worker_->mutex);
    worker_->pending.reset();
    worker_->decoding.request_stop();
  }
  frame_ = {};
  ready_ = loading_ = false;
}

void EarthReferenceWorkspace::queue() {
  if (!open_)
    return;
  ++revision_;
  loading_ = true;
  error_.clear();
  status_.set_text("Lendo as camadas do enquadramento…");
  canvas_.queue_draw();
  changed_.emit();
  debounce_.disconnect();
  {
    std::scoped_lock lock(worker_->mutex);
    worker_->pending.reset();
    worker_->decoding.request_stop();
  }
  debounce_ = Glib::signal_timeout().connect(
      [this] {
        const auto camera = view(state_, std::max(640, canvas_.get_width()),
                                 std::max(400, canvas_.get_height()));
        {
          std::scoped_lock lock(worker_->mutex);
          worker_->pending =
              Worker::Job{revision_,
                          root_,
                          resources_ / "catalogo.json",
                          {camera.bounds(48), static_cast<int>(state_.zoom),
                           state_.layers, adm2_.get_active()}};
        }
        worker_->available.notify_one();
        return false;
      },
      60);
}

void EarthReferenceWorkspace::receive() {
  std::optional<Worker::Result> result;
  {
    std::scoped_lock lock(worker_->mutex);
    result.swap(worker_->result);
  }
  if (!result || result->revision != revision_ || !open_)
    return;
  loading_ = false;
  error_ = std::move(result->error);
  ready_ = error_.empty();
  author_.set_sensitive(ready_);
  frame_ = std::move(result->frame);
  if (ready_) {
    status_.set_text(coordinate({state_.longitude, state_.latitude}) +
                     " · Zoom " +
                     std::to_string(static_cast<int>(state_.zoom)) +
                     " · Clique em um elemento para consultar.");
  } else {
    status_.set_text("Mapa real indisponível. " + error_ +
                     ". A instalação está incompleta ou danificada; reinstale "
                     "o INDE com seus mapas internos.");
  }
  canvas_.queue_draw();
  changed_.emit();
}

void EarthReferenceWorkspace::set_layer(MapTheme theme, bool enabled) {
  const auto bit = theme_bit(theme);
  const auto next = enabled ? state_.layers | bit : state_.layers & ~bit;
  if (state_.layers == next)
    return;
  state_.layers = next;
  update_controls();
  save_state();
  queue();
}
void EarthReferenceWorkspace::go(double latitude, double longitude,
                                 double zoom_value) {
  if (!std::isfinite(latitude) || !std::isfinite(longitude) ||
      !std::isfinite(zoom_value))
    throw std::runtime_error("Enquadramento inválido.");
  state_.latitude = std::clamp(latitude, -85., 85.);
  state_.longitude = std::remainder(longitude, 360.);
  state_.zoom = std::clamp(std::round(zoom_value), 2., 19.);
  save_state();
  queue();
}
void EarthReferenceWorkspace::zoom(double delta) {
  if (state_.zoom + delta < 2 || state_.zoom + delta > 19)
    return;
  go(state_.latitude, state_.longitude, state_.zoom + delta);
}

void EarthReferenceWorkspace::update_controls() {
  const auto active = [this](MapTheme id) {
    return (state_.layers & theme_bit(id)) != 0;
  };
  adm2_.set_visible(active(MapTheme::Boundaries));
  biome_.set_visible(active(MapTheme::Biomes));
  std::string details = "Base Tiny World · OpenStreetMap (ODbL)";
  if (active(MapTheme::Places))
    details += " · GeoNames (CC BY 4.0)";
  if (active(MapTheme::Boundaries))
    details += " · geoBoundaries (licenças por país)";
  if (active(MapTheme::Biomes))
    details += " · RESOLVE Ecoregions 2017 (CC BY 4.0)";
  if (active(MapTheme::Depths) || active(MapTheme::Relief))
    details += " · NOAA ETOPO 2022";
  if (active(MapTheme::Hydro))
    details += " · RiverATLAS e HydroLAKES (CC BY 4.0)";
  attribution_.set_text(details);
}

void EarthReferenceWorkspace::draw(const Cairo::RefPtr<Cairo::Context> &cr,
                                   int width, int height) {
  paint_earth(
      cr, view(state_, width, height), frame_,
      {state_.layers, biome_.get_active_row_number(), adm2_.get_active()});
}

void EarthReferenceWorkspace::inspect(double x, double y) {
  if (!ready_ || loading_)
    return;
  const auto camera = view(state_, canvas_.get_width(), canvas_.get_height());
  auto point = camera.world(x, y);
  point.x -= std::floor(point.x);
  auto description = coordinate(earth_unproject(point));
  if (const auto *item = pick_earth(
          camera, frame_,
          {state_.layers, biome_.get_active_row_number(), adm2_.get_active()},
          x, y))
    description += " · " + item->name + " · " + source(item->style);
  status_.set_text(description);
}

void EarthReferenceWorkspace::load_state() {
  try {
    if (!fs::is_regular_file(preferences_) ||
        fs::file_size(preferences_) > 16384)
      return;
    std::ifstream file(preferences_);
    const auto data =
        json::parse(std::string(std::istreambuf_iterator<char>(file), {}));
    const auto lat = number(data.at("latitude")),
               lon = number(data.at("longitude")),
               zoom = number(data.at("zoom"));
    const auto layers = data.at("layers").as_integer();
    if (std::isfinite(lat) && std::abs(lat) <= 85 && std::isfinite(lon) &&
        std::abs(lon) <= 180 && zoom >= 2 && zoom <= 19 && layers >= 0 &&
        layers <= 63)
      state_ = {lat, lon, std::round(zoom), static_cast<unsigned>(layers)};

  } catch (const std::exception &) {
    // Preferences are optional. The atlas still opens at its default camera.
  }
}
void EarthReferenceWorkspace::save_state() {
  try {
    fs::create_directories(preferences_.parent_path());
    const auto payload = json::serialize(
        json::Value::Object{
            {"latitude", state_.latitude},
            {"longitude", state_.longitude},
            {"zoom", state_.zoom},
            {"layers", static_cast<std::int64_t>(state_.layers)}},
        false);
    const auto file = Gio::File::create_for_path(preferences_.string());
    std::string etag;
    file->replace_contents(payload, "", etag, false,
                           Gio::File::CreateFlags::REPLACE_DESTINATION);
  } catch (const Glib::Error &error) {
    status_.set_text(error.what());
  } catch (const std::exception &error) {
    status_.set_text(error.what());
  }
}
carto::RegionPackage EarthReferenceWorkspace::prepare_cut() const {
  if (!ready_ || loading_)
    throw std::runtime_error(
        "Aguarde o mapa carregar antes de preparar o recorte.");
  std::string provenance = attribution_.get_text().raw();
  for (const auto *name :
       {"tiny-world-expanded", "tiny-world-boundaries", "tiny-world-biomes",
        "tiny-world-depths", "tiny-world-relief", "tiny-world-hydro"}) {
    const auto path = root_ / name / "SHA256SUMS.json";
    if (!fs::is_regular_file(path) || fs::file_size(path) > 8 * 1024 * 1024)
      throw std::runtime_error("Manifesto do acervo ausente ou excessivo.");
    std::ifstream stream(path, std::ios::binary);
    const std::string bytes{std::istreambuf_iterator<char>(stream), {}};
    auto *digest = g_compute_checksum_for_data(
        G_CHECKSUM_SHA256, reinterpret_cast<const guchar *>(bytes.data()),
        bytes.size());
    provenance += std::string("\n") + std::string(name) + " · manifesto SHA-256 " + digest;
    g_free(digest);
  }
  return carto::cut_atlas(
      frame_, view(state_, canvas_.get_width(), canvas_.get_height()),
      {state_.layers, biome_.get_active_row_number(), adm2_.get_active()},
      provenance);
}

} // namespace inde::ui
