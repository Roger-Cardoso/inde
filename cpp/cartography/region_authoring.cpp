#include "region_authoring.hpp"
#include "geometry_clip.hpp"
#include "inde/persistence/json.hpp"
#include "inde/project/manifest.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <glib.h>
#include <limits>
#include <set>
#include <tuple>

namespace inde::carto {
namespace {
namespace json=inde::persistence::json;
using V=json::Value;
using O=V::Object;
using A=V::Array;
void bounded_json(const std::string &text) {
  unsigned depth=0;bool quoted=false,escaped=false;
  for (const char c:text) {
    if (quoted) {
      if (escaped) escaped=false;
      else if (c=='\\') escaped=true;
      else if (c=='"') quoted=false;
    } else if (c=='"') quoted=true;
    else if (c=='[' || c=='{') {
      if (++depth>64) throw std::runtime_error("Estrutura do pacote profunda demais.");
    } else if (c==']' || c=='}') {
      if (!depth) throw std::runtime_error("Estrutura do pacote inválida.");
      --depth;
    }
  }
}
double number(const V &v) {
  if (const auto *i=std::get_if<std::int64_t>(&v.storage())) return static_cast<double>(*i);
  if (const auto *s=std::get_if<std::string>(&v.storage())) {
    double out{};const auto result=std::from_chars(s->data(),s->data()+s->size(),out);
    if (result.ec!=std::errc{} || result.ptr!=s->data()+s->size() || !std::isfinite(out))
      throw std::runtime_error("Número decimal inválido.");
    return out;
  }
  return std::get<double>(v.storage());
}
std::string decimal(double value) {
  if (!std::isfinite(value)) throw std::runtime_error("Número não finito.");
  char buffer[64];const auto result=std::to_chars(buffer,buffer+sizeof(buffer),value,
    std::chars_format::general,std::numeric_limits<double>::max_digits10);
  if (result.ec!=std::errc{}) throw std::runtime_error("Número excessivo.");
  return {buffer,result.ptr};
}
std::string sha(const std::string &s) {
  auto *raw=g_compute_checksum_for_data(G_CHECKSUM_SHA256,
      reinterpret_cast<const guchar *>(s.data()),s.size());
  std::string out(raw); g_free(raw); return out;
}
void check(const Region &r) {
  if (r.id.empty() || r.id.size()>180 || r.name.empty() || r.name.size()>180 ||
      r.source.size()>65536 || r.features.size()>1000 ||
      !std::isfinite(r.width_m) || !std::isfinite(r.height_m) ||
      r.width_m<1 || r.height_m<1 || r.width_m>10000000 || r.height_m>10000000)
    throw std::runtime_error("Região inválida ou excessiva.");
  std::size_t vertices=0;
  std::set<std::string> ids;
  for (const auto &f:r.features) {
    validate(r,f);
    if (!ids.insert(f.id).second || f.name.empty() || f.name.size()>512 ||
        f.note.size()>16384 || f.external_id.size()>2048 || f.entity_id.size()>180 ||
        f.id.size()>180 || f.origin_id.size()>2048)
      throw std::runtime_error("Metadados inválidos ou elemento repetido.");
    for (const auto &part:f.paths) vertices+=part.size();
  }
  if (vertices>150000) throw std::runtime_error("Mais de 150.000 vértices. Aproxime o atlas para um recorte menor.");
}
V encode_region(const Region &r) {
  check(r);
  A features;
  for (const auto &f:r.features)
    features.emplace_back(O{{"id",f.id},{"origin",f.origin_id},{"entity",f.entity_id},
      {"name",f.name},{"note",f.note},{"external",f.external_id},
      {"kind",static_cast<int>(f.kind)},{"revision",f.revision},{"paths",encode_paths(f.paths)}});
  return O{{"id",r.id},{"name",r.name},{"source",r.source},{"geographic",r.geographic},
      {"width_m",decimal(r.width_m)},{"height_m",decimal(r.height_m)},{"revision",r.revision},{"features",std::move(features)}};
}
Region decode_region(const V &v) {
  Region r;
  r.id=v.at("id").as_string(); r.name=v.at("name").as_string(); r.source=v.at("source").as_string();
  r.revision=v.at("revision").as_integer();
  r.geographic=v.at("geographic").as_boolean(); r.width_m=number(v.at("width_m")); r.height_m=number(v.at("height_m"));
  if (v.at("features").as_array().size()>1000) throw std::runtime_error("Mais de 1.000 elementos.");
  for (const auto &item:v.at("features").as_array()) {
    Feature f;
    f.id=item.at("id").as_string(); f.region_id=r.id; f.origin_id=item.at("origin").as_string();
    f.entity_id=item.at("entity").as_string(); f.name=item.at("name").as_string();
    f.note=item.at("note").as_string(); f.external_id=item.at("external").as_string();
    f.revision=item.at("revision").as_integer();
    const auto k=item.at("kind").as_integer();
    if (k<0 || k>13) throw std::runtime_error("Tipo de elemento não reconhecido.");
    f.kind=static_cast<Kind>(k); f.layer=layer_for(f.kind);
    bounded_json(item.at("paths").as_string());
    f.paths=decode_paths(item.at("paths").as_string());
    r.features.push_back(std::move(f));
  }
  check(r); return r;
}
bool visible(const EarthFeature &f,int zoom,const EarthDisplay &d) {
  const auto active=[&](MapTheme t){return (d.layers&theme_bit(t))!=0;};
  switch (f.style) {
  case EarthStyle::Country: return zoom<=8;
  case EarthStyle::Place: return active(MapTheme::Places) && f.value<=zoom;
  case EarthStyle::Biome: return active(MapTheme::Biomes) && (d.biome<=0 || f.value==d.biome);
  case EarthStyle::Ecoregion: return active(MapTheme::Biomes) && zoom>=6 && d.biome<=0;
  case EarthStyle::Adm1: return active(MapTheme::Boundaries) && zoom>=4;
  case EarthStyle::Adm2: return active(MapTheme::Boundaries) && zoom>=7 && d.adm2;
  case EarthStyle::Relief: return active(MapTheme::Relief);
  case EarthStyle::Depth: return active(MapTheme::Depths);
  case EarthStyle::River:
  case EarthStyle::HydroLake: return active(MapTheme::Hydro);
  default:return true;
  }
}
std::vector<EarthPoint> ring_clip(std::vector<EarthPoint> ring,const EarthBox &b) {
  for (const auto &[axis_y,minimum,edge]:{
    std::tuple{false,true,b.left},{false,false,b.right},
    {true,true,b.top},{true,false,b.bottom}}) {
    if (ring.empty()) break;
    auto coordinate=[&](EarthPoint p){return axis_y?p.y:p.x;};
    auto inside=[&](EarthPoint p){return minimum?coordinate(p)>=edge:coordinate(p)<=edge;};
    auto previous=ring.back(); bool was=inside(previous);
    std::vector<EarthPoint> next;
    for (auto p:ring) {
      bool is=inside(p);
      if (was!=is) {
        double t=(edge-coordinate(previous))/(coordinate(p)-coordinate(previous));
        next.push_back(axis_y?EarthPoint{std::lerp(previous.x,p.x,t),edge}:
                              EarthPoint{edge,std::lerp(previous.y,p.y,t)});
      }
      if (is) next.push_back(p);
      previous=p; was=is;
    }
    ring=std::move(next);
  }
  return ring;
}
Kind kind(const EarthFeature &f) {
  switch (f.style) {
  case EarthStyle::Land:return Kind::Land;
  case EarthStyle::Lake:
  case EarthStyle::HydroLake:return Kind::Lake;
  case EarthStyle::Country:return Kind::Label;
  case EarthStyle::Place:return Kind::City;
  case EarthStyle::Biome:return Kind::Biome;
  case EarthStyle::Ecoregion:return f.paths.empty() || f.paths.front().size()<2?Kind::Label:Kind::Ecoregion;
  case EarthStyle::Relief:return Kind::Contour;
  case EarthStyle::Depth:return Kind::DepthContour;
  case EarthStyle::River:return Kind::River;
  case EarthStyle::Adm1:
  case EarthStyle::Adm2:return Kind::Boundary;
  }
  throw std::runtime_error("Tipo do atlas desconhecido.");
}
}

RegionPackage cut_atlas(const EarthFrame &frame,const EarthViewport &view,
                        const EarthDisplay &display,const std::string &provenance) {
  auto box=view.bounds();
  box.top=std::clamp(box.top,0.,1.); box.bottom=std::clamp(box.bottom,0.,1.);
  if (box.right-box.left<=0 || box.right-box.left>1 || box.bottom<=box.top)
    throw std::runtime_error("Aproxime o atlas para selecionar um recorte menor que o mundo.");
  RegionPackage out;
  auto center=earth_unproject(view.center);
  out.center={normalize(center.x),std::clamp(center.y,-85.,85.)};
  out.zoom=std::clamp(view.scale/std::max(1.,std::min(view.width,view.height)),.5,16384.);
  auto &r=out.region;
  r.id=project::new_uuid(); r.name="Recorte do atlas"; r.geographic=true; r.frozen=true;
  const auto nw=earth_unproject({box.left,box.top}),se=earth_unproject({box.right,box.bottom});
  r.source=provenance+"\nRecorte do atlas em "+project::utc_now()+
    " · zoom "+std::to_string(view.zoom)+"\nLongitudes "+std::to_string(nw.x)+" a "+
    std::to_string(se.x)+"; latitudes "+std::to_string(se.y)+" a "+std::to_string(nw.y)+
    ".\nCamadas selecionadas: ";
  for (const auto &spec:map_themes)
    if (display.layers&theme_bit(spec.id)) r.source+=std::string(spec.name)+"; ";
  r.source+=std::string("\nFiltro de bioma ")+std::to_string(display.biome)+
    (display.adm2?"; ADM2 ligado.":"; ADM2 desligado.")+
    "\nGeometria do nível de detalhe carregado; recorte da vista sem halo. A referência é preservada antes da edição.";
  std::size_t vertices=0;
  std::set<std::string> seen;
  for (const auto &block:frame.blocks) for (const auto &item:*block) {
    if (!visible(item,view.zoom,display)) continue;
    const auto type=kind(item);
    const auto first=static_cast<int>(std::ceil(box.left-item.bounds.right));
    const auto last=static_cast<int>(std::floor(box.right-item.bounds.left));
    for (int wrap=first;wrap<=last;++wrap) {
      Feature f;
      f.id=project::new_uuid(); f.region_id=r.id; f.kind=type; f.layer=layer_for(type);
      f.name=item.name.empty()?kind_name(type)+" "+std::to_string(r.features.size()+1):item.name;
      f.external_id="atlas:"+std::to_string(static_cast<int>(item.style))+":"+
        std::to_string(item.source_id)+":"+std::to_string(item.value);
      f.note="Referência do atlas; classificação "+std::to_string(static_cast<int>(item.style))+
        "; valor "+std::to_string(item.value)+(item.color.empty()?"":"; cor de origem "+item.color)+
        ". Sem vínculo narrativo automático.";
      const auto add=[&](const std::vector<EarthPoint> &part) {
        std::vector<Point> path;
        for (auto p:part) {
          auto geo=earth_unproject(p);
          Point next{normalize(geo.x),std::clamp(geo.y,-85.,85.)};
          if (path.empty() || path.back()!=next) path.push_back(next);
        }
        if (area_kind(type) && path.size()>1 && path.front()==path.back()) path.pop_back();
        const std::size_t minimum=point_kind(type)?1:area_kind(type)?3:2;
        if (path.size()<minimum) return;
        vertices+=path.size();
        if (vertices>150000) throw std::runtime_error("Recorte excessivo: mais de 150.000 vértices. Aproxime ou desative camadas.");
        f.paths.push_back(std::move(path));
      };
      const std::vector<std::vector<EarthPoint>> fallback{
        {{(item.bounds.left+item.bounds.right)/2,(item.bounds.top+item.bounds.bottom)/2}}};
      const auto &paths=item.paths.empty() && point_kind(type)?fallback:item.paths;
      for (const auto &part:paths) {
        if (part.empty()) continue;
        std::vector<EarthPoint> shifted;
        for (auto p:part) shifted.push_back({p.x+wrap,p.y});
        if (point_kind(type)) {
          if (box.contains(shifted.front())) add({shifted.front()});
        } else if (area_kind(type)) add(ring_clip(std::move(shifted),box));
        else {
          std::vector<EarthPoint> line;
          const auto flush=[&]{if (line.size()>1) add(line); line.clear();};
          for (std::size_t i=1;i<shifted.size();++i) {
            auto a=shifted[i-1],b=shifted[i];
            if (!clip_segment_to_box(a,b,box.left,box.top,box.right,box.bottom)) {flush();continue;}
            if (!line.empty() && (line.back().x!=a.x || line.back().y!=a.y)) flush();
            if (line.empty()) line.push_back(a);
            line.push_back(b);
          }
          flush();
        }
      }
      if (f.paths.empty()) continue;
      const auto fingerprint=f.external_id+content_hash(f.paths);
      if (!seen.insert(fingerprint).second) continue;
      validate(r,f); r.features.push_back(std::move(f));
      if (r.features.size()>1000) throw std::runtime_error("Mais de 1.000 elementos no recorte. Aproxime ou desative camadas.");
    }
  }
  if (r.features.empty()) throw std::runtime_error("O recorte não contém elementos visíveis. Escolha outra área ou camada.");
  check(r);
  out.origin=r;
  out.region.frozen=false;
  for (auto &f:out.region.features) f.origin_id=f.id;
  return out;
}

RegionPackage package_region(const std::filesystem::path &path,const std::string &id,Coordinate center,double zoom,const Placement *placement) {
  Repository repo(path);
  RegionPackage out;
  out.source_project=repo.catalog().project_id;
  out.region=repo.region(id); out.center=center; out.zoom=zoom;
  if (placement && !out.region.geographic) {
    out.center=placement->anchor;out.heading=placement->heading;out.scale=placement->scale;
  }
  if (!out.region.parent_id.empty()) out.origin=repo.origin(id);
  return out;
}
RegionPackage package_regional(const std::filesystem::path &path,const regional::Map &map) {
  RegionPackage out;
  out.source_project=Repository(path).catalog().project_id;
  auto &r=out.region; r.id=map.id; r.name=map.name;
  r.width_m=static_cast<double>(map.width_m); r.height_m=static_cast<double>(map.height_m);
  r.source="Região vetorial local / Projeto "+out.source_project+" / região "+map.id;
  for (const auto &f:map.features) {
    Feature n; n.id=f.id; n.region_id=r.id; n.entity_id=f.entity_id; n.name=f.name; n.note=f.note;
    n.kind=static_cast<Kind>(f.kind); n.layer=layer_for(n.kind);
    for (const auto &part:f.paths) {
      std::vector<Point> p; for (auto xy:part) p.push_back({static_cast<double>(xy.x),static_cast<double>(xy.y)});
      n.paths.push_back(std::move(p));
    }
    r.features.push_back(std::move(n));
  }
  out.zoom=std::clamp(35000000./std::max(r.width_m,r.height_m),.5,16384.);
  return out;
}
std::string encode_package(const RegionPackage &p) {
  const auto content=json::serialize(O{{"source_project",p.source_project},
    {"region",encode_region(p.region)},{"origin",p.origin?encode_region(*p.origin):V{}},
    {"center",A{decimal(p.center.longitude),decimal(p.center.latitude)}},{"zoom",decimal(p.zoom)},
    {"heading",decimal(p.heading)},{"scale",decimal(p.scale)}},false);
  if (content.size()>32*1024*1024) throw std::runtime_error("Pacote excede 32 MiB.");
  return json::serialize(O{{"format","inde-region"},{"version",1},{"sha256",sha(content)},
                           {"content",json::parse(content)}},false);
}
RegionPackage decode_package(const std::string &text) {
  if (text.size()>32*1024*1024) throw std::runtime_error("Pacote excede 32 MiB.");
  bounded_json(text);
  const auto doc=json::parse(text);
  if (doc.at("format").as_string()!="inde-region" || doc.at("version").as_integer()!=1 ||
      sha(json::serialize(doc.at("content"),false))!=doc.at("sha256").as_string())
    throw std::runtime_error("Formato, versão ou integridade do pacote inválidos.");
  const auto &v=doc.at("content");
  RegionPackage p;
  p.source_project=v.at("source_project").as_string(); p.region=decode_region(v.at("region"));
  if (!v.at("origin").is_null()) p.origin=decode_region(v.at("origin"));
  const auto &c=v.at("center").as_array();
  if (c.size()!=2) throw std::runtime_error("Centro do pacote inválido.");
  p.center={number(c[0]),number(c[1])}; p.zoom=number(v.at("zoom"));
  p.heading=number(v.at("heading"));p.scale=number(v.at("scale"));
  project::geo::validate(p.center);
  if (!std::isfinite(p.zoom) || p.zoom<.5 || p.zoom>16384 || std::abs(p.center.latitude)>85 ||
      !std::isfinite(p.heading) || std::abs(p.heading)>180 || !std::isfinite(p.scale) ||
      p.scale<.1 || p.scale>10 || (p.region.geographic && (p.heading!=0 || p.scale!=1)) ||
      p.source_project.size()>180) throw std::runtime_error("Vista do pacote inválida.");
  return p;
}
std::size_t narrative_links(const RegionPackage &p) {
  std::set<std::string> ids;
  for (const auto *r:{&p.region,p.origin?&*p.origin:nullptr}) if (r)
    for (const auto &f:r->features) if (!f.entity_id.empty()) ids.insert(f.entity_id);
  return ids.size();
}
std::string package_summary(const RegionPackage &p) {
  std::size_t vertices=0;
  for (const auto &f:p.region.features) for (const auto &part:f.paths) vertices+=part.size();
  return p.region.name+" · "+std::to_string(p.region.features.size())+" elementos · "+
    std::to_string(vertices)+" vértices\n"+(p.region.geographic?"Longitude e latitude preservadas.":
    "Referencial local em metros.")+"\n"+std::to_string(narrative_links(p))+" vínculos narrativos de origem.";
}
}
