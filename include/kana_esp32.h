/* Dictionary in a flash partition of any ESP32, for ESP-IDF 5 and Arduino 3. */
#ifndef KANA_ESP32_H
#define KANA_ESP32_H
#include <esp_partition.h>
#include "kana_c.h"

/* Maps the data partition with this label and opens the dictionary in it.
 * The mapping stays, because the reader keeps using it: call this once. */
static inline int kana_open_partition(kana_reader_t *reader, const char *label) {
    const esp_partition_t *p = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, label);
    const void *blob;
    esp_partition_mmap_handle_t map;
    int rc;
    if (!p || esp_partition_mmap(p, 0, p->size, ESP_PARTITION_MMAP_DATA, &blob, &map) != ESP_OK)
        return KANA_EDICT;
    rc = kana_open(reader, blob, p->size);
    if (rc != KANA_OK) esp_partition_munmap(map);
    return rc;
}
#endif
