# The engine of Koyori-TTS Nano without its Arduino wrapper (KoyoriNano.cpp).
# The project's CMakeLists.txt downloads the sources.
idf_build_get_property(build_dir BUILD_DIR)
set(src "${build_dir}/koyori-src/src")
idf_component_register(SRCS "${src}/koyori.cpp" "${src}/KoyoriVoice.cpp" "${src}/frontend/reading.cpp"
                       INCLUDE_DIRS "${src}" PRIV_INCLUDE_DIRS "." PRIV_REQUIRES esp_timer esp-dsp)
target_compile_definitions(${COMPONENT_LIB} PRIVATE KOYORI_ESP_DSP)
target_compile_options(${COMPONENT_LIB} PRIVATE -O3 -ffp-contract=fast -w)
