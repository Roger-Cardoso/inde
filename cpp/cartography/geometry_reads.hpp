#pragma once
#include "unified_model.hpp"
#include <functional>
#include <list>
#include <stop_token>
#include <unordered_map>
namespace inde::carto {
struct GeometryReadStats {
  std::size_t hits{}, misses{}, bypassed{}, evictions{}, bytes{}, entries{};
  double decode_ms{};
};
// Owned by one scene worker. The repository supplies verified immutable blocks;
// metadata and spatial filters are deliberately outside this cache.
class GeometryReadCache {
public:
  static constexpr std::size_t maximum_budget = 16 * 1024 * 1024;
  explicit GeometryReadCache(std::size_t budget = maximum_budget);
  GeometryReadCache(const GeometryReadCache &) = delete;
  GeometryReadCache &operator=(const GeometryReadCache &) = delete;
  void bind_scope(const std::string &);
  void clear();
  void reset_stats(std::stop_token = {});
  GeometryReadStats stats() const;
  std::shared_ptr<const Paths> read(const std::string &,
                                    const std::function<Paths()> &);

private:
  struct Entry {
    std::string key;
    std::shared_ptr<const Paths> paths;
    std::size_t bytes{};
  };
  std::size_t budget_{}, bytes_{};
  std::string scope_;
  std::list<Entry> entries_;
  std::unordered_map<std::string, std::list<Entry>::iterator> index_;
  std::stop_token stop_;
  GeometryReadStats stats_;
};
} // namespace inde::carto
