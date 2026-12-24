get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
get_filename_component(kana_component "${root}" NAME)
idf_component_register(SRCS "main.c"
    REQUIRES ${kana_component} esp_partition esp_timer esp_app_format
    EMBED_TXTFILES "${root}/tests/corpus.txt")
