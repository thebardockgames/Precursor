#pragma once
// clang-format off
// TODO - clang formatting is off in this file due to 
// differences in newer versions of clang-format which we have not updates to yet

/*!
 * @file LinkedWord.h
 * A word (4 bytes), possibly with some linking info.
 */

#include <cstdint>
#include <string>

#include "common/common_types.h"
#include "common/util/Assert.h"

namespace decompiler {
/*!
 * There is one of these for every 4 bytes of game data: about 150 million at once for Jak 3. Keep
 * it at 8 bytes, or preparing the game no longer fits in a phone's RAM. (AI-assisted)
 */
class LinkedWord {
 public:
  enum Kind : u8 {
    PLAIN_DATA,      // just plain data
    PTR,             // pointer to a location
    HI_PTR,          // lower 16-bits of this data are the upper 16 bits of a pointer
    LO_PTR,          // lower 16-bits of this data are the lower 16 bits of a pointer
    SYM_PTR,         // this is a pointer to a symbol
    EMPTY_PTR,       // this is a pointer to the empty list
    SYM_OFFSET,      // this is an offset of a symbol in the symbol table
    SYM_VAL_OFFSET,  // offset to the value of the symbol (different in jak 2)
    TYPE_PTR         // this is a pointer to a type
  };

  u32 data;

 private:
  static constexpr u32 kMaxPayload = (1u << 28) - 1;

  u32 m_kind : 4;
  u32 m_payload : 28;  // label id for pointers, symbol name id for symbols and types

  static u32 intern_symbol_name(const std::string& name);
  static const std::string& lookup_symbol_name(u32 id);

  void set(Kind kind, u32 payload) {
    ASSERT(payload <= kMaxPayload);
    m_kind = kind;
    m_payload = payload;
  }

 public:
  explicit LinkedWord(uint32_t _data) : data(_data), m_kind(PLAIN_DATA), m_payload(0) {}

  bool holds_string() const {
    return m_kind == SYM_PTR || m_kind == SYM_OFFSET || m_kind == TYPE_PTR ||
           m_kind == SYM_VAL_OFFSET;
  }

  void set_to_empty_ptr() { set(EMPTY_PTR, 0); }

  void set_to_symbol(Kind kind, const std::string& name) { set(kind, intern_symbol_name(name)); }

  void set_to_pointer(Kind kind, u32 label_id) { set(kind, label_id); }

  void set_to_plain_data() { set(PLAIN_DATA, 0); }

  u8 get_byte(int idx) const {
    ASSERT(kind() == PLAIN_DATA);
    switch (idx) {
      case 0:
        return data & 0xff;
      case 1:
        return (data >> 8) & 0xff;
      case 2:
        return (data >> 16) & 0xff;
      case 3:
        return (data >> 24) & 0xff;
      default:
        ASSERT(false);
        return 0;
    }
  }

  // kind, label_id, symbol_name
  Kind kind() const { return Kind(m_kind); }

  u32 label_id() const {
    ASSERT(m_kind == PTR || m_kind == LO_PTR || m_kind == HI_PTR);
    return m_payload;
  }

  std::string symbol_name() const {
    ASSERT(holds_string());
    return lookup_symbol_name(m_payload);
  }
};

static_assert(sizeof(LinkedWord) == 8, "LinkedWord must stay small, see above");

}  // namespace decompiler
// clang-format on
