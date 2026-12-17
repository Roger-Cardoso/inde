#pragma once
#include "inde/persistence/json.hpp"
#include <filesystem>
#include <functional>
#include <memory>

namespace inde::project {
struct Document;
}
namespace inde::objects::pilot {
// The owner serializer uses default stream precision. Pilot geometry requires
// round-trippable doubles; this isolated codec preserves max_digits10.
[[nodiscard]] std::string encode_json(const persistence::json::Value &);
enum class DocumentBinding { Frozen, Live };
enum class Profile { P2A, P2B, P2C, P2D, P2D2 };
enum class PersistenceStage {
  BeforeWrite,
  AfterBlobs,
  AfterSnapshot,
  BeforeCommit,
  AfterCommit
};
using PersistenceHook = std::function<void(std::string_view, PersistenceStage)>;
// Synthetic, authoring-private pilot. P2-B adds tables and bounded live
// history; the default P2-A format stays unchanged. No canonical writer or
// P2-C/D add auxiliary working recovery, without a canonical project writer.
class Session final {
public:
  // Public, static reading projection. Opens the native workspace read-only;
  // never exports editor history, retired objects, formula sources or drafts.
  [[nodiscard]] static persistence::json::Value publication_snapshot(
      const std::filesystem::path &workspace, const std::string &project_id,
      const project::Document &);
  // Read-only proof for legacy publication: no objects/presentation may be
  // silently discarded merely because Writing created a paragraph viewport.
  [[nodiscard]] static bool
  plain_text_compatible(const std::filesystem::path &workspace,
                        const std::string &project_id,
                        const project::Document &) noexcept;
  explicit Session(const std::filesystem::path &workspace,
                   Profile profile = Profile::P2A,
                   const std::filesystem::path &seed_previous = {},
                   PersistenceHook hook = {});
  // Explicit native entry point: binds a composition to a real project
  // document. The legacy pilot constructor still rejects canonical .inde paths.
  Session(const std::filesystem::path &workspace, const std::string &project_id,
          const project::Document &document,
          DocumentBinding binding = DocumentBinding::Frozen);
  // The Writing workspace owns authoring. Adopt its complete current snapshot,
  // retaining object identities, assets and presentation; never writes the
  // owner.
  void synchronize_document(const project::Document &);
  [[nodiscard]] project::Document current_document() const;
  // Pure read of current authoring state, for output preparation. Never saves
  // the project or evaluates mutating formula commands.
  [[nodiscard]] persistence::json::Value output_snapshot() const;
  ~Session();
  Session(const Session &) = delete;
  Session &operator=(const Session &) = delete;
  [[nodiscard]] persistence::json::Value
  request(const persistence::json::Value &);

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};
} // namespace inde::objects::pilot
