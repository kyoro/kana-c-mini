idf_component_register(SRCS "main.cpp" "console.cpp" "speech.cpp" "text_prep.cpp" "loudness.cpp" "usb_speaker.cpp"
                       PRIV_REQUIRES usb kana-c-mini koyori esp_driver_uart vfs esp_timer esp_partition)
# "idf.py flash" also writes the dictionary.
esptool_py_flash_to_partition(flash "dict" "${CMAKE_CURRENT_LIST_DIR}/../../../dictionaries/kana-228k.krd")
