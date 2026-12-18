#!/usr/bin/env bash
set -eu
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
printf '#[path="%s/firmware/rust/src/runtime.rs"] mod runtime;\n#[path="%s/firmware/rust/src/buttons.rs"] mod buttons;\n#[path="%s/firmware/rust/src/config.rs"] mod config;\n#[path="%s/firmware/rust/src/status.rs"] mod status;\n#[path="%s/firmware/rust/src/commands.rs"] mod commands;\n' \
  "$PWD" "$PWD" "$PWD" "$PWD" "$PWD" > "$work/modules.rs"
printf '#[path="%s/firmware/rust/src/worker.rs"] mod worker;\n' "$PWD" >> "$work/modules.rs"
printf '#[path="%s/firmware/rust/src/management.rs"] mod management;\n' "$PWD" >> "$work/modules.rs"
printf '#[path="%s/firmware/rust/src/wifi_page.rs"] mod wifi_page;\n' "$PWD" >> "$work/modules.rs"
printf '#[path="%s/firmware/rust/src/wifi_scan.rs"] mod wifi_scan;\n' "$PWD" >> "$work/modules.rs"
printf '#[path="%s/firmware/rust/src/document.rs"] mod document;\n' "$PWD" >> "$work/modules.rs"
printf '#[path="%s/firmware/rust/src/registry.rs"] mod registry;\n#[path="%s/firmware/rust/src/station_state.rs"] mod station_state;\n' "$PWD" "$PWD" >> "$work/modules.rs"
rustc +esp --edition 2021 --crate-type staticlib -O "$work/modules.rs" -o "$work/config.a"
g++ -std=c++11 -Wall -Wextra -Werror -I include -I "$HOME/Arduino/libraries/ArduinoJson/src" \
  test/test_rs_config.cpp "$work/config.a" -ldl -lpthread -o "$work/check"
"$work/check"
# Exercise the firmware wrappers, including JSON imports and endpoint parsing.
for suite in core config matter_config device_maintenance status rs_commands rs_worker wifi_scan wifi_page serial; do
  g++ -std=c++11 -Wall -Wextra -Werror -DLH_RUST_CONFIG -DLH_RUST_STATUS -I firmware -I include \
    -I "$HOME/Arduino/libraries/ArduinoJson/src" "test/test_$suite.cpp" \
    "$work/config.a" -ldl -lpthread -o "$work/check"
  "$work/check"
done
for variant in native rust; do
  flags=()
  if [[ $variant == rust ]]; then flags=(-DLH_RUST_CONFIG -DLH_RUST_STATUS); fi
  g++ -std=c++11 -Wall -Wextra -Werror "${flags[@]}" -I include \
    -I "$HOME/Arduino/libraries/ArduinoJson/src" test/status_vectors.cpp \
    "$work/config.a" -ldl -lpthread -o "$work/check"
  "$work/check" > "$work/$variant.jsons"
done
cmp "$work/native.jsons" "$work/rust.jsons"
for target in ESP32C3 ESP32C6; do
  g++ -std=c++11 -Wall -Wextra -Werror -DLH_RUST_CONFIG -DLH_RUST_STATUS \
    -D"CONFIG_IDF_TARGET_$target" -I include -I "$HOME/Arduino/libraries/ArduinoJson/src" \
    test/test_rs_status_route.cpp "$work/config.a" -ldl -lpthread -o "$work/check"
  "$work/check" > "$work/$target.jsons"
done
# Compare persisted station fields and the first validation failure.
for variant in native rust; do
  flags=()
  if [[ $variant == rust ]]; then flags=(-DLH_RUST_CONFIG); fi
  g++ -std=c++11 -Wall -Wextra -Werror "${flags[@]}" -I include \
    -I "$HOME/Arduino/libraries/ArduinoJson/src" test/station_vectors.cpp \
    "$work/config.a" -ldl -lpthread -o "$work/check"
  "$work/check" > "$work/$variant.stations"
done
cmp "$work/native.stations" "$work/rust.stations"
# These binaries intentionally have no ArduinoJson include path.
idf_flags=(-std=c++17 -Wall -Wextra -Werror -DLH_NATIVE_IDF -DLH_RUST_CONFIG -DLH_RUST_STATUS
           -I firmware/idf/main -I firmware -I include)
for suite in core config matter_config rs_matter device_maintenance rs_preferences native_document; do
  g++ "${idf_flags[@]}" "test/test_$suite.cpp" "$work/config.a" -ldl -lpthread -o "$work/check"
  "$work/check"
done
g++ "${idf_flags[@]}" test/station_vectors.cpp "$work/config.a" -ldl -lpthread -o "$work/check"
"$work/check" > "$work/idf.stations"
cmp "$work/native.stations" "$work/idf.stations"
g++ -std=c++17 -I include test/state_vectors.cpp -o "$work/reference"
g++ "${idf_flags[@]}" test/state_vectors.cpp "$work/config.a" -ldl -lpthread -o "$work/check"
"$work/reference" > "$work/reference.states"
"$work/check" > "$work/idf.states"
cmp "$work/reference.states" "$work/idf.states"
echo "Native Rust station state matched 50000 reference transitions"
g++ -std=c++17 -I include -I firmware test/worker_lifecycle.cpp -o "$work/reference"
g++ "${idf_flags[@]}" test/worker_lifecycle.cpp "$work/config.a" -ldl -lpthread -o "$work/check"
"$work/reference" > "$work/reference.worker"
"$work/check" > "$work/idf.worker"
cmp "$work/reference.worker" "$work/idf.worker"
echo "Native Rust worker matched 50000 lifecycle cases"
g++ "${idf_flags[@]}" test/upload_events.cpp "$work/config.a" -ldl -lpthread -o "$work/check"
"$work/check"
for variant in native rust; do
  flags=()
  if [[ $variant == rust ]]; then flags=(-DLH_RUST_CONFIG); fi
  g++ -std=c++11 -Wall -Wextra -Werror "${flags[@]}" -I include \
    -I "$HOME/Arduino/libraries/ArduinoJson/src" test/config_stream_vectors.cpp \
    "$work/config.a" -ldl -lpthread -o "$work/check"
  "$work/check" > "$work/$variant.records"
done
cmp "$work/native.records" "$work/rust.records"
for suite in http_memory rs_preferences; do
  g++ -std=c++11 -Wall -Wextra -Werror -DLH_RUST_CONFIG -I test/fakes -I include \
    -I "$HOME/Arduino/libraries/ArduinoJson/src" "test/test_$suite.cpp" \
    "$work/config.a" -ldl -lpthread -o "$work/check"
  "$work/check"
done
# Each distinct board pin policy, including boards with no permitted inputs.
for profile in ESP32 ESP32C3 ESP32S3 ESP32C6 WUXX_ESP32_KEY XIAO_ESP32C3 XIAO_ESP32S3 XIAO_ESP32C6 WAVESHARE_ESP32C3_ZERO WAVESHARE_ESP32S3_ZERO WAVESHARE_ESP32C6_ZERO; do
  target=ESP32
  if [[ $profile =~ (ESP32(C3|C6|S3)) ]]; then target=${BASH_REMATCH[1]}; fi
  flags=(-DCONFIG_IDF_TARGET_"$target" -DARDUINO_"$profile")
  for variant in native rust; do
    if [[ $variant == rust ]]; then flags+=(-DLH_RUST_CONFIG); fi
    g++ -std=c++11 -Wall -Wextra -Werror "${flags[@]}" -I include test/button_vectors.cpp \
      "$work/config.a" -ldl -lpthread -o "$work/check"
    "$work/check" > "$work/$variant.buttons"
  done
  cmp "$work/native.buttons" "$work/rust.buttons"
  g++ -std=c++11 -Wall -Wextra -Werror "${flags[@]}" -I include test/test_gpio_buttons.cpp \
    "$work/config.a" -ldl -lpthread -o "$work/check"
  "$work/check"
done
# Keep the C++ slot reader as a reference for the same boundary cases.
for suite in ota ota_receiver; do
  g++ -std=c++11 -Wall -Wextra -Werror -I include "test/test_$suite.cpp" -o "$work/check"
  "$work/check"
done
for suite in rs_runtime network_mode ota ota_receiver; do
  g++ -std=c++11 -Wall -Wextra -Werror -DLH_RUST_CONFIG -I include \
    -I "$HOME/Arduino/libraries/ArduinoJson/src" "test/test_$suite.cpp" \
    "$work/config.a" -ldl -lpthread -o "$work/check"
  "$work/check"
done
for target in ESP32 ESP32C3 ESP32S3 ESP32C6 XIAO_ESP32S3; do
  flags=(-DCONFIG_IDF_TARGET_"$target")
  if [[ $target == XIAO_ESP32S3 ]]; then flags=(-DCONFIG_IDF_TARGET_ESP32S3 -DARDUINO_XIAO_ESP32S3); fi
  g++ -std=c++11 -Wall -Wextra -Werror -DLH_RUST_CONFIG "${flags[@]}" -I include \
    test/test_ota_targets.cpp "$work/config.a" -ldl -lpthread -o "$work/check"
  "$work/check"
done
g++ -std=c++17 -Wall -Wextra -Werror -I firmware/idf/main \
  test/test_idf_text.cpp "$work/config.a" -ldl -lpthread -o "$work/idf_text"
"$work/idf_text"
for suite in portal_dns wifi_radio network api; do
  rustc +esp --edition 2021 --test "firmware/rust/src/$suite.rs" -o "$work/$suite"
  "$work/$suite"
done
for suite in http store; do
  rustc +esp --edition 2021 --test "test/test_rs_$suite.rs" -o "$work/$suite"
  "$work/$suite"
done
rustc +esp --edition 2021 --crate-type staticlib -O firmware/rust/src/http.rs -o "$work/http.a"
g++ -std=c++17 -Wall -Wextra -Werror -I test/fakes -I include -I firmware \
  test/test_http_socket.cpp "$work/http.a" -ldl -lpthread -o "$work/socket"
"$work/socket"
python3 test/native_routes.py > "$work/native_bindings.h"
printf '#[path="%s/firmware/rust/src/http.rs"] mod http;\n#[path="%s/firmware/rust/src/api.rs"] mod api;\n' "$PWD" "$PWD" > "$work/router.rs"
rustc +esp --edition 2021 --crate-type staticlib -O "$work/router.rs" -o "$work/router.a"
g++ -std=c++17 -Wall -Wextra -Werror -DLH_NATIVE_ROUTES -I "$work" -I test/fakes -I include -I firmware \
  test/test_http_socket.cpp "$work/router.a" -ldl -lpthread -o "$work/native_socket"
"$work/native_socket"
rustc +esp --edition 2021 --crate-type staticlib -O firmware/rust/src/scan.rs -o "$work/scan.a"
for variant in native rust; do
  flags=()
  if [[ $variant == rust ]]; then flags=(-DLH_RUST_SCAN); fi
  g++ -std=c++11 -Wall -Wextra -Werror "${flags[@]}" -I test/fakes -I include \
    -I "$HOME/Arduino/libraries/ArduinoJson/src" test/test_scan.cpp "$work/scan.a" \
    -ldl -lpthread -o "$work/scan"
  "$work/scan"
done

printf '#[path="%s/firmware/rust/src/link.rs"] mod link;\n#[path="%s/firmware/rust/src/host.rs"] mod host;\n' "$PWD" "$PWD" > "$work/host.rs"
rustc +esp --edition 2021 --crate-type staticlib -O "$work/host.rs" -o "$work/host.a"
g++ -std=c++17 -Wall -Wextra -Werror -I firmware test/test_gatt_host.cpp "$work/host.a" -ldl -lpthread -o "$work/gatt"
"$work/gatt"
