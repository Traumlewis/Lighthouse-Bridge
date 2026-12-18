#pragma once
#include <stdint.h>
namespace bridge {
enum class ButtonAction : uint8_t { Disabled, AllOn, AllOff };
struct ButtonBinding { int8_t pin = -1; ButtonAction action = ButtonAction::Disabled; };
// Conservative exposed GPIOs: exclude boot straps, flash/PSRAM, USB, UART and LEDs.
inline bool buttonPinAllowed(int pin) {
#if defined(ARDUINO_WUXX_ESP32_KEY)
  (void)pin;
  return false;
#elif defined(ARDUINO_XIAO_ESP32C3)
  return (pin >= 3 && pin <= 7) || pin == 10;
#elif defined(ARDUINO_XIAO_ESP32S3)
  return pin == 1 || pin == 2 || (pin >= 4 && pin <= 9);
#elif defined(ARDUINO_WAVESHARE_ESP32C3_ZERO)
  return pin == 0 || pin == 1 || (pin >= 3 && pin <= 7); // GPIO10 drives the RGB LED.
#elif defined(ARDUINO_WAVESHARE_ESP32S3_ZERO)
  return pin == 1 || pin == 2 || (pin >= 4 && pin <= 18); // GPIO21 drives the RGB LED.
#elif defined(ARDUINO_XIAO_ESP32C6)
  return (pin >= 0 && pin <= 2) || (pin >= 18 && pin <= 23);
#elif defined(ARDUINO_WAVESHARE_ESP32C6_ZERO)
  return (pin >= 0 && pin <= 3) || pin == 14 || (pin >= 18 && pin <= 22);
#elif defined(CONFIG_IDF_TARGET_ESP32C3)
  return pin == 0 || pin == 1 || (pin >= 3 && pin <= 7) || pin == 10;
#elif defined(CONFIG_IDF_TARGET_ESP32S3)
  return pin == 1 || pin == 2 || (pin >= 4 && pin <= 18) || pin == 21;
#elif defined(CONFIG_IDF_TARGET_ESP32C6)
  return (pin >= 0 && pin <= 3) || pin == 6 || pin == 7 || pin == 14 ||
         (pin >= 18 && pin <= 20);
#else
  return pin == 18 || pin == 19 || pin == 21 || pin == 22 || pin == 23 ||
         pin == 25 || pin == 26 || pin == 27 || pin == 32 || pin == 33;
#endif
}
#ifdef LH_RUST_CONFIG
struct ButtonDebouncer;
extern "C" bool lh_button_parse(int32_t,const char*,ButtonBinding*);
extern "C" bool lh_buttons_valid(const ButtonBinding*,uint8_t,bool);
extern "C" bool lh_button_poll(ButtonDebouncer*,bool,uint32_t);
static_assert(sizeof(ButtonBinding)==2 && uint8_t(ButtonAction::Disabled)==0 &&
              uint8_t(ButtonAction::AllOn)==1 && uint8_t(ButtonAction::AllOff)==2, "Rust button binding");
#endif
inline bool validButtonBindings(const ButtonBinding (&buttons)[2]) {
#ifdef LH_RUST_CONFIG
  return lh_buttons_valid(buttons,buttonPinAllowed(buttons[0].pin) |
                                  (buttonPinAllowed(buttons[1].pin) << 1),false);
#else
  for (const auto& button : buttons) {
    if (button.action == ButtonAction::Disabled) { if (button.pin != -1) return false; }
    else if ((button.action != ButtonAction::AllOn && button.action != ButtonAction::AllOff) ||
             !buttonPinAllowed(button.pin)) return false;
  }
  return buttons[0].pin < 0 || buttons[0].pin != buttons[1].pin;
#endif
}
struct ButtonDebouncer {
  bool sample = true, stable = true, armed = false, initialized = false;
  uint32_t changed = 0;
  // Arm only after a stable release; held boot/configuration inputs never fire.
  bool poll(bool released, uint32_t now) {
#ifdef LH_RUST_CONFIG
    static_assert(sizeof(ButtonDebouncer)==8 && sizeof(bool)==1, "Rust debounce state");
    return lh_button_poll(this,released,now);
#else
    if (!initialized) { initialized = true; sample = stable = released; changed = now; return false; }
    if (released != sample) { sample = released; changed = now; }
    if (uint32_t(now - changed) < 40) return false;
    if (sample) { stable = true; armed = true; return false; }
    if (!stable) return false;
    stable = false;
    const bool fire = armed; armed = false; return fire;
#endif
  }
};
} // namespace bridge
