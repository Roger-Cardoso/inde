#include "inde/persistence/json.hpp"
#include "text_prediction.hpp"
#include <chrono>
#include <fstream>
#include <glibmm/ustring.h>
#include <iostream>
namespace {
std::string fold(const std::string &s) {
  return Glib::ustring(s).normalize().casefold();
}
} // namespace
int main(int argc, char **argv) try {
  if (argc < 3)
    throw std::runtime_error(
        "Usage: prediction_probe MODEL EVALUATION.tsv [--samples]");
  auto engine = std::string(argv[1]) == "@system"
                    ? inde::prediction::system_engine()
                    : std::make_shared<inde::prediction::Engine>(
                          argv[1], "/usr/share/hunspell/pt_BR.dic",
                          std::filesystem::path{});
  inde::prediction::Options options;
  options.learning = false;
  options.spelling = false;
  std::ifstream input(argv[2]);
  if (!input)
    throw std::runtime_error("Evaluation input unavailable");
  using V = inde::persistence::json::Value;
  std::string line;
  std::int64_t count = 0, top1 = 0, top3 = 0, top6 = 0, phrase_count = 0,
               phrases = 0;
  V::Array samples;
  const auto start = std::chrono::steady_clock::now();
  while (std::getline(input, line)) {
    const auto a = line.find('\t'), b = line.find('\t', a + 1);
    if (a == std::string::npos)
      continue;
    const auto context = line.substr(0, a),
               expected = fold(line.substr(a + 1, b - a - 1));
    const auto phrase =
        b == std::string::npos ? std::string{} : fold(line.substr(b + 1));
    const auto values =
        engine->predict(inde::prediction::query(context), options);
    ++count;
    if (!phrase.empty())
      ++phrase_count;
    bool hit = false, phrase_hit = false;
    V::Array output;
    for (std::size_t i = 0; i < values.size(); ++i) {
      const auto text = fold(values[i].text);
      if (!hit && text.substr(0, text.find(' ')) == expected) {
        if (i == 0)
          ++top1;
        if (i < 3)
          ++top3;
        ++top6;
        hit = true;
      }
      if (!phrase.empty() &&
          values[i].kind == inde::prediction::Kind::Expression &&
          (text == phrase || text.starts_with(phrase + " ")))
        phrase_hit = true;
      if (argc > 3)
        output.emplace_back(values[i].text);
    }
    if (phrase_hit)
      ++phrases;
    if (argc > 3)
      samples.emplace_back(V::Object{{"context", context},
                                     {"expected", expected},
                                     {"suggestions", std::move(output)}});
  }
  const auto ms = std::chrono::duration<double, std::milli>(
                      std::chrono::steady_clock::now() - start)
                      .count();
  V::Object result{{"cases", count},
                   {"top1", top1},
                   {"top3", top3},
                   {"top6", top6},
                   {"phrase_cases", phrase_count},
                   {"phrase_hits", phrases},
                   {"elapsed_ms", ms},
                   {"samples", std::move(samples)}};
  std::cout << inde::persistence::json::serialize(result) << '\n';
} catch (const std::exception &e) {
  std::cerr << e.what() << '\n';
  return 1;
}
