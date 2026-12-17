#include "comments_client.hpp"
#include <fstream>
#include <iostream>
#include <sys/stat.h>
using namespace inde;
namespace json = persistence::json;
void check(bool b, const char *m) {
  if (!b)
    throw std::runtime_error(m);
}
template <class F> void refuses(F f) {
  bool failed = false;
  try {
    f();
  } catch (const std::exception &) {
    failed = true;
  }
  check(failed, "Operação inválida foi aceita");
}
int main(int argc, char **argv) {
  try {
    check(argc == 2, "Informe a fixture local");
    std::ifstream input(argv[1]);
    const std::string raw((std::istreambuf_iterator<char>(input)), {});
    const auto config = json::parse(raw);
    const auto root = std::filesystem::path(argv[1]).parent_path();
    const auto api = config.at("api_url").as_string(),
               site = config.at("site_origin").as_string();
    comments::Client c(api, site, config.at("credential").as_string());
    c.health();
    auto page = c.page("all");
    check(page.at("items").as_array().size() == 2, "Fixture sem comentários");
    auto item = page.at("items").as_array().front();
    c.decide(item, "approved");
    refuses([&] { c.decide(item, "hidden"); });
    refuses([&] { c.erase(item); });
    page = c.page("approved");
    check(page.at("items").as_array().size() == 1,
          "Aprovação não chegou ao serviço");
    item = page.at("items").as_array().front();
    c.spoiler(item, true);
    item = c.page("approved").at("items").as_array().front();
    check(item.at("spoiler").as_integer() == 1, "Spoiler perdido");
    c.decide(item, "hidden");
    item = c.page("hidden").at("items").as_array().front();
    c.decide(item, "pending");
    check(c.page("pending").at("items").as_array().size() == 2,
          "Retorno a pendente falhou");
    check(c.page("all", 0, "chave").at("items").as_array().size() == 1,
          "Busca falhou");
    check(c.page("all", 0, "", config.at("thread").as_string())
                  .at("items")
                  .as_array()
                  .size() == 2,
          "Filtro de discussão falhou");
    c.export_private(root / "comentarios-privados.json");
    struct stat st {};
    check(stat((root / "comentarios-privados.json").c_str(), &st) == 0 &&
              (st.st_mode & 077) == 0,
          "Exportação sem permissão restrita");
    std::ifstream exported(root / "comentarios-privados.json");
    std::string bytes((std::istreambuf_iterator<char>(exported)), {});
    check(bytes.find("admin_token") == std::string::npos &&
              json::parse(bytes).at("comentarios").as_array().size() == 2,
          "Exportação perdeu itens ou contém credencial");
    refuses([&] {
      comments::Client wrong("https://other.invalid", site,
                             config.at("credential").as_string());
    });
    refuses([&] {
      comments::Client wrong("http://other.invalid", site,
                             config.at("credential").as_string());
    });
    item = c.page("all").at("items").as_array().front();
    c.erase(item);
    check(c.page("all").at("items").as_array().size() == 1,
          "Exclusão não chegou ao serviço");
    std::cout << "PASS cliente nativo: saúde, credencial por origem, "
                 "aprovação, revisão concorrente, spoiler, ocultação, "
                 "pendente, busca, discussão, exportação privada e exclusão\n";
    return 0;
  } catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
  }
}
