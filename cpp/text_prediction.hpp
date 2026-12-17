#pragma once
#include "text_prediction_vocabulary.hpp"
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
namespace inde::prediction {
struct Options {
  bool enabled = true, completion = true, spelling = true, next_word = true,
       expression = true, contextual = true, learning = true, personal = true,
       entities = true, temporal = true;
};
enum class Kind { Completion, Spelling, NextWord, Expression };
struct Suggestion {
  std::string text;
  Kind kind;
  double score{};
  Origin origin{Origin::General};
  std::string detail{};
  std::size_t replace_chars{};
};
struct Query {
  std::string prefix;
  std::string before{}, project_id{};
  std::vector<std::string> context;
  std::size_t replace_chars{};
  bool sentence_start{};
};
// Input is a bounded UTF-8 window before the caret; offsets count characters.
Query query(const std::string &before);
const char *label(Kind);
class Engine {
public:
  Engine(std::filesystem::path model, std::filesystem::path dictionary,
         std::filesystem::path learning);
  ~Engine();
  std::vector<Suggestion>
  predict(const Query &, const Options &,
          std::shared_ptr<const VocabularySnapshot> vocabulary = {});
  void accept(const Query &, const Suggestion &);
  void clear_learning();
  std::string status();

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
std::shared_ptr<Engine> system_engine();
} // namespace inde::prediction
