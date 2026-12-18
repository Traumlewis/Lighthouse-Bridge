#include "ota_receiver.h"
#include <cassert>
using namespace bridge;
int main() {
  using E = UploadEvent;
  using A = UploadAction;
  for (unsigned mask = 0; mask < 512; ++mask) {
    OtaState s{bool(mask & 1), bool(mask & 2), bool(mask & 4), bool(mask & 8)};
    const bool authorized = mask & 16, started = mask & 32, paused = mask & 64,
               active = mask & 128, owner = mask & 256;
    auto event = [&](E e) { return lh_upload_event(s, e, authorized, started, paused, active, owner); };
    assert((event(E::Start) == A::Begin) == (authorized && paused && !started && lh_ota_ready(s, active)));
    assert((event(E::Data) == A::Feed) == (authorized && s.uploading));
    assert((event(E::End) == A::Finish) == (authorized && s.uploading));
    assert((event(E::Abort) == A::Cancel) == (authorized && (s.uploading || started)));
    assert((event(E::Commit) == A::Commit) == (authorized && owner && started && s.candidate &&
                                               s.prepared && !s.succeeded && !s.uploading));
    if (!authorized) {
      assert(event(E::Start) == A::Ignore && event(E::Commit) == A::Denied);
    }
  }
  for (size_t n = 0; n < 2048; ++n) {
    assert(lh_upload_raw_valid(true,n,1024,64) == (n >= 352 && n <= 1088));
    assert(!lh_upload_raw_valid(false,n,1024,64));
  }
  assert(!lh_upload_raw_valid(true,SIZE_MAX,1024,64));
}
