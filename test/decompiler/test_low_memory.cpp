// The memory savings that let a phone prepare Jak 3 must not change what is extracted.
// (AI-assisted)
#include <algorithm>
#include <cstring>
#include <thread>

#ifdef __linux__
#include <fcntl.h>
#include <unistd.h>

#include <sys/mman.h>
#include <sys/statfs.h>
#endif

#include "common/link_types.h"
#include "common/util/BitUtils.h"
#include "common/util/FileUtil.h"

#include "decompiler/ObjectFile/ObjectFileDB.h"
#include "decompiler/config.h"
#include "decompiler/level_extractor/extract_level.h"
#include "gtest/gtest.h"

#include "fmt/format.h"

using namespace decompiler;

namespace {
constexpr int kFillerWords = 40;

void append(std::vector<u8>& out, const void* data, size_t size) {
  const auto* bytes = (const u8*)data;
  out.insert(out.end(), bytes, bytes + size);
}

// A small V4 object: a type, a plain word, a pointer to that plain word, a symbol, and filler.
std::vector<u8> make_object(u32 plain_value) {
  std::vector<u32> words = {0xffffffff, plain_value, 4, 0xffffffff};
  for (u32 i = 0; i < kFillerWords; i++) {
    words.push_back(plain_value + i);
  }

  std::vector<u8> links = {2, 1, 0};  // pointers: skip 2 words, link 1, end
  links.push_back(0x80);              // a type, used by word 0
  append(links, "low-memory-test-type", sizeof("low-memory-test-type"));
  links.insert(links.end(), {0, 0});
  append(links, "low-memory-test-symbol", sizeof("low-memory-test-symbol"));  // used by word 3
  links.insert(links.end(), {12, 0});
  const u32 length = align64(sizeof(LinkHeaderV2) + links.size() + 1);
  links.resize(length - sizeof(LinkHeaderV2));

  const u32 code_size = words.size() * 4;
  const LinkHeaderV4 header = {0xffffffff, length, 4, code_size};
  const LinkHeaderV2 link_header = {0xffffffff, length, 2};
  std::vector<u8> result;
  append(result, &header, sizeof(header));
  append(result, words.data(), code_size);
  append(result, &link_header, sizeof(link_header));
  append(result, links.data(), links.size());
  return result;
}

void append_dgo_header(std::vector<u8>& out, u32 value, const std::string& name) {
  DgoHeader header = {};
  header.object_count = value;
  strncpy(header.name, name.c_str(), sizeof(header.name) - 1);
  append(out, &header, sizeof(header));
}

class LowMemoryTest : public ::testing::Test {
 protected:
  void SetUp() override {
    m_dir = fs::temp_directory_path() / "opengoal-low-memory-test";
    fs::remove_all(m_dir);
    fs::create_directories(m_dir);

    // the last object of a DGO is the level.
    const std::vector<std::string> names = {"other-object", "test-level"};
    std::vector<u8> dgo;
    append_dgo_header(dgo, names.size(), "TEST.DGO");
    for (size_t i = 0; i < names.size(); i++) {
      auto object = make_object(1000 * (i + 1));
      append_dgo_header(dgo, object.size(), names[i]);
      object.resize(align16(object.size()));
      append(dgo, object.data(), object.size());
    }
    file_util::write_binary_file(m_dir / "TEST.DGO", dgo.data(), dgo.size());
    const auto text = make_object(5000);
    file_util::write_binary_file(m_dir / "0COMMON.TXT", text.data(), text.size());
  }

  void TearDown() override { fs::remove_all(m_dir); }

  std::unique_ptr<ObjectFileDB> load(bool low_memory) {
    m_config = read_config_file(
        file_util::get_jak_project_dir() / "decompiler" / "config" / "jak3" / "jak3_config.jsonc",
        "ntsc_v1", fmt::format("{{\"low_memory\": {}}}", low_memory));
    EXPECT_EQ(m_config.low_memory, low_memory);
    auto db = std::make_unique<ObjectFileDB>(
        std::vector<fs::path>{m_dir / "TEST.DGO"}, fs::path(),
        std::vector<fs::path>{m_dir / "0COMMON.TXT"}, std::vector<fs::path>{},
        std::vector<fs::path>{}, std::vector<fs::path>{}, m_config);
    db->process_link_data(m_config);
    db->find_code(m_config);
    db->process_labels();
    return db;
  }

  static const ObjectFileData& object(const ObjectFileDB& db, const std::string& name) {
    return db.obj_files_by_name.at(name).at(0);
  }

  static void check_words(const ObjectFileData& obj, u32 plain_value) {
    const auto& words = obj.linked_data.words_by_seg.at(0);
    ASSERT_EQ(words.size(), 4 + kFillerWords);
    EXPECT_EQ(words[0].kind(), LinkedWord::TYPE_PTR);
    EXPECT_EQ(words[0].symbol_name(), "low-memory-test-type");
    EXPECT_EQ(words[1].kind(), LinkedWord::PLAIN_DATA);
    EXPECT_EQ(words[1].data, plain_value);
    ASSERT_EQ(words[2].kind(), LinkedWord::PTR);
    EXPECT_EQ(obj.linked_data.labels.at(words[2].label_id()).offset, 4);
    EXPECT_EQ(words[3].kind(), LinkedWord::SYM_PTR);
    EXPECT_EQ(words[3].symbol_name(), "low-memory-test-symbol");
    for (u32 i = 0; i < kFillerWords; i++) {
      EXPECT_EQ(words[4 + i].data, plain_value + i);
    }
  }

  fs::path m_dir;
  Config m_config;
};
}  // namespace

TEST_F(LowMemoryTest, KeepsEverythingByDefault) {
  auto db = load(false);
  for (const auto& [name, value] :
       std::map<std::string, u32>{{"other-object", 1000}, {"test-level", 2000}, {"0COMMON", 5000}}) {
    EXPECT_FALSE(object(*db, name).data.empty());
    check_words(object(*db, name), value);
  }
}

TEST_F(LowMemoryTest, FreesOnlyWhatIsNotReadAgain) {
  auto db = load(true);

  // raw bytes go away once linked, except for the text files, which are read from them.
  EXPECT_TRUE(object(*db, "other-object").data.empty());
  EXPECT_TRUE(object(*db, "test-level").data.empty());
  EXPECT_EQ(object(*db, "0COMMON").data, make_object(5000));
  check_words(object(*db, "other-object"), 1000);

  db->release_code_analysis();
  check_words(object(*db, "other-object"), 1000);
  check_words(object(*db, "test-level"), 2000);

  // only the level is left, and it can still be found from its DGO.
  db->release_all_but_level_data();
  EXPECT_TRUE(object(*db, "other-object").linked_data.words_by_seg.empty());
  check_words(db->lookup_record(db->obj_files_by_dgo.at("TEST.DGO").back()), 2000);
}

TEST(LinkedWord, SmallAndKeepsLinkInfo) {
  EXPECT_EQ(sizeof(LinkedWord), 8);

  LinkedWord word(0x12345678);
  EXPECT_EQ(word.kind(), LinkedWord::PLAIN_DATA);
  EXPECT_EQ(word.get_byte(3), 0x12);

  word.set_to_symbol(LinkedWord::SYM_OFFSET, "some-symbol");
  LinkedWord copy = word;
  word.set_to_symbol(LinkedWord::TYPE_PTR, "some-type");
  EXPECT_EQ(copy.kind(), LinkedWord::SYM_OFFSET);
  EXPECT_EQ(copy.symbol_name(), "some-symbol");
  EXPECT_EQ(copy.data, 0x12345678);
  EXPECT_EQ(word.symbol_name(), "some-type");

  word.set_to_pointer(LinkedWord::PTR, 123456789);
  EXPECT_FALSE(word.holds_string());
  EXPECT_EQ(word.label_id(), 123456789);
  word.set_to_empty_ptr();
  EXPECT_EQ(word.kind(), LinkedWord::EMPTY_PTR);
}

TEST(LinkedWord, SymbolsFromManyThreads) {
  // enough names to need more than one chunk of the name table.
  constexpr int kNames = 10000;
  std::vector<std::thread> threads;
  std::vector<int> errors(8);
  for (size_t t = 0; t < errors.size(); t++) {
    threads.emplace_back([&errors, t] {
      std::vector<LinkedWord> words;
      for (int i = 0; i < kNames; i++) {
        words.emplace_back(0).set_to_symbol(LinkedWord::SYM_PTR, fmt::format("threaded-{}", i));
        errors[t] += words[i / 2].symbol_name() != fmt::format("threaded-{}", i / 2);
      }
    });
  }
  for (auto& thread : threads) {
    thread.join();
  }
  for (int count : errors) {
    EXPECT_EQ(count, 0);
  }
}

TEST(StreamCopy, SameContentAndNothingLeftInRam) {
  const auto dir = fs::temp_directory_path() / "opengoal-stream-copy-test";
  fs::remove_all(dir);
  fs::create_directories(dir);
  for (const size_t size : {size_t(0), size_t(1024 * 1024), size_t(70 * 1024 * 1024 + 123)}) {
    std::vector<u8> data(size);
    for (size_t i = 0; i < size; i++) {
      data[i] = (i * 31 + (i >> 16)) & 255;
    }
    file_util::write_binary_file(dir / "in", data.data(), size);
    file_util::stream_copy_file(dir / "in", dir / "out");
#ifdef __linux__
    struct statfs filesystem = {};
    ASSERT_EQ(statfs((dir / "out").c_str(), &filesystem), 0);
    constexpr long kTmpfs = 0x01021994;
    if (size && filesystem.f_type != kTmpfs) {
      const int fd = open((dir / "out").c_str(), O_RDONLY);
      void* map = mmap(nullptr, size, PROT_READ, MAP_SHARED, fd, 0);
      ASSERT_NE(map, MAP_FAILED);
      const size_t page = sysconf(_SC_PAGESIZE);
      std::vector<unsigned char> resident((size + page - 1) / page);
      ASSERT_EQ(mincore(map, size, resident.data()), 0);
      const auto cached = std::count_if(resident.begin(), resident.end(), [](u8 r) { return r & 1; });
      EXPECT_LT(cached * page, size_t(4 * 1024 * 1024));
      munmap(map, size);
      close(fd);
    }
#endif
    EXPECT_TRUE(file_util::read_binary_file(dir / "out") == data);
  }
  fs::remove_all(dir);
}

TEST(LevelExtraction, WorkersFitInMemory) {
  EXPECT_EQ(level_workers_for_memory(8, 16000, 3000), 8);     // plenty: as many as asked for
  EXPECT_EQ(level_workers_for_memory(8, 3000 + 800, 3000), 2);
  EXPECT_EQ(level_workers_for_memory(8, 3000 + 100, 3000), 1);
  EXPECT_EQ(level_workers_for_memory(8, 1000, 3000), 1);      // never zero
  EXPECT_EQ(level_workers_for_memory(0, 16000, 3000), 1);
}
