#include "LinkedWord.h"

#include <array>
#include <atomic>
#include <mutex>
#include <string_view>
#include <unordered_map>

namespace decompiler {
namespace {
/*!
 * Every distinct symbol name used by a LinkedWord, stored once and never freed. A game only has
 * some tens of thousands of them, but millions of words refer to them.
 *
 * Names live in fixed chunks that never move, so looking one up needs no lock even while another
 * thread is adding names (levels are extracted, and offline tests run, on several threads).
 */
class SymbolNames {
 public:
  u32 intern(const std::string& name) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto existing = m_ids.find(name);
    if (existing != m_ids.end()) {
      return existing->second;
    }
    const u32 id = m_count;
    ASSERT_MSG(id < kChunkSize * kMaxChunks, "too many symbol names");
    auto& slot = m_chunks[id / kChunkSize];
    auto* chunk = slot.load(std::memory_order_relaxed);
    if (!chunk) {
      chunk = new Chunk;
      slot.store(chunk, std::memory_order_release);
    }
    auto& stored = (*chunk)[id % kChunkSize];
    stored = name;
    m_ids.emplace(stored, id);
    m_count++;
    return id;
  }

  const std::string& lookup(u32 id) const {
    return (*m_chunks[id / kChunkSize].load(std::memory_order_acquire))[id % kChunkSize];
  }

 private:
  static constexpr u32 kChunkSize = 4096;
  static constexpr u32 kMaxChunks = 4096;
  using Chunk = std::array<std::string, kChunkSize>;

  std::mutex m_mutex;
  std::unordered_map<std::string_view, u32> m_ids;
  std::array<std::atomic<Chunk*>, kMaxChunks> m_chunks{};
  u32 m_count = 0;
};

SymbolNames& symbol_names() {
  // Leaked on purpose: words in static storage may outlive any destruction order we could pick.
  static auto* names = new SymbolNames;
  return *names;
}
}  // namespace

u32 LinkedWord::intern_symbol_name(const std::string& name) {
  return symbol_names().intern(name);
}

const std::string& LinkedWord::lookup_symbol_name(u32 id) {
  return symbol_names().lookup(id);
}
}  // namespace decompiler
