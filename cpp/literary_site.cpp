#include "literary_site.hpp"

#include "literary_projection.hpp"
#include "publication_package.hpp"
#include "object_publication.hpp"
#include <algorithm>
#include <glib.h>
#include <memory>
#include <regex>

namespace inde::publication {
namespace {
namespace fs = std::filesystem;
namespace json = persistence::json;
using literary::escape_html;

void require(bool condition, const std::string &message) {
  if (!condition)
    throw std::runtime_error(message);
}

std::string compact(const V &value) {
  auto bytes = json::serialize(value, false);
  if (bytes.ends_with('\n'))
    bytes.pop_back();
  return bytes;
}

void replace_all(std::string &text, std::string_view old, std::string_view next) {
  for (std::size_t at = 0; (at = text.find(old, at)) != text.npos; at += next.size())
    text.replace(at, old.size(), next);
}

void insert_head(std::string &html, const std::string &meta) {
  const auto at = html.find("<head>");
  require(at != html.npos, "Modelo do leitor sem cabeçalho.");
  html.insert(at + 6, meta);
}

std::string brand(std::string html, const Site &site) {
  for (const auto &[token, value] : {std::pair{"__INDE_NOME__", &site.name}, {"__INDE_AUTOR__", &site.author},
                                   {"__INDE_DESCRICAO__", &site.description}})
    replace_all(html, token, escape_html(*value));
  auto config = compact(O{{"nome", site.name}, {"autor", site.author}, {"descricao", site.description},
                          {"tema", site.theme}});
  replace_all(config, "<", "\\u003c");
  replace_all(config, ">", "\\u003e");
  replace_all(config, "&", "\\u0026");
  insert_head(html, "\n<script id=\"inde-site\" type=\"application/json\">" + config +
      "</script><script>window.INDE_SITE=JSON.parse(document.getElementById(\"inde-site\").textContent);</script>");
  return html;
}

std::string rebase(std::string html, const std::string &prefix) {
  if (prefix.empty())
    return html;
  static const std::regex attribute("((?:href|src|action)=\")(/(?!/)[^\"]*)");
  std::string output;
  std::size_t offset{};
  for (auto match = std::sregex_iterator(html.begin(), html.end(), attribute);
       match != std::sregex_iterator(); ++match) {
    const auto at = static_cast<std::size_t>(match->position(2));
    output.append(html, offset, at - offset);
    const auto path = match->str(2);
    if (path != prefix && !path.starts_with(prefix + "/"))
      output += prefix;
    offset = at;
  }
  output.append(html, offset, html.npos);
  return output;
}

std::string canonical(const std::string &origin, const std::string &url) {
  return origin.empty() ? "" : "<link rel=\"canonical\" href=\"" + escape_html(origin + url) + "\">";
}

std::string page(std::string html, const Site &site, const std::string &folder,
                 const std::string &url, const std::string &chapter = {}) {
  std::string extra = "\n<base href=\"" + escape_html(site.base_path + "/" + folder + "/") + "\">\n";
  if (!site.origin.empty())
    extra += canonical(site.origin, url) + "\n";
  if (!chapter.empty())
    extra += std::string("<meta name=\"literature-capitulo\" content=\"") + escape_html(chapter) + "\">\n";
  insert_head(html, extra);
  replace_all(html, "href=\"#", "href=\"" + url + "#");
  return html;
}

std::string redirect(const std::string &url) {
  return "<!doctype html><html lang=\"pt-BR\"><head><meta charset=\"utf-8\">"
         "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
         "<title>Literature</title><script>location.replace(" + compact(url) +
         "+location.search+location.hash);</script></head><body><p><a href=\"" + escape_html(url) +
         "\">Continuar para a obra</a></p></body></html>";
}

std::string offline_fragment(const literary::Chapter &chapter) {
  auto html = chapter.html;
  // Native generated tags/styles and verified inline PNGs; no authored HTML.
  replace_all(html, " id=\"", " id=\"" + chapter.id + "--");
  return html;
}

std::pair<std::string, std::string> offline(const literary::Work &work, const Site &site,
    const A &entities, std::string linear, std::string reader) {
  std::string index, fragments;
  A chapters, chapter_index;
  std::int64_t order{};
  for (const auto &chapter : work.chapters) {
    const auto title = escape_html(chapter.title);
    const auto fragment = offline_fragment(chapter);
    index += "<li><a href=\"#" + chapter.id + "\">" + title + "</a></li>";
    fragments += "<section id=\"" + chapter.id + "\"><h2>" + title + "</h2>" + fragment + "</section>";
    O entry{{"id", chapter.id}, {"title", chapter.title}, {"order", order++}};
    chapter_index.emplace_back(entry);
    entry.emplace("html", fragment);
    chapters.emplace_back(std::move(entry));
  }
  // Expand the fixed tokens in one pass so author text cannot introduce new tokens.
  const std::map<std::string_view, std::string> tokens{
    {"@@TITULO@@", escape_html(work.title)}, {"@@AUTOR@@", escape_html(site.author)},
    {"@@INDICE@@", std::move(index)}, {"@@CAPITULOS@@", std::move(fragments)}};
  static const std::regex slot("@@[A-Z]+@@");
  std::string linear_html;
  std::size_t offset{};
  for (auto match = std::sregex_iterator(linear.begin(), linear.end(), slot);
       match != std::sregex_iterator(); ++match) {
    const auto at = static_cast<std::size_t>(match->position());
    linear_html.append(linear, offset, at - offset);
    const auto token = match->str();
    linear_html += tokens.at(token);
    offset = at + token.size();
  }
  linear_html.append(linear, offset, linear.npos);

  const auto volume = work.id + "-volume-simples";
  const auto payload = compact(O{{"id", work.id}, {"title", work.title}, {"total_chapters", order},
      {"entities", entities},
      {"volumes", A{O{{"id", volume}, {"title", "Leitura"}, {"order", 0}, {"chapters", std::move(chapters)}}}},
      {"collections", A{O{{"id", work.id + "-grupo-simples"}, {"title", "Obra"},
        {"volumes", A{O{{"id", volume}, {"title", "Leitura"}, {"order", 0},
          {"arcs", A{O{{"title", "Capítulos"}, {"chapters", std::move(chapter_index)}}}}}}}}}}});
  const auto encoded = std::unique_ptr<char, decltype(&g_free)>(g_base64_encode(
      reinterpret_cast<const guchar *>(payload.data()), payload.size()), &g_free);
  constexpr std::string_view start_marker = "<!-- LIBRARY_DATA_START -->";
  const auto start = reader.find(start_marker);
  require(start != reader.npos, "Modelo autocontido sem marcador de dados.");
  const auto insertion = start + start_marker.size();
  const auto stop = reader.find("<!-- LIBRARY_DATA_END -->", insertion);
  require(stop != reader.npos, "Modelo autocontido sem fechamento dos dados.");
  reader.replace(insertion, stop - insertion,
      std::string("\n<script id=\"libraryData\" type=\"text/plain\" data-encoding=\"base64\">") +
      encoded.get() + "</script>\n");
  return {std::move(linear_html), std::move(reader)};
}

std::string date() {
  const auto now = std::unique_ptr<GDateTime, decltype(&g_date_time_unref)>(
      g_date_time_new_now_local(), &g_date_time_unref);
  const auto result = std::unique_ptr<char, decltype(&g_free)>(
      g_date_time_format(now.get(), "%Y-%m-%d"), &g_free);
  return result.get();
}

void validate_site(const Site &site) {
  for (const auto *text : {&site.name, &site.author, &site.description})
    require(!text->empty() && g_utf8_validate(text->data(), static_cast<gssize>(text->size()), nullptr) &&
            g_utf8_strlen(text->c_str(), -1) <= 500, "Preencha nome, autoria e descrição do Site.");
  require(site.theme == "verde" || site.theme == "violeta" || site.theme == "ambar", "Tema do Site inválido.");
  require(std::regex_match(site.base_path, std::regex("(/[A-Za-z0-9_-]+)*")), "Caminho base inválido.");
  require(site.destination == "local" || site.destination == "pacote" || site.destination == "github",
          "Destino do Site inválido.");
  publication_domain(site.origin);
  validate_pages_location(site);
  publication_domain(site.community.api);
  const auto &key = site.community.public_key;
  require(key.empty() || std::regex_match(key, std::regex("[A-Za-z0-9_-]{1,100}")),
          "Chave pública do serviço inválida.");
  require(!(site.community.comments || site.community.reactions) || (!site.community.api.empty() && !key.empty()),
          "Informe a URL e a chave pública do serviço de comentários e reações.");
  if (site.destination == "github")
    require(!site.origin.empty() && !site.repository.empty() && !site.branch.empty(), "Destino GitHub incompleto.");
}

void assets(SitePackage &package, const fs::path &resources, const Site &site) {
  constexpr auto limit = 4 * 1024 * 1024;
  const std::map<std::string, std::string> colors{{"verde", "#8be8d0"}, {"violeta", "#c4b5fd"}, {"ambar", "#f2cb88"}};
  for (const auto *folder : {"css-global", "js-global"})
    for (const auto &asset : fs::directory_iterator(resources / folder)) {
      const auto name = asset.path().filename();
      require(name.extension() == (std::string_view(folder) == "css-global" ? ".css" : ".js"),
              "Recurso do leitor fora do contrato: " + name.string());
      auto data = read_publication_file(asset.path(), limit);
      if (name == "global.css")
        data += "\n:root{--acento-primario:" + colors.at(site.theme) + ";--acento-hover:#eeeaf9;}";
      package.put(fs::path(folder) / name, data);
    }
  package.put("assets/imagens/personagem.svg", read_publication_file(resources / "personagem.svg", limit));
  package.put("assets/imagens/marca.svg", "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 80 100\">"
      "<rect width=\"80\" height=\"100\" rx=\"8\" fill=\"#232139\"/><path d=\"M20 24h40M20 36h40M20 48h28\" "
      "stroke=\"#c4b5fd\" stroke-width=\"3\"/><path d=\"M20 70h40\" stroke=\"#c4b5fd\"/>"
      "<text x=\"40\" y=\"90\" text-anchor=\"middle\" fill=\"#eee\" font-size=\"11\">INDE</text></svg>");
}

void render_site(SitePackage &package, const fs::path &resources, const literary::Selection &selection) {
  const auto &site = selection.site;
  const auto &base = site.base_path;
  const auto &community = site.community;
  const bool composed=std::ranges::any_of(selection.works,[](const auto &work){return std::ranges::any_of(work.chapters,[](const auto &chapter){return chapter.html.find("class=\"inde-composition\"")!=std::string::npos;});});
  const auto put_page = [&](const fs::path &path, std::string html) {
    if(composed && html.find("<head>")!=html.npos) insert_head(html,"<style>"+literary::object_publication_css()+"</style>");
    package.put(path, rebase(std::move(html), base));
  };
  const auto templates = resources / "modelos";
  constexpr auto limit = 4 * 1024 * 1024;
  const auto work_view = brand(read_publication_file(templates / "index-obra.html", limit), site);
  const auto chapter_view = brand(read_publication_file(templates / "leitor.html", limit), site);
  const auto linear = read_publication_file(templates / "leitor-linear.html", limit);
  const auto reader = read_publication_file(templates / "leitor-autocontido.html", limit);
  auto home = brand(read_publication_file(resources / "home.html", limit), site);
  if (!site.origin.empty())
    insert_head(home, canonical(site.origin, base + "/home/"));
  put_page("home/index.html", std::move(home));
  assets(package, resources, site);
  const auto start = "<!doctype html><html lang=\"pt-BR\"><meta charset=\"utf-8\">"
      "<meta http-equiv=\"refresh\" content=\"0;url=home/\"><title>" + escape_html(site.name) +
      "</title><a href=\"home/\">Abrir biblioteca</a></html>";
  package.put("index.html", start);
  package.put("index-app.html", start);
  package.put(".nojekyll", "");
  put_page("404.html", "<!doctype html><html lang=\"pt-BR\"><meta charset=\"utf-8\">"
      "<title>Página não encontrada</title><a href=\"" + base + "/home/\">Voltar à biblioteca</a></html>");
  const auto *privacy = community.comments || community.reactions
      ? "Se você usar comentários ou reações, a solicitação será enviada ao serviço do Site."
      : "Comentários e reações estão desativados nesta edição.";
  package.put("privacidade.html", "<!doctype html><html lang=\"pt-BR\"><meta charset=\"utf-8\">"
      "<title>Leitura e privacidade</title><h1>Leitura e privacidade</h1><p>Este site guarda preferências de leitura "
      "e progresso no navegador. " + std::string(privacy) + "</p><p>Responsável pela publicação: " +
      escape_html(site.author) + ".</p></html>");
  package.put_json("configuracao-site.json", O{{"schema_version", 2}, {"url_publica", site.origin}, {"caminho_base", base},
      {"comentarios", O{{"ativado", community.comments}, {"obras", true}, {"capitulos", true},
        {"api_url", community.api}, {"turnstile_site_key", community.public_key}}},
      {"reacoes", O{{"ativado", community.reactions}, {"obras", true}, {"capitulos", true}}}});

  A contents, search, threads;
  const auto published = date();
  const auto thread = [&](const std::string &work, const V &chapter, const std::string &title, const std::string &url) {
    if (community.comments || community.reactions)
      threads.emplace_back(O{{"id", compact(A{"literature", work, chapter})}, {"title", title}, {"url", site.origin + url},
        {"comments_enabled", community.comments}, {"reactions_enabled", community.reactions}});
  };
  for (const auto &work : selection.works) {
    const fs::path folder(work.folder), slug(work.slug);
    const auto url = base + "/" + work.slug + "/";
    const auto cover = base + "/assets/imagens/marca.svg";
    const auto order = static_cast<std::int64_t>(contents.size()) + 1;
    const auto num_chapters = static_cast<std::int64_t>(work.chapters.size());
    const auto put_redirect = [&](const fs::path &path, const std::string &target) { put_page(path, redirect(target)); };
    put_page(slug / "index.html", page(work_view, site, work.folder, url));
    put_page(folder / "leitor.html", chapter_view);
    put_redirect(folder / "index-obra.html", url);
    if (folder != slug)
      put_redirect(folder / "index.html", url);
    for (const auto &alias : work.aliases)
      put_redirect(fs::path(alias.as_string()) / "index.html", url);
    thread(work.id, nullptr, work.title, url);
    search.emplace_back(O{{"tipo", "obra"}, {"titulo", work.title}, {"texto", work.synopsis}, {"url", url}});

    A chapters, entities, comic_editions;
    for(const auto &book:work.comics){
      const auto comic_root=work.slug+"/comic/"+book.slug;
      const auto comic_url=base+"/"+comic_root+"/";
      const auto snapshot=comic::public_snapshot(book,encode(site),resources);
      const auto prefix=book.slug+"/";
      for(const auto &[name,value]:snapshot.at("files").as_object())if(name.starts_with(prefix)){
        comic::Asset asset;asset.data=value.as_string();auto bytes=comic::raw_asset(asset);
        if(fs::path(name).extension()==".html"){
          replace_all(bytes,"href=\"../home/\"","href=\""+base+"/home/\"");
          std::string back="<nav aria-label=\"Versões da obra\"><a data-link-obra href=\""+url+"\">← Voltar à obra</a>";
          if(!work.chapters.empty())back+=" · <a data-link-novel href=\""+url+"capitulo-"+std::to_string(work.chapters.front().number)+"/\">Ler novel</a>";
          back+="</nav>";replace_all(bytes,"</header>",back+"</header>");
        }
        package.put(fs::path(comic_root)/name.substr(prefix.size()),bytes);
      }
      comic_editions.emplace_back(O{{"id",book.id},{"titulo",book.title},{"url_publica",comic_url},{"quadros",static_cast<std::int64_t>(book.panels.size())}});
      search.emplace_back(O{{"tipo","comic"},{"titulo",book.title},{"texto",""},{"url",comic_url}});
    }
    std::int64_t total_words{};
    for (const auto &chapter : work.chapters) {
      const auto public_number = std::to_string(chapter.number);
      const auto route = "capitulo-" + public_number;
      const auto chapter_url = url + route + "/";
      const auto file = "writed/" + chapter.id + ".html";
      total_words += chapter.words;
      chapters.emplace_back(O{{"id", chapter.id}, {"titulo", chapter.title}, {"numero", public_number},
        {"ordem", static_cast<std::int64_t>(chapters.size()) + 1}, {"numero_url", chapter.number}, {"arquivo", file},
        {"estado_publicacao", "publicado"}, {"publicado_em", published}, {"personagens_ids", A{}},
        {"cenas", chapter.scenes}, {"palavras", chapter.words}, {"data_publicacao", published}, {"url_publica", chapter_url}});
      package.put(folder / file, chapter.html);
      put_page(slug / route / "index.html", page(chapter_view, site, work.folder, chapter_url, chapter.id));
      for (const auto &alias : work.aliases)
        put_redirect(fs::path(alias.as_string()) / route / "index.html", chapter_url);
      thread(work.id, chapter.id, chapter.title + " — " + work.title, chapter_url);
      search.emplace_back(O{{"tipo", "capitulo"}, {"titulo", chapter.title}, {"texto", ""}, {"url", chapter_url}});
    }
    entities=work.entities;
    if(!work.chapters.empty()){
    auto [linear_html, reader_html] = offline(work, site, entities, linear, reader);
    if (std::ranges::any_of(work.chapters,[](const auto &chapter){return chapter.html.find("class=\"inde-composition\"")!=std::string::npos;})) {
      const auto css="<style>"+literary::object_publication_css()+"</style>";
      const auto style=linear_html.find("<style>");
      require(style!=linear_html.npos,"Modelo linear sem estilo de leitura.");
      linear_html.insert(style+7,literary::object_publication_css());
      insert_head(reader_html,css);
    }
    package.put(folder / "offline.html", linear_html);
    auto semantic_runtime=read_publication_file(resources/"js-global/semantica.js",limit);
    const auto offline_config=R"JS(
window.Unilit=window.Unilit||{ler(k,d){try{return JSON.parse(localStorage.getItem(k))??d}catch{return d}},salvar(k,v){try{localStorage.setItem(k,JSON.stringify(v))}catch{}},revelar(){return true}};
window.IndeOfflineSemantics={current:null,container:null,dispose(){this.current?.desmontar();this.container?.remove();},mount(root,library){this.container=document.createElement('aside');root.before(this.container);this.current=SemanticaLiterature.montar({obra:{id_obra:library.id,entidades:library.entities||[]},estrutura:{sagas:[]},raiz:root,area:document.documentElement,destino:this.container});}};
)JS";
    // Keep the semantic auxiliaries inside the downloadable HTML, with no network requests.
    insert_head(reader_html,"<script>"+semantic_runtime+offline_config+"</script><style>[data-semantic-hint][hidden],[data-semantic-pov][hidden]{display:none!important}button[data-semantic-hint]{font:inherit;font-size:.8em;padding:.2em .4em;margin:.2em}dialog[data-semantic-entity]{max-width:min(36rem,90vw);color:CanvasText;background:Canvas}</style>");
    package.put(folder / "leitor-autocontido.html", reader_html);
    }

    O metadata{{"id_obra", work.id}, {"slug", work.folder}, {"titulo", work.title}, {"autor", site.author},
      {"sinopse", work.synopsis}, {"capa_url", cover}, {"status", "Em Lançamento"}, {"formato", "Publicação seriada"},
      {"tags", A{}}, {"temas", A{}}, {"generos", A{}}, {"total_capitulos", num_chapters}, {"total_palavras", total_words},
      {"ordem_catalogo", order}, {"url_publica", url}, {"endereco_publico", work.slug},
      {"comics",comic_editions},{"formatos",work.chapters.empty()?A{V("comic")}:work.comics.empty()?A{V("novel")}:A{V("novel"),V("comic")}}};
    auto entry = metadata;
    entry.emplace("ultima_publicacao", published);
    contents.emplace_back(std::move(entry));
    metadata.merge(O{{"schema_version", 2}, {"idioma", "pt-BR"}, {"enderecos_anteriores", work.aliases},
      {"estado_obra", "em_andamento"}, {"estado_publicacao", "publicado"}, {"avisos_conteudo", A{}},
      {"capa", O{{"src", cover}, {"alt", "Capa de " + work.title}}}, {"personagens", work.characters}, {"entidades",work.entities}, {"lore", A{}}});
    package.put_json(folder / "dados/info-obra.json", metadata);
    A arcs{O{{"id", work.id + "-arco-simples"}, {"nome", "Capítulos"}, {"ordem", 1}, {"capitulos", std::move(chapters)}}};
    A volumes{O{{"id", work.id + "-volume-simples"}, {"nome", "Leitura"}, {"ordem", 1}, {"arcos", std::move(arcs)}}};
    A sagas{O{{"id", work.id + "-grupo-simples"}, {"nome", "Obra"}, {"ordem", 1}, {"volumes", std::move(volumes)}}};
    package.put_json(folder / "dados/estrutura.json", O{{"schema_version", 2}, {"sagas", work.chapters.empty()?A{}:std::move(sagas)},
      {"total_capitulos", num_chapters}, {"total_palavras", total_words}});
  }
  package.put_json("catalogo.json", contents);
  package.put_json("busca.json", O{{"schema_version", 2}, {"itens", std::move(search)}});
  package.put_json("comentarios-manifesto.json", O{{"schema_version", 1}, {"threads", std::move(threads)}});
  package.put_json("geracao.json", O{{"schema_version", 1}, {"fontes", hash(compact(package.files()))}});
}
}

std::string generate_literary_site(const fs::path &snapshot, const fs::path &destination,
                                  const fs::path &resources, const std::string &expected_hash) {
  const auto bytes = read_publication_file(snapshot, 32 * 1024 * 1024);
  require(hash(bytes) == expected_hash, "O retrato mudou. Prepare a Edição ou o Catálogo novamente.");
  const auto selection = literary::project_selection(json::parse(bytes));
  validate_site(selection.site);
  SitePackage package(destination);
  render_site(package, resources, selection);
  package.finish(selection.site, "inde-publicacao-cpp-01", false, selection.pages);
  return compact(O{{"site", destination.string()}, {"avisos", strings(selection.diagnostics)}});
}
}
