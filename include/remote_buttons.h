#pragma once
#include "gpio_buttons.h"

namespace bridge {
inline bool remoteWakePin(int pin) {
  if (!buttonPinAllowed(pin)) return false;
#if defined(CONFIG_IDF_TARGET_ESP32C3)
  return pin <= 5;
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
  return true;
#elif defined(CONFIG_IDF_TARGET_ESP32C6)
  return pin <= 7;
#else
  return pin == 25 || pin == 26 || pin == 27 || pin == 32 || pin == 33;
#endif
}

inline bool validRemoteButtons(const ButtonBinding (&buttons)[2]) {
#ifdef LH_RUST_CONFIG
  return lh_buttons_valid(buttons,remoteWakePin(buttons[0].pin) |
                                  (remoteWakePin(buttons[1].pin) << 1),true);
#else
  return remoteWakePin(buttons[0].pin) && remoteWakePin(buttons[1].pin) &&
         buttons[0].pin != buttons[1].pin && buttons[0].action != buttons[1].action &&
         validButtonBindings(buttons);
#endif
}

enum class RemoteGesture : uint8_t { Wait=0, Sleep=1, First=2, Second=3, Exit=4 };
#ifdef LH_RUST_CONFIG
class RemotePress;
extern "C" RemoteGesture lh_remote_poll(RemotePress*,uint32_t,uint32_t);
#endif

class RemotePress {
 public:
  RemotePress(unsigned wakeMask, uint32_t now)
    : wakeMask_(wakeMask), started_(now), chord_(wakeMask == 3) {}

  RemoteGesture poll(unsigned pressed, uint32_t now) {
#ifdef LH_RUST_CONFIG
    static_assert(sizeof(unsigned)==4 && sizeof(RemotePress)==20, "Rust remote state");
    return lh_remote_poll(this,pressed,now);
#else
    if (pressed != sample_) {
      sample_ = pressed;
      changed_ = now;
    }
    if (pressed == 3) {
      // Suppress both commands even if the user releases the chord early.
      chord_ = true;
      if (uint32_t(now - changed_) >= 5000) return RemoteGesture::Exit;
    }
    if (pressed || uint32_t(now - changed_) < 40 ||
        uint32_t(now - started_) < 200) return RemoteGesture::Wait;
    if (!chord_ && wakeMask_ == 1) return RemoteGesture::First;
    if (!chord_ && wakeMask_ == 2) return RemoteGesture::Second;
    return RemoteGesture::Sleep;
#endif
  }

 private:
  unsigned wakeMask_;
  uint32_t started_, changed_ = 0;
  unsigned sample_ = 0;
  bool chord_;
};
}
