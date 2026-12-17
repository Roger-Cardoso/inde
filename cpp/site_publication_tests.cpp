#include "comic_service.hpp"
#include "publication_service.hpp"
#include <fstream>
#include <iostream>
using namespace inde;
using namespace inde::publication;
namespace fs = std::filesystem;
void save(const fs::path &p, const V &v) {
  std::ofstream(p) << persistence::json::serialize(v, true);
}
int main(int argc, char **argv) {
  try {
    if (argc == 4 && std::string_view(argv[1]) == "--reabrir") {
      application::ProjectService reopened;
      reopened.open(argv[2]);
      Service service(reopened);
      const auto site = service.sites().front();
      save(argv[3],
           persistence::json::parse(
               service.prepare_catalog(site.id, site.revision).payload));
      return 0;
    }
    if (argc != 2)
      throw std::runtime_error("Use pasta nova");
    const fs::path root = argv[1];
    if (fs::exists(root))
      throw std::runtime_error("Pasta existente");
    fs::create_directories(root);
    setenv("XDG_CONFIG_HOME", (root / "perfil").c_str(), 1);
    application::ProjectService source;
    source.create(root / "Biblioteca.inde", "Publicação fictícia");
    auto w = source.start_work("Uma luz", "", "Universo fictício");
    w.synopsis = "Uma história curta sobre uma luz no mar.";
    source.update_work(w);
    auto node = source.create_structural_node(
        w.id, {}, project::StructuralNodeType::Chapter, "A luz");
    auto doc = source.writing().create_document("A luz", node.id);
    doc.content = "A luz voltou.";
    doc = source.writing().update_document(doc);
    source.save();
    Service pub(source);
    Site site;
    site.name = "Biblioteca fictícia";
    site.author = "Autoria fictícia";
    site.description = "Novels e comics no mesmo acervo.";
    site.base_path = "/Literature";
    site = pub.create_site(site);
    Edition e;
    e.site_id = site.id;
    e.work_id = w.id;
    e.structure_id = source.structures().active_editorial(w.id)->id;
    e.title = "Texto curto";
    e.slug = "uma-luz";
    e.choices[node.id] = {true, {doc.id}};
    e = pub.create_edition(e);
    site = pub.update_catalog(site.id, site.revision, {e.id});
    save(root / "curto.json",
         persistence::json::parse(
             pub.prepare_catalog(site.id, site.revision).payload));
    save(root / "ids.json",
         O{{"site", site.id},
           {"work", w.id},
           {"edition", e.id},
           {"document", doc.id},
           {"project", (root / "Biblioteca.inde").string()}});

    A checks;
    const auto check = [&](bool ok, const std::string &label) {
      if (!ok)
        throw std::runtime_error(label);
      checks.emplace_back(O{{"id", "N" + std::to_string(checks.size() + 1)},
                            {"name", label},
                            {"passed", true}});
      save(root / "native-results.json", checks);
    };
    const auto rejects = [&](auto fn) {
      try {
        fn();
        return false;
      } catch (const std::exception &) {
        return true;
      }
    };
    auto short_prepared = pub.prepare_catalog(site.id, site.revision);
    check(persistence::json::parse(short_prepared.payload)
                      .at("editions")
                      .as_array()
                      .size() == 1 &&
              e.public_numbers.size() == 1,
          "Texto curto em uma única unidade é preparado");
    comic::Service comics(pub);
    auto book = comic::example(w.id);
    book.title = "Uma luz · comic";
    book.slug = "uma-luz-em-quadros";
    book.panels.front().elements.front().source_document =
        "SEGREDO-REFERENCIA-AUTORAL";
    book.panels.front().elements.front().source_hash = hash("origem privada");
    comic::Asset asset;
    asset.id = project::new_uuid();
    asset.name = "SEGREDO-ARTE-NAO-USADA";
    asset.mime = "image/png";
    asset.data = "iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAYAAABytg0kAAAAEUlEQVR4nGNwa"
                 "DjwH4QZYAwAVPQJ/Q4itk8AAAAASUVORK5CYII=";
    book.assets.emplace(asset.id, asset);
    auto font = comic::import_asset(
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", true);
    book.panels.front().elements.front().font_asset = font.id;
    book.assets.emplace(font.id, font);
    book = comics.save(book, 0);
    check(pub.is_current(short_prepared) && pub.site(site.id).comics.empty(),
          "Comic cadastrado não entra automaticamente no Site");
    site = pub.update_catalog(site.id, site.revision, {e.id}, {book.id});
    auto mixed = pub.prepare_catalog(site.id, site.revision);
    save(root / "misto.json", persistence::json::parse(mixed.payload));
    check(pub.site(site.id).comics == std::vector<std::string>{book.id} &&
              pub.is_current(mixed),
          "Mesma Obra seleciona novel e comic e conserva a seleção");
    check(mixed.payload.find("SEGREDO-") == std::string::npos,
          "Retrato público omite origem privada e arte não usada");
    book.title += " revista";
    book = comics.save(book, book.revision);
    check(!pub.is_current(mixed),
          "Revisar comic selecionado invalida a preparação");
    mixed = pub.prepare_catalog(site.id, site.revision);
    save(root / "misto.json", persistence::json::parse(mixed.payload));
    auto other = comic::example(w.id);
    other.slug = "outro-comic";
    other = comics.save(other, 0);
    other.title += " privado";
    other = comics.save(other, other.revision);
    check(pub.is_current(mixed),
          "Revisar comic fora da seleção conserva a preparação atual");
    check(rejects([&] {
            pub.update_catalog(site.id, site.revision, {e.id},
                               {book.id, book.id});
          }),
          "Comic repetido no catálogo é recusado");
    check(rejects([&] { comics.retire(book.id, book.revision, true); }),
          "Retirada de comic selecionado pede sua remoção do catálogo");
    const auto old = site;
    site.description += " Conferida.";
    site = pub.update_site(site, site.revision);
    check(rejects([&] { pub.update_catalog(site.id, old.revision, {}, {}); }),
          "Seleção com revisão antiga é recusada");
    site = pub.update_catalog(site.id, site.revision, {}, {});
    auto retired = comics.retire(book.id, book.revision, true);
    const auto rejected = rejects(
        [&] { pub.update_catalog(site.id, site.revision, {e.id}, {book.id}); });
    book = comics.retire(retired.id, retired.revision, false);
    site = pub.update_catalog(site.id, site.revision, {e.id}, {book.id});
    check(rejected && pub.site(site.id).comics.front() == book.id,
          "Retirar e restaurar comic preserva identidade e exige seleção "
          "explícita");
    auto prepared = pub.prepare_catalog(site.id, site.revision);
    source.save();
    source.close();
    source.open(root / "Biblioteca.inde");
    check(pub.site(site.id).comics == std::vector<std::string>{book.id} &&
              pub.is_current(prepared),
          "Reabrir Projeto conserva catálogo misto e revisão");
    save(root / "reaberto.json",
         persistence::json::parse(
             pub.prepare_catalog(site.id, site.revision).payload));
    const auto previous = source.current()->manifest().project_id;
    source.save_as(root / "Copia.inde");
    pub.adopt_project_copy(previous);
    comics.adopt_project_copy(previous);
    check(pub.site(site.id).comics == std::vector<std::string>{book.id} &&
              comics.book(book.id).work_id == w.id && !pub.is_current(prepared),
          "Salvar como conserva os vínculos e invalida preparação da origem");
    source.close();
    source.open(root / "Biblioteca.inde");
    site = pub.site(site.id);
    auto remote = site;
    remote.destination = "github";
    remote.repository = "Autoria/Literature";
    remote.origin = "https://biblioteca.example";
    remote.base_path = "/biblioteca";
    check(rejects([&] { pub.update_site(remote, site.revision); }) &&
              pages_base_path(remote).empty(),
          "Domínio próprio do Pages recusa prefixo de pasta inexistente");
    remote.origin = "https://autoria.github.io";
    remote.base_path = "/literature";
    const auto wrong_case =
        rejects([&] { pub.update_site(remote, site.revision); });
    remote.base_path = "/Literature";
    remote = pub.update_site(remote, site.revision);
    check(wrong_case && pages_base_path(remote) == "/Literature",
          "Pages padrão preserva maiúsculas do repositório e recusa caminho "
          "diferente");
    remote.destination = "local";
    remote.origin.clear();
    site = pub.update_site(remote, remote.revision);
    site = pub.update_catalog(site.id, site.revision, {}, {book.id});
    save(root / "somente-comic.json",
         persistence::json::parse(
             pub.prepare_catalog(site.id, site.revision).payload));
    auto work2 =
        source.start_work("Outra margem", w.intellectual_property_id, "");
    work2.synopsis = "História em quadros independente.";
    source.update_work(work2);
    auto second = comic::example(work2.id);
    second.slug = "outra-margem";
    second = comics.save(second, 0);
    source.save();
    site = pub.update_catalog(site.id, site.revision, {e.id},
                              {book.id, second.id});
    save(root / "separadas.json",
         persistence::json::parse(
             pub.prepare_catalog(site.id, site.revision).payload));
    check(pub.site(site.id).catalog.size() == 1 &&
              pub.site(site.id).comics.size() == 2,
          "Catálogo reúne Obra mista e Obra apenas comic sem Documento "
          "obrigatório");
    site = pub.update_catalog(site.id, site.revision, {}, {});
    save(root / "vazio.json",
         persistence::json::parse(
             pub.prepare_catalog(site.id, site.revision).payload));
    site = pub.update_catalog(site.id, site.revision, {e.id}, {book.id});
    save(root / "misto.json",
         persistence::json::parse(
             pub.prepare_catalog(site.id, site.revision).payload));
    save(root / "ids.json",
         O{{"site", site.id},
           {"work", w.id},
           {"edition", e.id},
           {"comic", book.id},
           {"other_work", work2.id},
           {"document", doc.id},
           {"project", (root / "Biblioteca.inde").string()}});
    std::cout
        << checks.size()
        << " testes nativos passaram; exemplos curtos e mistos preparados\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
