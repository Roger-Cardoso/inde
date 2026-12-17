#include "text_prediction.hpp"
#include "inde/persistence/enchant_spelling_provider.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <glib.h>
#include <glibmm/ustring.h>
#include <map>
#include <mutex>
#include <optional>
#include <sqlite3.h>
#include <sstream>
#include <stdexcept>
#include <sys/stat.h>
#include <unordered_map>
namespace inde::prediction {
namespace {
bool letter(gunichar c) { return g_unichar_isalpha(c) || g_unichar_ismark(c); }
std::string fold(const std::string &s) {
  return Glib::ustring(s).normalize().casefold().raw();
}
bool connector(gunichar c) { return c == '-' || c == '\'' || c == 0x2019; }
bool word_char(const Glib::ustring &s, std::size_t i) {
  return letter(s[i]) || (connector(s[i]) && i && i + 1 < s.size() &&
                          letter(s[i - 1]) && letter(s[i + 1]));
}
std::vector<std::string> words(const std::string &s) {
  std::vector<std::string> out;
  Glib::ustring token;
  const Glib::ustring text(s);
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (word_char(text, i))
      token += text[i];
    else if (!token.empty()) {
      out.push_back(fold(token.raw()));
      token.clear();
    }
  }
  if (!token.empty())
    out.push_back(fold(token.raw()));
  return out;
}
std::string key(const std::vector<std::string> &v, std::size_t count) {
  std::string s;
  for (std::size_t i = v.size() - count; i < v.size(); ++i) {
    if (!s.empty())
      s += ' ';
    s += v[i];
  }
  return s;
}
std::string casing(std::string text, const Query &q) {
  Glib::ustring p(q.prefix), t(text);
  if (!p.empty() && p == p.uppercase())
    return t.uppercase();
  if (q.sentence_start || (!p.empty() && g_unichar_isupper(p[0]))) {
    if (!t.empty())
      return Glib::ustring(1, g_unichar_toupper(t[0])).raw() +
             t.substr(1).raw();
  }
  return text;
}
} // namespace
Query query(const std::string &before) {
  Query q;
  q.before = before;
  const Glib::ustring text(before);
  std::size_t a = text.size();
  while (a && word_char(text, a - 1))
    --a;
  q.prefix = text.substr(a).raw();
  q.replace_chars = text.size() - a;
  // Ignore inline commands, addresses, numbers and overlong partial tokens.
  if (q.replace_chars > 80 ||
      (a && !g_unichar_isspace(text[a - 1]) &&
       std::string(".,;:!?()[]{}\"“”'—–")
               .find(Glib::ustring(1, text[a - 1]).raw()) == std::string::npos))
    return {};
  std::size_t boundary = a;
  while (boundary && std::string(".!?;:\n").find(static_cast<char>(
                         text[boundary - 1] < 128 ? text[boundary - 1] : 0)) ==
                         std::string::npos)
    --boundary;
  q.context = words(text.substr(boundary, a - boundary).raw());
  if (q.context.size() > 4)
    q.context.erase(q.context.begin(), q.context.end() - 4);
  q.sentence_start = q.context.empty();
  return q;
}
const char *label(Kind k) {
  switch (k) {
  case Kind::Completion:
    return "Completar";
  case Kind::Spelling:
    return "Correção";
  case Kind::NextWord:
    return "Próxima palavra";
  case Kind::Expression:
    return "Expressão";
  }
  return "";
}
struct Engine::Impl {
  std::mutex mutex;
  bool loaded{};
  std::filesystem::path model, dictionary, learning;
  std::vector<std::pair<std::string, double>> vocabulary, frequent;
  struct Row {
    std::vector<std::pair<std::string, double>> items;
    double total{};
  };
  struct Candidate {
    std::string text;
    double probability{}, support{};
    std::size_t order{};
  };
  std::unordered_map<std::string, Row> transitions;
  double unigram_total{};
  int maximum_order{};
  persistence::EnchantSpellingProvider spelling;
  sqlite3 *db{};
  std::string description;
  void load() {
    if (loaded)
      return;
    loaded = true;
    std::map<std::string, double> vocab;
    std::ifstream input(model);
    std::string line;
    int order = 0;
    std::size_t lines = 0;
    while (std::getline(input, line) && ++lines <= 300000) {
      if (line.size() == 9 && line[0] == '\\' && line.substr(2) == "-grams:") {
        order = line[1] - '0';
        if (order < 1 || order > 5)
          order = 0;
        continue;
      }
      if (!line.empty() && line[0] == '\\') {
        order = 0;
        continue;
      }
      if (!order || line.size() > 512 ||
          !g_utf8_validate(line.c_str(), -1, nullptr))
        continue;
      std::istringstream row(line);
      double count{};
      if (!(row >> count) || count <= 0 || count > 1e12 ||
          !std::isfinite(count))
        continue;
      std::vector<std::string> tokens;
      std::string token;
      bool valid = true;
      while (row >> token) {
        if (token != "</s>" &&
            (words(token).size() != 1 || words(token)[0] != fold(token))) {
          valid = false;
          break;
        }
        tokens.push_back(fold(token));
      }
      if (!valid || tokens.size() != static_cast<std::size_t>(order))
        continue;
      maximum_order = std::max(maximum_order, order);
      const auto last = tokens.back();
      tokens.pop_back();
      if (order == 1)
        vocab[last] += count;
      else {
        auto &target = transitions[key(tokens, tokens.size())];
        target.items.emplace_back(last, count);
        target.total += count;
      }
    }
    for (const auto &[word, count] : vocab) {
      (void)word;
      unigram_total += count;
    }
    description = vocab.empty() ? "Vocabulário Hunspell local"
                                : "Modelo de frequências Onboard pt_BR local";
    if (maximum_order > 2)
      description = "Modelo contextual português — até cinco palavras";
    if (vocab.empty()) {
      std::ifstream dict(dictionary);
      std::getline(dict, line);
      lines = 0;
      while (std::getline(dict, line) && ++lines <= 500000) {
        if (line.size() > 256 || !g_utf8_validate(line.c_str(), -1, nullptr))
          continue;
        line = line.substr(0, line.find_first_of("/\t "));
        const auto v = words(line);
        if (v.size() == 1 && v[0] == fold(line))
          vocab[v[0]] = 1;
      }
    }
    if (unigram_total == 0)
      for (const auto &[w, n] : vocab) {
        (void)w;
        unigram_total += n;
      }
    vocabulary.assign(vocab.begin(), vocab.end());
    frequent.resize(std::min<std::size_t>(32, vocabulary.size()));
    std::partial_sort_copy(
        vocabulary.begin(), vocabulary.end(), frequent.begin(), frequent.end(),
        [](const auto &a, const auto &b) {
          return a.second == b.second ? a.first < b.first : a.second > b.second;
        });
    if (vocabulary.empty())
      description =
          "Sem vocabulário local; instale onboard-data ou hunspell-pt-br";
    if (!learning.empty()) {
      std::error_code ec;
      std::filesystem::create_directories(learning.parent_path(), ec);
      if (!ec && sqlite3_open_v2(learning.c_str(), &db,
                                 SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
                                 nullptr) == SQLITE_OK) {
        chmod(learning.c_str(), 0600);
        sqlite3_busy_timeout(db, 100);
        if (sqlite3_exec(
                db,
                "CREATE TABLE IF NOT EXISTS choices_scoped(scope TEXT NOT "
                "NULL,context TEXT NOT NULL,word TEXT NOT NULL,n INTEGER NOT "
                "NULL,PRIMARY KEY(scope,context,word)) WITHOUT ROWID",
                nullptr, nullptr, nullptr) != SQLITE_OK) {
          sqlite3_close(db);
          db = nullptr;
        }
      } else if (db) {
        sqlite3_close(db);
        db = nullptr;
      }
    }
  }
  std::vector<std::pair<std::string, double>>
  learned(const std::string &scope, const std::string &context,
          const std::string &prefix = {}) {
    std::vector<std::pair<std::string, double>> out;
    if (!db || scope.empty())
      return out;
    sqlite3_stmt *s{};
    if (sqlite3_prepare_v2(db,
                           "SELECT word,n FROM choices_scoped WHERE scope=? "
                           "AND context=? AND word>=? AND word<? "
                           "ORDER BY n DESC,word LIMIT 128",
                           -1, &s, nullptr) == SQLITE_OK) {
      sqlite3_bind_text(s, 1, scope.c_str(), -1, SQLITE_TRANSIENT);
      sqlite3_bind_text(s, 2, context.c_str(), -1, SQLITE_TRANSIENT);
      const auto upper = prefix + "\xF4\x8F\xBF\xBF";
      sqlite3_bind_text(s, 3, prefix.c_str(), -1, SQLITE_TRANSIENT);
      sqlite3_bind_text(s, 4, upper.c_str(), -1, SQLITE_TRANSIENT);
      while (sqlite3_step(s) == SQLITE_ROW)
        out.emplace_back(
            reinterpret_cast<const char *>(sqlite3_column_text(s, 0)),
            sqlite3_column_double(s, 1));
    }
    sqlite3_finalize(s);
    return out;
  }
  double unigram(const std::string &word) const {
    const auto at = std::lower_bound(
        vocabulary.begin(), vocabulary.end(), word,
        [](const auto &v, const auto &w) { return v.first < w; });
    const double count =
        at != vocabulary.end() && at->first == word ? at->second : 0.1;
    return count / std::max(1.0, unigram_total);
  }
  std::vector<Candidate> distribution(const std::vector<std::string> &context,
                                      const std::string &prefix,
                                      const Options &options,
                                      const std::string &scope) {
    const auto length =
        std::min<std::size_t>(options.contextual ? 4 : 1, context.size());
    std::vector<const Row *> rows(length + 1);
    std::vector<Row> personal(length + 1);
    std::map<std::string, Candidate> candidates;
    const auto add = [&](const std::string &w) {
      if (w.starts_with(prefix))
        candidates.try_emplace(w, Candidate{w, 0, 0, 0});
    };
    for (const auto &[w, n] : frequent) {
      (void)n;
      add(w);
    }
    if (!prefix.empty()) {
      auto at = std::lower_bound(
          vocabulary.begin(), vocabulary.end(), prefix,
          [](const auto &v, const auto &w) { return v.first < w; });
      std::vector<std::pair<std::string, double>> matches;
      for (; at != vocabulary.end() && at->first.starts_with(prefix); ++at)
        matches.push_back(*at);
      const auto limit = std::min<std::size_t>(256, matches.size());
      std::partial_sort(
          matches.begin(), matches.begin() + static_cast<std::ptrdiff_t>(limit),
          matches.end(),
          [](const auto &a, const auto &b) { return a.second > b.second; });
      for (std::size_t i = 0; i < limit; ++i)
        add(matches[i].first);
    }
    for (std::size_t n = 0; n <= length; ++n) {
      const auto k = key(context, n);
      if (n)
        if (auto it = transitions.find(k); it != transitions.end()) {
          rows[n] = &it->second;
          for (const auto &[w, c] : it->second.items) {
            (void)c;
            add(w);
          }
        }
      if (options.learning) {
        personal[n].items = learned(scope, k, prefix);
        for (const auto &[w, c] : personal[n].items) {
          personal[n].total += c;
          add(w);
        }
      }
    }
    for (auto &[w, candidate] : candidates) {
      double probability = unigram(w);
      for (std::size_t n = 0; n <= length; ++n) {
        const auto combine = [&](const Row &row, bool learned) {
          if (row.total == 0)
            return;
          double count = 0;
          for (const auto &[term, c] : row.items)
            if (term == w) {
              count += c;
            }
          double weight =
              learned ? std::min(0.65, row.total / (row.total + 20.0))
                      : row.total /
                            (row.total +
                             2.0 * static_cast<double>(row.items.size()) + 8.0);
          if (!n)
            weight *=
                0.15; // one global preference must not dominate every sentence
          probability = (1 - weight) * probability + weight * count / row.total;
          if (count > 0 && n >= candidate.order) {
            candidate.order = n;
            candidate.support = count;
          }
        };
        if (rows[n])
          combine(*rows[n], false);
        if (options.learning)
          combine(personal[n], true);
      }
      candidate.probability = probability;
    }
    std::vector<Candidate> out;
    for (auto &[w, c] : candidates) {
      (void)w;
      out.push_back(c);
    }
    std::sort(out.begin(), out.end(), [](const auto &a, const auto &b) {
      return a.probability == b.probability ? a.text < b.text
                                            : a.probability > b.probability;
    });
    if (out.size() > 32)
      out.resize(32);
    return out;
  }
  ~Impl() {
    if (db)
      sqlite3_close(db);
  }
};
Engine::Engine(std::filesystem::path model, std::filesystem::path dictionary,
               std::filesystem::path learning)
    : impl_(std::make_unique<Impl>()) {
  impl_->model = std::move(model);
  impl_->dictionary = std::move(dictionary);
  impl_->learning = std::move(learning);
}
Engine::~Engine() = default;
std::vector<Suggestion>
Engine::predict(const Query &q, const Options &o,
                std::shared_ptr<const VocabularySnapshot> vocabulary) {
  std::lock_guard lock(impl_->mutex);
  if (!o.enabled || (q.prefix.empty() && q.context.empty()) ||
      (!o.completion && !o.spelling && !o.next_word && !o.expression))
    return {};
  impl_->load();
  const auto prefix = fold(q.prefix);
  const bool partial = !prefix.empty();
  const auto ranked = impl_->distribution(q.context, prefix, o, q.project_id);
  std::map<std::string, Suggestion> result;
  const auto put = [&](const std::string &w, Kind kind, double score) {
    if (w == "</s>" || w.empty() || w == prefix)
      return;
    const auto found = result.find(w);
    if (found == result.end() || found->second.score < score)
      result[w] = {w, kind, score};
  };
  if ((partial && o.completion) || (!partial && o.next_word))
    for (const auto &c : ranked)
      if (!partial || q.replace_chars >= 2)
        put(c.text, partial ? Kind::Completion : Kind::NextWord,
            std::log(std::max(1e-12, c.probability)));
  const auto source_enabled = [&](Origin origin) {
    return origin == Origin::Personal   ? o.personal
           : origin == Origin::Temporal ? o.temporal
                                        : o.entities;
  };
  std::vector<std::pair<std::string, std::size_t>> suffixes;
  const Glib::ustring before(q.before.empty() ? q.prefix : q.before);
  if (vocabulary && vocabulary->project_id == q.project_id && partial) {
    for (std::size_t start = before.size() > 256 ? before.size() - 256 : 0;
         start < before.size(); ++start) {
      if (start && !g_unichar_isspace(before[start - 1]) &&
          std::string(".,;:!?()[]{}\"“”'—–")
                  .find(Glib::ustring(1, before[start - 1]).raw()) ==
              std::string::npos)
        continue;
      const auto suffix = before.substr(start);
      if (suffix.size() >= 2)
        suffixes.emplace_back(fold(suffix.raw()), suffix.size());
    }
  }
  const auto lower = [&](const std::string &word) {
    return std::lower_bound(vocabulary->entries.begin(),
                            vocabulary->entries.end(), word,
                            [](const auto &entry, const auto &key) {
                              return entry.normalized < key;
                            });
  };
  bool known_word = false;
  if (vocabulary && vocabulary->project_id == q.project_id)
    for (const auto &[suffix, count] : suffixes) {
      (void)count;
      for (auto it = lower(suffix);
           it != vocabulary->entries.end() && it->normalized == suffix; ++it)
        if (source_enabled(it->origin))
          known_word = true;
    }
  if (partial && q.replace_chars >= 3 && o.spelling && !known_word &&
      impl_->spelling.available() && !impl_->spelling.check(q.prefix)) {
    double rank = 0;
    for (const auto &w : impl_->spelling.suggest(q.prefix, 3))
      put(fold(w), Kind::Spelling, std::log(0.03) - 0.2 * rank++);
  }
  if (o.expression && !q.context.empty() && (!partial || o.completion)) {
    struct Beam {
      std::vector<std::string> context;
      std::string text;
      double log_tail{};
      int depth{};
    };
    std::size_t starters = 0;
    for (const auto &first : ranked) {
      if (first.text == "</s>" || first.text == prefix)
        continue;
      if (++starters > 4)
        break;
      auto initial = q.context;
      initial.push_back(first.text);
      std::vector<Beam> beam{{initial, first.text, 0, 0}};
      std::optional<Beam> best;
      for (int depth = 1; depth <= 2; ++depth) {
        std::vector<Beam> next;
        for (const auto &path : beam) {
          const auto continuations =
              impl_->distribution(path.context, {}, o, q.project_id);
          double stop = 0;
          for (const auto &c : continuations)
            if (c.text == "</s>")
              stop = c.probability;
          int branches = 0;
          for (const auto &c : continuations) {
            if (c.text == "</s>" || c.order == 0 || c.support < 3 ||
                c.probability < 0.12 || c.probability < stop ||
                c.probability < 2 * impl_->unigram(c.text))
              continue;
            if (depth == 2 && (c.order < 2 || c.probability < 0.25))
              continue;
            if (++branches > 3)
              break;
            auto extended = path;
            extended.context.push_back(c.text);
            extended.text += " " + c.text;
            extended.log_tail += std::log(c.probability);
            extended.depth = depth;
            next.push_back(extended);
            const auto quality = [](const Beam &b) {
              return b.log_tail / static_cast<double>(b.depth) + 0.1 * b.depth;
            };
            if (!best || quality(extended) > quality(*best))
              best = extended;
          }
        }
        std::sort(next.begin(), next.end(), [](const auto &a, const auto &b) {
          return a.log_tail > b.log_tail;
        });
        if (next.size() > 6)
          next.resize(6);
        beam = std::move(next);
        if (beam.empty())
          break;
      }
      if (best)
        put(best->text, Kind::Expression,
            std::log(std::max(1e-12, first.probability)) - 0.25 +
                0.15 * best->log_tail / static_cast<double>(best->depth));
    }
  }
  std::vector<Suggestion> out;
  for (auto &[w, c] : result) {
    (void)w;
    out.push_back(c);
  }
  std::sort(out.begin(), out.end(), [](const auto &a, const auto &b) {
    return a.score == b.score ? a.text < b.text : a.score > b.score;
  });
  if (vocabulary && vocabulary->project_id == q.project_id && partial &&
      o.completion) {
    std::map<std::string, Suggestion> extra;
    for (const auto &[suffix, count] : suffixes) {
      std::size_t scanned = 0;
      for (auto it = lower(suffix);
           it != vocabulary->entries.end() &&
           it->normalized.starts_with(suffix) && scanned++ < 256;
           ++it) {
        if (!source_enabled(it->origin) || it->normalized == suffix)
          continue;
        Suggestion value{it->display,
                         Kind::Completion,
                         2.0 + static_cast<double>(count) / 1000.0,
                         it->origin,
                         it->detail,
                         count};
        const auto typed = before.substr(before.size() - count);
        if (typed == typed.uppercase())
          value.text = Glib::ustring(value.text).uppercase();
        auto old = extra.find(it->normalized);
        if (old == extra.end() || old->second.replace_chars < count)
          extra[it->normalized] = std::move(value);
      }
    }
    for (auto &[key, item] : extra) {
      (void)key;
      std::erase_if(out, [&](const auto &old) {
        return fold(old.text) == fold(item.text);
      });
      out.push_back(std::move(item));
    }
    std::sort(out.begin(), out.end(), [](const auto &a, const auto &b) {
      return a.score == b.score ? a.text < b.text : a.score > b.score;
    });
  }
  if (out.size() > 6)
    out.resize(6);
  for (auto &s : out)
    if (s.origin == Origin::General)
      s.text = casing(s.text, q);
  return out;
}
void Engine::accept(const Query &q, const Suggestion &s) {
  std::lock_guard lock(impl_->mutex);
  if (s.origin != Origin::General || q.project_id.empty())
    return;
  impl_->load();
  if (!impl_->db)
    return;
  if (sqlite3_exec(impl_->db, "BEGIN IMMEDIATE", nullptr, nullptr, nullptr) !=
      SQLITE_OK)
    return;
  bool success = true;
  auto context = q.context;
  for (const auto &word : words(s.text)) {
    for (std::size_t n = 0; n <= std::min<std::size_t>(4, context.size());
         ++n) {
      sqlite3_stmt *stmt{};
      if (sqlite3_prepare_v2(impl_->db,
                             "INSERT INTO choices_scoped VALUES(?,?,?,1) ON "
                             "CONFLICT(scope,context,word) DO "
                             "UPDATE SET n=min(n+1,1000000)",
                             -1, &stmt, nullptr) == SQLITE_OK) {
        const auto k = key(context, n);
        sqlite3_bind_text(stmt, 1, q.project_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, k.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, word.c_str(), -1, SQLITE_TRANSIENT);
        success = (sqlite3_step(stmt) == SQLITE_DONE) && success;
      } else
        success = false;
      sqlite3_finalize(stmt);
    }
    context.push_back(word);
  }
  sqlite3_stmt *trim{};
  if (sqlite3_prepare_v2(
          impl_->db,
          "DELETE FROM choices_scoped WHERE scope=? AND (context,word) IN "
          "(SELECT context,word FROM choices_scoped WHERE scope=? ORDER BY n "
          "DESC,context,word LIMIT -1 OFFSET 50000)",
          -1, &trim, nullptr) == SQLITE_OK) {
    sqlite3_bind_text(trim, 1, q.project_id.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(trim, 2, q.project_id.c_str(), -1, SQLITE_TRANSIENT);
    success = (sqlite3_step(trim) == SQLITE_DONE) && success;
  } else
    success = false;
  sqlite3_finalize(trim);
  if (!success ||
      sqlite3_exec(impl_->db, "COMMIT", nullptr, nullptr, nullptr) != SQLITE_OK)
    sqlite3_exec(impl_->db, "ROLLBACK", nullptr, nullptr, nullptr);
}
void Engine::clear_learning() {
  std::lock_guard lock(impl_->mutex);
  impl_->load();
  if (!impl_->db)
    throw std::runtime_error("Aprendizado indisponível");
  sqlite3_stmt *exists{};
  bool legacy = false;
  if (sqlite3_prepare_v2(
          impl_->db,
          "SELECT 1 FROM sqlite_master WHERE type='table' AND name='choices'",
          -1, &exists, nullptr) == SQLITE_OK)
    legacy = sqlite3_step(exists) == SQLITE_ROW;
  sqlite3_finalize(exists);
  const auto sql = std::string("BEGIN IMMEDIATE; DELETE FROM choices_scoped;") +
                   (legacy ? "DELETE FROM choices;" : "") + "COMMIT; VACUUM;";
  if (sqlite3_exec(impl_->db, sql.c_str(), nullptr, nullptr, nullptr) !=
      SQLITE_OK) {
    sqlite3_exec(impl_->db, "ROLLBACK", nullptr, nullptr, nullptr);
    throw std::runtime_error("Não foi possível apagar o aprendizado local");
  }
}
std::string Engine::status() {
  std::lock_guard lock(impl_->mutex);
  impl_->load();
  return impl_->description +
         (impl_->spelling.available() ? " · correção Enchant disponível"
                                      : " · correção Enchant indisponível") +
         (impl_->db ? " · aprendizado local disponível"
                    : " · aprendizado indisponível");
}
std::shared_ptr<Engine> system_engine() {
  std::filesystem::path model;
  if (const auto *root = g_getenv("INDE_PUBLICACAO_RECURSOS"))
    model = std::filesystem::path(root) / "recursos/previsao/pt-context-v1.lm";
  std::error_code error;
  if (!std::filesystem::is_regular_file(model, error)) {
    const auto executable =
        std::filesystem::read_symlink("/proc/self/exe", error);
    model = executable.parent_path() /
            "../share/inde/recursos/previsao/pt-context-v1.lm";
  }
#ifdef INDE_PREDICTION_MODEL_DEFAULT
  if (!std::filesystem::is_regular_file(model, error))
    model = INDE_PREDICTION_MODEL_DEFAULT;
#endif
  if (!std::filesystem::is_regular_file(model, error))
    model = "/usr/share/onboard/models/pt_BR.lm";
  return std::make_shared<Engine>(model, "/usr/share/hunspell/pt_BR.dic",
                                  std::filesystem::path(g_get_user_data_dir()) /
                                      "inde" / "writing-prediction.sqlite3");
}
} // namespace inde::prediction
