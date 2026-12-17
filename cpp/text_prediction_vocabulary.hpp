#pragma once
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
namespace inde::application {
class ProofreadingService;
}
namespace inde::prediction {
enum class Origin { General, Personal, Entity, Alias, Temporal };
const char *origin_label(Origin);
struct VocabularyEntry {
  std::string display, normalized, id, detail;
  Origin origin{Origin::General};
};
struct DictionarySnapshot {
  std::string revision;
  std::shared_ptr<const std::vector<VocabularyEntry>> entries;
};
struct VocabularyRequest {
  std::string project_id, stamp;
  std::filesystem::path database;
  DictionarySnapshot dictionary;
  bool personal{true}, entities{true}, temporal{true};
};
struct VocabularySnapshot {
  std::string project_id, revision, notice;
  std::vector<VocabularyEntry> entries;
};
// Filesystem evidence includes the WAL; no database connection on the GTK
// thread.
std::string vocabulary_stamp(const std::filesystem::path &);
// Invoke the returned provider only on the service's owning/UI thread.
std::function<DictionarySnapshot()>
personal_dictionary_provider(application::ProofreadingService &);
class VocabularySource {
public:
  std::shared_ptr<const VocabularySnapshot> snapshot(const VocabularyRequest &);

private:
  std::mutex mutex_;
  std::string key_;
  std::shared_ptr<const VocabularySnapshot> cached_;
};
} // namespace inde::prediction
