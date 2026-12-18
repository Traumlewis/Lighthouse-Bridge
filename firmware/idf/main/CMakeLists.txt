set(root "${CMAKE_CURRENT_LIST_DIR}/../../..")
idf_component_register(SRCS "app.cpp" "../../rs_platform.cpp"
    INCLUDE_DIRS "." "../.." "${root}/include" "${root}/src" "${LH_GENERATED}"
    REQUIRES mbedtls bt esp_wifi nvs_flash esp_timer app_update driver esp_netif esp_event esp_partition)
target_compile_definitions(${COMPONENT_LIB} PRIVATE LH_NATIVE_IDF LH_SDK_BLE LH_RUST_CONFIG LH_RUST_STATUS LH_RUST_HTTP LH_RUST_SCAN LH_FIRMWARE_VERSION="${LH_VERSION}")
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-error=unused-function)
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=esp_wifi_init" "${LH_RUST_LIB}")
if(LH_PROFILE_DEFINE)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE ${LH_PROFILE_DEFINE})
endif()
