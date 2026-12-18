#include "literary_projection.hpp"
#include "inde/project/text_semantics.hpp"
#include "inde/project/semantic_editor.hpp"
#include "object_publication.hpp"

#include <algorithm>
#include <glib.h>
#include <regex>
#include <set>

namespace inde::publication::literary {
namespace {
namespace json = persistence::json;

void require(bool condition, const std::string &message) {
  if (!condition)
    throw std::runtime_error(message);
}

const V &optional(const V &item, std::string_view key) {
  static const V empty;
  const auto &fields = item.as_object();
  const auto found = fields.find(key);
  return found == fields.end() ? empty : found->second;
}

const A &list(const V &item, std::string_view key) {
  static const A empty;
  const auto &value = optional(item, key);
  return value.is_null() ? empty : value.as_array();
}

bool present(const V &value) {
  const auto &data = value.storage();
  if (const auto *items = std::get_if<A>(&data))
    return !items->empty();
  if (const auto *items = std::get_if<O>(&data))
    return !items->empty();
  if (const auto *items = std::get_if<std::string>(&data))
    return !items->empty();
  if (const auto *boolean = std::get_if<bool>(&data))
    return *boolean;
  return !value.is_null();
}

const std::string &text(const V &item, std::string_view key) {
  return item.at(key).as_string();
}

bool space(gunichar ch) {
  return g_unichar_isspace(ch) || (ch >= 0x1c && ch <= 0x1f);
}

std::int64_t words(std::string_view text) {
  std::int64_t count{};
  bool inside{};
  for (auto *p = text.data(), *end = p + text.size(); p < end;
       p = g_utf8_next_char(p)) {
    const bool current = !space(g_utf8_get_char(p));
    if (!inside && current)
      ++count;
    inside = current;
  }
  return count;
}

void identifier(const std::string &id) {
  static const std::regex syntax("[A-Za-z0-9][A-Za-z0-9_-]{0,199}");
  require(std::regex_match(id, syntax), "Identidade pública inválida.");
}

void route(const std::string &slug) {
  static const std::regex syntax("[a-z0-9]+(-[a-z0-9]+)*");
  static const std::set<std::string> reserved{
      "home",    "assets", "css-global", "js-global", "site",   "publicado",
      "scripts", "tests",  "backend",    "exports",   "autoria"};
  require(slug.size() <= 100 && std::regex_match(slug, syntax) &&
              !reserved.contains(slug),
          "Endereço público inválido ou reservado: " + slug);
}

void editorial_text(const std::string &value, const std::string &field) {
  require(g_utf8_validate(value.data(), static_cast<gssize>(value.size()),
                          nullptr) &&
              words(value) > 0,
          "Preencha " + field + ".");
  auto *folded = g_utf8_casefold(value.c_str(), -1);
  const std::string normalized(folded);
  g_free(folded);
  for (const auto *placeholder :
       {"adicione a sinopse", "exemplo de cena", "descreva o que acontece"})
    require(normalized.find(placeholder) == normalized.npos,
            "Texto de exemplo em " + field + ".");
}

struct Range {
  std::size_t first{}, last{};
};
struct Span {
  Range range;
  std::string id, label;
};
struct Annotation {
  Range range;
  std::string id, attributes;
};

Range range(const V &item, std::size_t length) {
  const auto first = item.at("start").as_integer(),
             last = item.at("end").as_integer();
  require(first >= 0 && last > first &&
              static_cast<std::uint64_t>(last) <= length,
          "Intervalo Unicode inválido.");
  return {static_cast<std::size_t>(first), static_cast<std::size_t>(last)};
}

struct Identity {
  using Key = std::pair<std::string, std::string>;
  using Map = std::map<Key, std::string>;
  Map documents, entities, anchors, annotations;
  std::map<std::string, std::int64_t> numbers;

  static std::string lookup(const Map &map, const std::string &id,
                            const std::string &context = {}) {
    const auto found = map.find({context, id});
    return found == map.end() ? id : found->second;
  }

  void read(const V &value, Work &work, const std::string &slug) {
    if (value.is_null())
      return;
    require(value.as_object().size() == 10 &&
                value.at("version").as_integer() == 1 &&
                text(value, "slug") == slug,
            "Mapa público incompatível com a Edição.");
    work.id = text(value, "work");
    work.folder = text(value, "folder");
    require(value.at("next_number").as_integer() >= 1 &&
                value.at("next_number").as_integer() <= 1000000,
            "Reserva pública de capítulos inválida.");
    std::set<std::string> aliases;
    for (const auto &alias : value.at("aliases").as_array()) {
      route(alias.as_string());
      if (alias.as_string() != slug && aliases.insert(alias.as_string()).second)
        work.aliases.emplace_back(alias);
    }
    for (const auto &[name, entries] : {std::pair{"documents", &documents},
                                        {"entities", &entities},
                                        {"anchors", &anchors},
                                        {"annotations", &annotations}}) {
      const std::string_view kind(name);
      std::set<Key> used;
      for (const auto &entry : value.at(name).as_array()) {
        const auto context = kind == "anchors" || kind == "annotations"
                                 ? text(entry, "document")
                                 : std::string{};
        const auto &native = text(entry, "native");
        const auto &source = text(entry, "source");
        identifier(source);
        require(entries->emplace(Key{context, native}, source).second &&
                    used.emplace(context, source).second,
                "Identidade pública repetida.");
        if (kind == "documents")
          numbers.emplace(native, entry.at("number").as_integer());
      }
    }
  }
};

class ChapterRenderer {
public:
  explicit ChapterRenderer(const std::string &body, bool composed = false)
      : body_(body) {
    require(
        g_utf8_validate(body.data(), static_cast<gssize>(body.size()), nullptr),
        "Texto fora de UTF-8.");
    for (auto *p = body.data(), *end = p + body.size(); p < end;
         p = g_utf8_next_char(p))
      offsets_.push_back(static_cast<std::size_t>(p - body.data()));
    require(length() <= 100000 &&
                (composed || (length() > 0 && words(body) > 0)),
            "Capítulo vazio ou acima do limite de 100 mil caracteres.");
    offsets_.push_back(body.size());
  }

  std::size_t length() const {
    return offsets_.size() -
           (!offsets_.empty() && offsets_.back() == body_.size());
  }
  std::vector<Span> scenes, formats;
  std::vector<Annotation> annotations;
  std::string root, perspective;

  std::pair<std::string, std::int64_t> render(const V &composition = {}) {
    std::ranges::stable_sort(annotations, {}, [](const auto &annotation) {
      return annotation.range.first;
    });
    emitted_.insert(root);
    auto html = "<section id=\"" + escape_html(root) +
                "\" data-scope=\"scene\"" + perspective + ">";
    if (!composition.is_null()) {
      std::vector<Range> active;
      for (const auto &block : composition.at("blocks").as_array())
        if (text(block, "kind") == "text") {
          const auto first = block.at("start").as_integer(),
                     last = block.at("end").as_integer();
          require(first >= 0 && last >= first &&
                      static_cast<std::uint64_t>(last) <= length(),
                  "Parágrafo da composição fora do Documento.");
          active.push_back({static_cast<std::size_t>(first),
                            static_cast<std::size_t>(last)});
        }
      std::erase_if(scenes, [&](const auto &s) {
        if (s.id == root)
          return false;
        const bool visible = std::ranges::any_of(active, [&](auto r) {
          return s.range.first < r.last && s.range.last > r.first;
        });
        if (visible)
          require(std::ranges::any_of(active,
                                      [&](auto r) {
                                        return s.range.first >= r.first &&
                                               s.range.first <= r.last;
                                      }),
                  "Uma cena começa em texto retirado da composição. Confira a "
                  "âncora antes de publicar.");
        return !visible;
      });
      auto rendered =
          render_objects(composition, [&](std::size_t first, std::size_t last) {
            require(first <= last && last <= length(),
                    "Parágrafo da composição inválido.");
            std::string out = "<p>";
            for (const auto &scene : scenes)
              if (scene.range.first == first)
                out += marker(scene);
            return out + fragment(first, last) + "</p>";
          });
      for (const auto &scene : scenes)
        require(emitted_.contains(scene.id),
                "Âncora de cena sem trecho publicado na composição.");
      return {html + rendered.first + "</section>",
              words_ + words(rendered.second)};
    }
    std::size_t offset{};
    for (;;) {
      const auto newline = body_.find("\n\n", offsets_[offset]);
      const auto end = newline == body_.npos
                           ? length()
                           : static_cast<std::size_t>(
                                 std::ranges::lower_bound(offsets_, newline) -
                                 offsets_.begin());
      html += "<p>";
      if (offset > 0)
        for (const auto &scene : scenes)
          if (scene.range.first >= offset - 2 && scene.range.first < offset)
            html += marker(scene);
      html += fragment(offset, end) + "</p>";
      if (newline == body_.npos)
        break;
      offset = end + 2;
    }
    require(emitted_.size() <= scenes.size() + 1,
            "Uma marcação ou âncora não foi localizada.");
    for (const auto &scene : scenes)
      require(emitted_.contains(scene.id),
              "A âncora de cena não foi publicada: " + scene.id);
    return {html + "</section>", words_};
  }

private:
  std::string marker(const Span &scene) {
    if (!emitted_.insert(scene.id).second)
      return {};
    return "<span id=\"" + escape_html(scene.id) + "\"></span>";
  }

  std::string fragment(std::size_t start, std::size_t stop) {
    words_ += words(std::string_view(body_).substr(offsets_[start],offsets_[stop]-offsets_[start]));
    std::set<std::size_t> cuts{start, stop};
    for (const auto &annotation : annotations) {
      if (annotation.range.first > start && annotation.range.first < stop)
        cuts.insert(annotation.range.first);
      if (annotation.range.last > start && annotation.range.last < stop)
        cuts.insert(annotation.range.last);
    }
    for (const auto &format : formats) {
      cuts.insert(std::clamp(format.range.first, start, stop));
      cuts.insert(std::clamp(format.range.last, start, stop));
    }
    for (const auto &scene : scenes)
      cuts.insert(std::clamp(scene.range.first, start, stop));
    std::string html;
    for (auto a = cuts.begin(), b = std::next(a); b != cuts.end(); ++a, ++b) {
      for (const auto &scene : scenes)
        if (scene.range.first == *a)
          html += marker(scene);
      const auto raw = std::string_view(body_).substr(
          offsets_[*a], offsets_[*b] - offsets_[*a]);
      auto escaped = escape_html(raw);
      for (std::size_t at = 0; (at = escaped.find('\n', at)) != escaped.npos;
           at += 4)
        escaped.replace(at, 1, "<br>");
      for (const auto &[style, tag] :
           {std::pair{"bold", "strong"}, {"italic", "em"}, {"underline", "u"}})
        if (std::ranges::any_of(formats, [&](const auto &f) {
              return f.label == style && f.range.first <= *a &&
                     f.range.last >= *b;
            }))
          escaped = std::string("<") + tag + ">" + escaped + "</" + tag + ">";
      for (auto annotation = annotations.rbegin();
           annotation != annotations.rend(); ++annotation)
        if (annotation->range.first <= *a && annotation->range.last >= *b) {
          const auto first = semantic_emitted_.insert(annotation->id).second;
          escaped =
              "<span" + annotation->attributes + " data-text-id=\"" +
              escape_html(annotation->id) + "\"" +
              (first ? " id=\"sem-" + escape_html(annotation->id) + "\"" : "") +
              ">" + escaped + "</span>";
        }
      html += escaped;
    }
    return html;
  }

  const std::string &body_;
  std::vector<std::size_t> offsets_;
  std::set<std::string> emitted_, semantic_emitted_;
  std::int64_t words_{};
};

Chapter chapter(const V &unit, const Identity &identity,
                const std::set<std::string> &people,
                std::int64_t sequential_number,
                std::vector<std::string> &diagnostics) {
  require(text(unit, "type") == "chapter" &&
              optional(unit, "parent_id").is_null() &&
              unit.at("documents").as_array().size() == 1,
          "Selecione um Documento por capítulo de nível superior.");
  const auto &doc = unit.at("documents").as_array().front();
  const auto &native = text(doc, "id");
  const auto id = Identity::lookup(identity.documents, native);
  identifier(id);
  const auto &title = text(unit, "title");
  editorial_text(title, "o título do capítulo");
  const auto &saved_number = optional(doc, "public_number");
  const auto number =
      saved_number.is_null() ? sequential_number : saved_number.as_integer();
  const auto reserved = identity.numbers.find(native);
  require(
      number >= 1 && number <= 999999 &&
          (reserved == identity.numbers.end() || reserved->second == number),
      "O número de URL diverge da reserva pública do capítulo.");
  const auto &body = text(doc, "text");
  require(hash(body) == text(doc, "text_sha256"),
          "O texto do retrato diverge de seu hash nativo.");
  require(list(doc, "unsupported_layers").empty(),
          "Há camadas do documento ainda sem correspondência no leitor.");
  ChapterRenderer renderer(body, !optional(doc, "objects").is_null());

  const auto &semantic = doc.at("semantics");
  const auto version = semantic.at("version").as_integer();
  require((version == 2 || version == 3),
          "Versão ou relações semânticas sem projeção web.");
  std::set<std::string> annotation_anchors, private_section_anchors, other_annotation_anchors;
  std::map<std::string, std::string> state;
  for (const auto &anchor : semantic.at("anchors").as_array())
    require(state.emplace(text(anchor, "id"), text(anchor, "state")).second,
            "Âncora semântica repetida.");
  for (const auto &annotation : semantic.at("annotations").as_array())
    if (!optional(annotation, "anchor").is_null()) {
      const auto key=text(annotation,"anchor");
      annotation_anchors.insert(key);
      if(text(annotation,"type")=="inde.author.narrative-section")private_section_anchors.insert(key);
      else other_annotation_anchors.insert(key);
    }
  for(const auto &key:other_annotation_anchors)private_section_anchors.erase(key);

  std::map<std::string, Range> anchors;
  std::set<std::string> scene_ids;
  std::string full_scene;
  for (const auto &anchor : doc.at("anchors").as_array()) {
    const auto &key = text(anchor, "id");
    if(private_section_anchors.contains(key)) {
      require(anchors.emplace(key,Range{}).second,"Âncora repetida no retrato.");
      continue; // Includes empty/retired sections: never turn author names into public scenes.
    }
    if (!annotation_anchors.contains(key)) {
      const auto location = range(anchor, renderer.length());
      const auto public_id = Identity::lookup(identity.anchors, key, native);
      identifier(public_id);
      require(scene_ids.insert(public_id).second,
              "Identidade de cena repetida.");
      const auto &label = text(anchor, "label");
      require(words(label) > 0, "Cena sem identificação pública.");
      if (location.first == 0 && location.last == renderer.length()) {
        require(full_scene.empty(),
                "Mais de uma âncora cobre a cena completa.");
        full_scene = public_id;
      }
      renderer.scenes.push_back({location, public_id, label});
      require(anchors.emplace(key, location).second,
              "Âncora repetida no retrato.");
    } else {
      // Marcas arquivadas nunca saem no HTML e podem ter âncora inválida.
      require(anchors.emplace(key, Range{}).second,
              "Âncora repetida no retrato.");
      if (state.contains(key) && state.at(key) == "resolved")
        anchors.at(key) = range(anchor, renderer.length());
    }
  }
  renderer.root = full_scene.empty() ? "cena-" + id : full_scene;
  std::set<std::string> annotation_ids;
  for (const auto &annotation : semantic.at("annotations").as_array()) {
    const auto &key = text(annotation, "id");
    if(text(annotation,"type")=="inde.author.narrative-section") {
      diagnostics.push_back("Contexto autoral mantido privado: "+key);
      continue;
    }
    if (text(annotation, "status") == "archived") {
      diagnostics.push_back("Marcação arquivada omitida: " + key);
      continue;
    }
    require(text(annotation, "status") == "active" &&
                (annotation.at("version").as_integer() == 1 || annotation.at("version").as_integer() == 2) &&
                !present(optional(annotation, "opaque")),
            "Marcação semântica com estado ou versão incompatível.");
    const auto &kind = text(annotation, "type");
    if (kind.starts_with("inde.editor.") ||
        kind == "inde.semantic.marked-passage" ||
        kind == "inde.semantic.temporal-context" ||
        kind == "inde.semantic.materialization") {
      diagnostics.push_back(
          "Informação editorial ou de planejamento mantida privada: " + key);
      continue;
    }
    const auto *definition = project::find_annotation_type(
        project::builtin_annotation_types(), kind, static_cast<std::uint32_t>(annotation.at("version").as_integer()));
    require(definition, "Marcação sem correspondência pública: " + kind);
    const auto &fields = annotation.at("fields");
    const auto values = [&](std::string_view name) -> const A & {
      static const A empty;
      const auto &v = optional(fields, name);
      return v.is_null() ? empty : list(v, "values");
    };
    for (const auto &[name, field] : fields.as_object()) {
      const auto spec = std::ranges::find_if(
          definition->fields, [&](const auto &f) { return f.key == name; });
      require(spec != definition->fields.end(),
              "Campo semântico desconhecido: " + name);
      const auto &entries = list(field, "values");
      require(spec->multiple || entries.size() <= 1,
              "Campo semântico repetido: " + name);
      for (const auto &value : entries)
        if (spec->kind == project::SemanticFieldKind::Enum)
          require(std::ranges::find(spec->values, value.as_string()) !=
                      spec->values.end(),
                  "Valor semântico desconhecido: " + name);
    }
    for (const auto &field : definition->fields)
      if (field.required)
        require(!values(field.key).empty(),
                "Campo semântico obrigatório ausente: " + field.key);
    if(fields.as_object().contains(project::semantic_names_field)) {
      project::TextAnnotation presentation;
      presentation.type_key=kind;presentation.type_version=definition->version;
      for(const auto &field:definition->fields) {
        project::SemanticFieldValue value{field.kind,{}};
        for(const auto &v:values(field.key))value.values.push_back(v.as_string());
        if(!value.values.empty())presentation.fields.emplace(field.key,std::move(value));
      }
      // Validate naming metadata before omitting it from public attributes.
      // The writer's prose and public entity identity remain authoritative.
      (void)project::semantic_entity_names(presentation);
    }
    const auto joined = [&](std::string_view name, bool entities = false) {
      std::string out;
      for (const auto &v : values(name)) {
        auto value = v.as_string();
        if (entities) {
          require(
              people.contains(value),
              "Selecione na Edição a entidade referenciada pela marcação: " +
                  value);
          value = Identity::lookup(identity.entities, value);
        }
        if (!out.empty())
          out += ' ';
        out += value;
      }
      return out;
    };
    std::string attrs;
    const auto attr = [&](std::string_view name, const std::string &value) {
      if (!value.empty()) {
        attrs += ' ';
        attrs += name;
        attrs += "=\"";
        attrs += escape_html(value);
        attrs += '"';
      }
    };
    const auto public_id = Identity::lookup(identity.annotations, key, native);
    identifier(public_id);
    require(annotation_ids.insert(public_id).second,
            "Identidade semântica repetida.");
    if (kind == "inde.semantic.perspective") {
      const auto person = joined("person"), focus = joined("focalization");
      const auto type = focus == "external"   ? "objective"
                        : focus == "variable" ? "multiple"
                        : person == "third_person"
                            ? (focus == "omniscient" ? "third_person_omniscient"
                                                     : "third_person_limited")
                            : person;
      attr("data-pov-type", type);
      attr("data-pov-person", person);
      attr("data-focalization", focus);
      attr("data-pov-character", joined("viewpoint", true));
      attr("data-pov-scope", text(annotation, "scope"));
      if (text(annotation, "scope") == "document") {
        require(renderer.perspective.empty(),
                "Mais de uma perspectiva de Documento.");
        renderer.perspective = attrs;
        continue;
      }
    } else {
      const auto role = kind.substr(std::string("inde.semantic.").size());
      attr("data-role", role);
      if (role == "dialogue") {
        attr("data-speaker", joined("speaker", true));
        attr("data-addressee", joined("addressees", true));
        attr("data-medium", joined("medium"));
        attr("data-speech-act", joined("acts"));
        attr("data-interaction-role", joined("interaction"));
      } else if (role == "thought") {
        attr("data-thinker", joined("thinker", true));
        attr("data-thought-form", joined("form"));
        attr("data-thought-type", joined("kinds"));
      } else if (role == "narration")
        attr("data-narration-type", joined("kind"));
      else if (role == "description") {
        attr("data-target", joined("targets", true));
        attr("data-description-aspect", joined("aspects"));
      } else if (role == "entity-mention")
        attr("data-target", joined("target", true));
      else
        require(false, "Marcação sem correspondência pública: " + kind);
    }
    require(text(annotation, "scope") == "interval",
            "Escopo semântico público incompatível.");
    const auto &anchor = text(annotation, "anchor");
    require(anchors.contains(anchor) && state.contains(anchor) &&
                state.at(anchor) == "resolved",
            "Âncora sem resolução inequívoca.");
    renderer.annotations.push_back({anchors.at(anchor), public_id, attrs});
  }
  for (const auto &relation : list(semantic, "relations")) {
    const auto source = Identity::lookup(identity.annotations,
                                         text(relation, "source"), native),
               target = Identity::lookup(identity.annotations,
                                         text(relation, "target"), native);
    const auto from = std::ranges::find_if(
        renderer.annotations, [&](const auto &a) { return a.id == source; });
    const auto to = std::ranges::find_if(
        renderer.annotations, [&](const auto &a) { return a.id == target; });
    if (from == renderer.annotations.end() ||
        to == renderer.annotations.end()) {
      diagnostics.push_back(
          "Relação semântica sem dois extremos públicos mantida privada.");
      continue;
    }
    const auto type = text(relation, "type");
    require(type == "inde.semantic.response-to" ||
                type == "inde.semantic.reference" ||
                type == "inde.semantic.callback",
            "Relação semântica sem tradutor público.");
    const auto name = type == "inde.semantic.response-to" ? "data-response-to"
                      : type == "inde.semantic.callback"  ? "data-callback"
                                                          : "data-reference";
    // A single annotation can have several explicit targets of the same kind.
    const auto marker = std::string(" ") + name + "=\"";
    const auto at = from->attributes.find(marker);
    if (at == std::string::npos)
      from->attributes += marker + escape_html(target) + "\"";
    else {
      std::string extra_target = " ";
      extra_target += escape_html(target);
      from->attributes.insert(from->attributes.find('\"', at + marker.size()),
                              extra_target);
    }
  }

  for (const auto &format : list(doc, "formatting")) {
    const auto &style = text(format, "style");
    require((style == "bold" || style == "italic" || style == "underline") &&
                !present(optional(format, "value")),
            "Formatação inválida ou sem tradutor: " + style);
    renderer.formats.push_back({range(format, renderer.length()), {}, style});
  }
  const auto [html, count] = renderer.render(optional(doc, "objects"));
  A scenes;
  if (renderer.scenes.empty())
    renderer.scenes.push_back({{}, renderer.root, title});
  if (!optional(doc, "objects").is_null())
    std::ranges::stable_sort(renderer.scenes, {}, [&](const auto &scene) {
      return scene.id == renderer.root ? std::size_t{}
                                       : html.find(" id=\"" + scene.id + "\"");
    });
  std::size_t former{};
  bool first = true;
  for (const auto &scene : renderer.scenes) {
    const auto position =
        scene.id == renderer.root ? 0 : html.find(" id=\"" + scene.id + "\"");
    require(scene.id != "fim-do-capitulo" && position != html.npos &&
                (first || position > former),
            "A ordem das cenas diverge do texto ou o identificador está "
            "reservado.");
    scenes.emplace_back(
        O{{"id", "guia-" + (full_scene.empty() && renderer.root == scene.id
                                ? id
                                : scene.id)},
          {"ancora", scene.id},
          {"titulo_cena", scene.label},
          {"visibilidade", "publica"},
          {"relevancia", "nao_avaliada"},
          {"avaliacao_conteudo", "pendente"},
          {"avisos_conteudo", A{}},
          {"descricao", ""}});
    former = position;
    first = false;
  }
  return {id, title, html, number, count, std::move(scenes)};
}

Work project_work(const V &item, const Site &site, bool catalog,
                  std::vector<std::string> &diagnostics) {
  const auto &edition = item.at("edition");
  const auto &snapshot = item.at("snapshot");
  const auto &data = snapshot.at("work");
  const auto version = snapshot.at("version").as_integer(),
             schema = snapshot.at("source_schema").as_integer();
  const auto &identity_data = optional(snapshot, "public_identity");
  require(text(snapshot, "protocol") == "inde.web.snapshot" &&
              (version == 1 || version == 2) &&
              text(snapshot, "source_base") ==
                  "89b47f27e83d76e1ef61a46cb6c29b8c75c305c4" &&
              (schema == 28 || schema == 37) &&
              (version == 2) == !identity_data.is_null(),
          "Versão ou base do retrato incompatível.");
  require(!edition.at("removed").as_boolean() &&
              text(edition, "site_id") == site.id &&
              text(edition, "work_id") == text(data, "id") &&
              text(edition, "structure_id") == text(snapshot, "structure_id"),
          "As fontes não correspondem à Edição selecionada.");
  require(text(data, "language") == "pt-BR",
          "O leitor desta versão usa pt-BR.");
  Work work;
  work.id = text(data, "id");
  work.source_id = work.id;
  work.title = text(data, "title");
  work.synopsis = text(data, "synopsis");
  work.slug = text(edition, "slug");
  work.folder = catalog ? "obra-" + work.id : "obra";
  Identity identity;
  identity.read(identity_data, work, work.slug);
  identifier(work.id);
  route(work.slug);
  if (!(identity_data.is_null() && catalog && work.folder.starts_with("obra-")))
    route(work.folder);
  editorial_text(work.title, "o título da Obra");
  editorial_text(work.synopsis, "a sinopse");
  for (const auto &note : list(snapshot, "omissions"))
    diagnostics.push_back(note.as_string());

  std::set<std::string> people, public_people, documents;
  std::set<std::int64_t> numbers;
  for (const auto &person : snapshot.at("entities").as_array()) {
    identifier(text(person, "type"));
    const auto &id = text(person, "id");
    const auto public_id = Identity::lookup(identity.entities, id);
    identifier(public_id);
    require(people.insert(id).second && public_people.insert(public_id).second,
            "Identidade de personagem repetida.");
    editorial_text(text(person, "name"), "o nome do personagem");
    work.entities.emplace_back(O{{"id", public_id},
                                 {"name", text(person, "name")},
                                 {"summary", text(person, "summary")},
                                 {"type", text(person, "type")}});
    if (text(person, "type") == "character")
      work.characters.emplace_back(
          O{{"id", public_id},
            {"nome", text(person, "name")},
            {"descricao_curta", text(person, "summary")},
            {"aliases", A{}}});
  }
  for (const auto &unit : snapshot.at("units").as_array()) {
    auto chapter_data = chapter(
        unit, identity, people,
        static_cast<std::int64_t>(work.chapters.size()) + 1, diagnostics);
    require(documents.insert(chapter_data.id).second &&
                numbers.insert(chapter_data.number).second,
            "Identidade ou número de capítulo repetido na Obra.");
    work.chapters.push_back(std::move(chapter_data));
  }
  require(!work.chapters.empty(),
          "A Edição precisa de ao menos um capítulo público.");
  return work;
}
} // namespace


Selection project_selection(const V &payload) {
  const bool catalog = text(payload, "protocol") == "inde.web.catalog";
  const auto version = payload.at("version").as_integer();
  require((catalog || text(payload, "protocol") == "inde.web.edition") &&
              (version == 1 || version == 2 || (catalog && version == 3)),
          "Retrato de Edição ou catálogo incompatível.");
  Selection selection;
  selection.site = site_from_json(payload.at("site"));
  const auto &site = selection.site;
  require(!site.removed, "Restaure o Site antes de gerar.");
  selection.pages = catalog && site.destination == "github";
  const auto &items = catalog ? payload.at("editions").as_array() : A{payload};
  require(items.size() <= 100 &&
              (!catalog || items.size() == site.catalog.size()),
          "Catálogo inválido.");

  std::string project;
  bool uses_identity{};
  std::set<std::string> editions, folders, serial_ids;
  std::map<std::string, std::string> public_routes, characters;
  const auto exclusive = [&](const std::string &id) {
    require(!characters.contains(id) && serial_ids.insert(id).second,
            "Identidade pública repetida: " + id);
  };
  for (const auto &item : items) {
    const auto &snapshot = item.at("snapshot");
    const auto &edition = item.at("edition");
    const auto &id = text(edition, "id");
    require(editions.insert(id).second &&
                (!catalog || site.catalog.at(selection.works.size()) == id),
            "O catálogo diverge da seleção salva.");
    if (project.empty())
      project = text(snapshot, "project_id");
    require(!project.empty() && project == text(snapshot, "project_id"),
            "O catálogo reúne fontes de Projetos distintos.");
    uses_identity =
        uses_identity || !optional(snapshot, "public_identity").is_null();
    auto work = [&] {
      try {
        return project_work(item, site, catalog, selection.diagnostics);
      } catch (const std::exception &error) {
        throw std::runtime_error("Edição " + text(edition, "title") + ": " +
                                 error.what());
      }
    }();
    require(folders.insert(work.folder).second,
            "Pasta pública já usada por outra Obra: " + work.folder);
    require(public_routes.emplace(work.slug, work.folder).second,
            "Endereço público já usado por outra Obra: " + work.slug);
    for (const auto &alias : work.aliases)
      require(public_routes.emplace(alias.as_string(), work.folder).second,
              "Endereço anterior já utilizado: " + alias.as_string());
    for (const auto &suffix :
         {"", "-grupo-simples", "-volume-simples", "-arco-simples"})
      exclusive(work.id + suffix);
    for (const auto &chapter : work.chapters) {
      exclusive(chapter.id);
      for (const auto &scene : chapter.scenes)
        exclusive(text(scene, "id"));
    }
    for (const auto &person : work.characters) {
      const auto &key = text(person, "id");
      const auto definition = json::serialize(person, false);
      const auto [found, inserted] = characters.emplace(key, definition);
      require(!serial_ids.contains(key) &&
                  (inserted || found->second == definition),
              "O mesmo personagem tem definições públicas incompatíveis entre "
              "Obras: " +
                  key);
    }
    selection.works.push_back(std::move(work));
  }
  const auto &comics = list(payload, "comics");
  require(
      (version == 3) == !comics.empty() &&
          (comics.empty() || (catalog && comics.size() == site.comics.size())),
      "Seleção de comics incompatível.");
  require(version == 3 || (version == 2) == uses_identity,
          "Versão de produção incompatível com o mapa público.");
  std::set<std::string> comic_ids;
  std::size_t comic_index{};
  for (const auto &entry : comics) {
    auto book = comic::decode(entry.at("book"));
    comic::validate(book);
    require(!book.removed && !book.panels.empty() &&
                book.id == site.comics.at(comic_index++) &&
                comic_ids.insert(book.id).second,
            "Comic retirado, vazio ou repetido.");
    const auto &source = entry.at("work");
    require(book.work_id == text(source, "id"),
            "Comic vinculado a outra Obra.");
    auto found = std::ranges::find_if(selection.works, [&](const auto &work) {
      return work.source_id == book.work_id;
    });
    if (found == selection.works.end()) {
      Work work;
      work.id = book.work_id;
      work.source_id = book.work_id;
      work.title = text(source, "title");
      work.synopsis = text(source, "synopsis");
      // One stable work page even when the work has no selected novel edition.
      work.slug = "comic-" + book.work_id;
      work.folder = "obra-" + work.id;
      identifier(work.id);
      route(work.slug);
      editorial_text(work.title, "o título da Obra");
      require(folders.insert(work.folder).second &&
                  public_routes.emplace(work.slug, work.folder).second,
              "Endereço de Obra comic repetido.");
      for (const auto &suffix :
           {"", "-grupo-simples", "-volume-simples", "-arco-simples"})
        exclusive(work.id + suffix);
      selection.works.push_back(std::move(work));
      found = std::prev(selection.works.end());
    }
    require(std::ranges::none_of(
                found->comics,
                [&](const auto &other) { return other.slug == book.slug; }),
            "Comics da mesma Obra precisam de endereços distintos.");
    found->comics.push_back(comic::public_book(book));
  }
  require(selection.works.size() <= 100,
          "O catálogo excede 100 Obras; nada foi truncado.");
  for (const auto &[slug, folder] : public_routes)
    require(!folders.contains(slug) || folder == slug,
            "Um endereço coincide com a pasta de outra Obra: " + slug);
  return selection;
}
} // namespace inde::publication::literary
