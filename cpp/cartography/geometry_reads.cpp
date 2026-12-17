#include "geometry_reads.hpp"
#include <chrono>
#include <stdexcept>
namespace inde::carto {
namespace {
void check(std::stop_token stop) {
  if (stop.stop_requested())
    throw std::runtime_error("Leitura de geometria cancelada.");
}
} // namespace
GeometryReadCache::GeometryReadCache(std::size_t budget) : budget_(budget) {
  if (!budget || budget > maximum_budget)
    throw std::runtime_error("Orçamento de leitura inválido.");
}
void GeometryReadCache::clear() {
  decltype(index_){}.swap(index_);
  entries_.clear();
  scope_.clear();
  bytes_ = 0;
  stats_ = {};
}
void GeometryReadCache::bind_scope(const std::string &scope) {
  check(stop_);
  if (scope.empty())
    throw std::runtime_error("Escopo de leitura vazio.");
  if (scope_ != scope) {
    clear();
    scope_ = scope;
  }
}
void GeometryReadCache::reset_stats(std::stop_token stop) {
  stop_ = stop;
  stats_ = {};
}
GeometryReadStats GeometryReadCache::stats() const {
  auto out = stats_;
  out.bytes = bytes_;
  out.entries = entries_.size();
  return out;
}
std::shared_ptr<const Paths>
GeometryReadCache::read(const std::string &key,
                        const std::function<Paths()> &load) {
  check(stop_);
  if (scope_.empty() || key.empty())
    throw std::runtime_error("Leitura sem identidade válida.");
  if (auto hit = index_.find(key); hit != index_.end()) {
    auto result = hit->second->paths;
    entries_.splice(entries_.begin(), entries_, hit->second);
    ++stats_.hits;
    return result;
  }
  ++stats_.misses;
  const auto start = std::chrono::steady_clock::now();
  auto paths = std::make_shared<const Paths>(load());
  check(stop_);
  stats_.decode_ms += std::chrono::duration<double, std::milli>(
                          std::chrono::steady_clock::now() - start)
                          .count();
  std::size_t bytes = sizeof(Entry) + sizeof(Paths) + key.size() * 2 + 192 +
                      paths->capacity() * sizeof(std::vector<Point>);
  for (const auto &part : *paths)
    bytes += part.capacity() * sizeof(Point);
  if (bytes > budget_) {
    ++stats_.bypassed;
    return paths;
  }
  entries_.push_front({key, paths, bytes});
  try {
    index_.emplace(key, entries_.begin());
  } catch (...) {
    entries_.pop_front();
    throw;
  }
  bytes_ += bytes;
  while (bytes_ > budget_) {
    auto last = std::prev(entries_.end());
    bytes_ -= last->bytes;
    index_.erase(last->key);
    entries_.erase(last);
    ++stats_.evictions;
  }
  return paths;
}
} // namespace inde::carto
