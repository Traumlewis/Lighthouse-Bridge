// Compare the Rust C ABI with the original native C++ parsing rules.
#include "bridge_core.h"
#include "device_maintenance.h"
#include "rs_config.h"
#include <cassert>
#include <string>

static void compare(const char* s) {
  assert(bridge::validDeviceName(s) == lh_valid_hostname(s));
  assert(bridge::validName(s) == lh_valid_station_name(s));
  assert(bridge::validRoomName(s) == lh_valid_room_name(s));
  uint32_t expected = 17, actual = 17;
  assert(bridge::parseBsid(s, expected) == lh_parse_bsid(s, &actual));
  assert(actual == expected);
  char before[18], after[18];
  const bool valid = bridge::normalizeMac(s, before);
  assert(valid == lh_normalize_mac(s, after));
  if (valid) {
    assert(std::memcmp(before, after, sizeof before) == 0);
    std::memcpy(after, s, sizeof after);
    assert(lh_normalize_mac(after, after));
    assert(std::memcmp(before, after, sizeof before) == 0);
  }
}

int main() {
  for (unsigned mask = 0; mask <= 0xffff; ++mask) {
    uint16_t used = mask;
    unsigned first = 0;
    for (unsigned id = 1; id <= 16; ++id) {
      uint16_t trial = used;
      unsigned bit = 1u << (id-1);
      bool free = !(mask & bit);
      if (free && !first) first = id;
      assert(lh_reserve_slot(&trial,id) == free);
      assert(trial == (mask | bit));
      assert(!lh_reserve_slot(&trial,id));
    }
    assert(!lh_reserve_slot(&used,0) && !lh_reserve_slot(&used,17));
    assert(lh_station_slot(&used) == first);
    assert(used == (first ? mask | (1u << (first-1)) : mask));
  }
  const uint32_t ids[] = {0,1,4,5,6,16,17,0x7fffffffU,0x80000000U,0xffffffffU};
  for (auto initial : ids) for (auto supplied : ids) for (int mode=0; mode<3; ++mode) {
    uint32_t next = initial, expected = initial;
    bool restore = mode==1, create = mode==2;
    if (create && expected==bridge::kRetiredGroupId) ++expected;
    uint32_t id = create ? expected : supplied;
    if (id==bridge::kRetiredGroupId || id>bridge::kMaxStationId) id=0;
    if (id && (create || (restore && expected<=id))) expected=id+1;
    assert(lh_station_identity(&next,supplied,restore,create)==id && next==expected);
  }
  compare(nullptr);
  for (const char* s : {"", " ", "   ", "a-b", "--", "a--b", "Raum 🥽", "Ä",
                        "\xc2\x80", "\xc2\x9f", "\xc2\xa0", "\xc0\x80",
                        "\xed\xa0\x80", "\xf4\x8f\xbf\xbf", "\xf4\x90\x80\x80",
                        "00000000", "FFFFFFFF", "12aBcD34", "aa:BB:01:2d:fF:00"}) compare(s);
  for (unsigned n=0; n<=66; ++n) {
    compare(std::string(n, 'a').c_str());
    compare((std::string(n, 'a') + "ü").c_str());
  }
  for (std::string s : {"a-1", "abc", "aa:BB:01:2d:fF:00", "0123aBcD", "Raum 🥽"}) {
    for (size_t i=0; i<s.size(); ++i) {
      const char original=s[i];
      for (unsigned c=0; c<=255; ++c) {
        s[i]=static_cast<char>(c);
        compare(s.c_str());
      }
      s[i]=original;
    }
  }
  char pair[] = {'x','x',0};
  for (unsigned a=0; a<=255; ++a) for (unsigned b=0; b<=255; ++b) {
    pair[0]=static_cast<char>(a);
    pair[1]=static_cast<char>(b);
    compare(pair);
  }
}
