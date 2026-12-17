#include "text_prediction.hpp"
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
using namespace inde::prediction;
void need(bool ok, const char *why) {
  if (!ok)
    throw std::runtime_error(why);
}
bool has(const std::vector<Suggestion> &v, const std::string &s) {
  for (auto &x : v)
    if (x.text == s)
      return true;
  return false;
}
int main(int argc, char **) try {
  auto root = std::filesystem::temp_directory_path() /
              ("inde-prediction-" + std::to_string(getpid()));
  std::filesystem::create_directories(root);
  struct Cleanup {
    std::filesystem::path p;
    ~Cleanup() { std::filesystem::remove_all(p); }
  } cleanup{root};
  {
    std::ofstream f(root / "model");
    f << "\\1-grams:\n100 espada\n20 esperança\n10 espaço\n50 porta\n20 "
         "casa\n10 aberta\n\\2-grams:\n100 a porta\n90 porta aberta\n40 sua "
         "espada\n\\end\\\n";
  }
  Engine engine(root / "model", {}, root / "learn.sqlite3");
  Options o;
  auto q = query("Ele ergueu sua es");
  need(q.prefix == "es" && q.replace_chars == 2 && q.context.back() == "sua",
       "UTF-8 query context");
  need(has(engine.predict(q, o), "espada"), "Prefix completion");
  need(has(engine.predict(query("Ele abriu a "), o), "porta"), "Next word");
  need(has(engine.predict(query("Ele abriu a "), o), "porta aberta"),
       "Expression");
  need(has(engine.predict(query("Ele pensou "), o), "espada"),
       "Unigram backoff when a context has no bigram");
  o.next_word = false;
  need(has(engine.predict(query("Ele abriu a "), o), "porta aberta") &&
           !has(engine.predict(query("Ele abriu a "), o), "porta"),
       "Expression independent from next word");
  o.next_word = true;
  o.expression = false;
  need(!has(engine.predict(query("Ele abriu a "), o), "porta aberta"),
       "Expression toggle");
  o.enabled = false;
  need(engine.predict(q, o).empty(), "Master toggle");
  o.enabled = true;
  o.completion = false;
  o.spelling = false;
  need(engine.predict(q, o).empty(), "Independent completion toggle");
  o.completion = true;
  need(query("ação esp").replace_chars == 3 &&
           query("ação esp").context.back() == "ação",
       "Accented offsets");
  need(query("@personagem").prefix.empty() &&
           query("@personagem").context.empty(),
       "Inline commands excluded");
  need(query("Antes. ").context.empty(), "Sentence boundary");
  need(query(std::string(81, 'a')).prefix.empty(), "Bounded prefix");
  need(has(engine.predict(query("Ele ergueu sua ES"), o), "ESPADA"),
       "Uppercase preserved");
  need(has(engine.predict(query("Esp"), o), "Espada"),
       "Initial capitalization");
  auto learned = query("Ele abriu a ");
  learned.project_id = "test-project";
  engine.accept(learned, {"janela", Kind::NextWord, 0});
  need(has(engine.predict(learned, o), "janela"),
       "Accepted custom word learned");
  {
    Engine reopened(root / "model", {}, root / "learn.sqlite3");
    need(has(reopened.predict(learned, o), "janela"), "Learning persists");
  }
  need(engine.predict(query("@personagem"), o).empty(),
       "Learned choices do not leak into inline commands");
  o.learning = false;
  need(!has(engine.predict(learned, o), "janela"), "Disable learning use");
  o.learning = true;
  engine.clear_learning();
  need(!has(engine.predict(learned, o), "janela"), "Clear learning");
  {
    std::ofstream f(root / "dictionary");
    f << "3\nárvore/A\nárvores/B\nárduo\n";
  }
  Engine fallback(root / "absent", root / "dictionary", {});
  need(has(fallback.predict(query("árv"), o), "Árvore"),
       "Hunspell literal fallback and Unicode completion");
  need(query("aça").replace_chars == 4,
       "Decomposed Unicode replacement length");
  Engine missing(root / "missing", root / "missing", {});
  need(missing.predict(query("es"), o).empty(), "Missing resources graceful");
  {
    std::ofstream f(root / "context.lm");
    f << "\\1-grams:\n1000 banco\n100 cinema\n100 em\n100 quando\n100 casa\n"
         "\\2-grams:\n100 o banco\n20 o cinema\n100 vez em\n80 em casa\n"
         "\\3-grams:\n100 de vez em\n100 vez em quando\n100 em quando </s>\n"
         "\\4-grams:\n100 moedas para o banco\n100 passagens para o cinema\n"
         "\\5-grams:\n100 guardou moedas para o banco\n100 comprou passagens "
         "para o cinema\n\\end\\\n";
  }
  Engine contextual(root / "context.lm", {}, root / "context.sqlite3");
  Options context_options;
  context_options.spelling = false;
  const auto cinema = contextual.predict(query("ela comprou passagens para o "),
                                         context_options);
  const auto bank =
      contextual.predict(query("ela guardou moedas para o "), context_options);
  need(!cinema.empty() && cinema.front().text == "cinema" && !bank.empty() &&
           bank.front().text == "banco",
       "Five-gram context disambiguates the same final two words");
  context_options.contextual = false;
  const auto simple = contextual.predict(query("ela comprou passagens para o "),
                                         context_options);
  need(!simple.empty() && simple.front().text == "banco",
       "Context toggle actually changes model ranking");
  context_options.contextual = true;
  const auto expression = contextual.predict(query("de vez "), context_options);
  need(has(expression, "em quando") && !has(expression, "em casa"),
       "Expression follows the full phrase instead of a disconnected bigram");
  need(!has(expression, "em quando casa"),
       "End marker stops unsupported expression extension");
  contextual.accept(query("a árvore azul "), {"galáxia", Kind::NextWord, 0});
  need(contextual.predict(query("de vez "), context_options).front().text ==
           "em",
       "One global accepted word does not overtake a supported context");
  need(query("antes; de vez ").context ==
           std::vector<std::string>({"de", "vez"}),
       "Clause punctuation bounds context");
  need(query("guarda-chu").prefix == "guarda-chu" &&
           query("guarda-chu").replace_chars == 10,
       "Hyphenated word is replaced as a whole");
  need(query("d’água").prefix == "d’água",
       "Portuguese apostrophe remains part of a token");
  need(query("um dois três quatro cinco ").context ==
           std::vector<std::string>({"dois", "três", "quatro", "cinco"}),
       "Query retains at most four context tokens");
  if (argc > 1) {
    Engine local("/usr/share/onboard/models/pt_BR.lm",
                 "/usr/share/hunspell/pt_BR.dic", root / "system.sqlite3");
    const auto start = std::chrono::steady_clock::now();
    auto suggestions =
        local.predict(query("O cavaleiro ergueu sua es"), Options{});
    const auto loaded = std::chrono::steady_clock::now();
    for (int i = 0; i < 100; ++i)
      local.predict(query("O cavaleiro ergueu sua es"), Options{});
    const auto finish = std::chrono::steady_clock::now();
    std::cout
        << local.status() << "\nfirst_query_ms="
        << std::chrono::duration<double, std::milli>(loaded - start).count()
        << " mean_warm_query_ms="
        << std::chrono::duration<double, std::milli>(finish - loaded).count() /
               100
        << '\n';
    for (const auto &v : suggestions)
      std::cout << v.text << " [" << label(v.kind) << "]\n";
  }
  std::cout << "Prediction engine checks passed\n";
  return 0;
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
