/* Kana-C Mini device benchmark. Prints one tab-separated record per corpus
 * line so that run.py can compare every output with the host build.
 * R  index  status  bytes  first_us  median_us  output */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_cpu.h"
#include "esp_heap_caps.h"
#include "esp_partition.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "kana_c.h"

#define REPEAT 3
#define STACK_BYTES 16384
static const unsigned modes[] = {0, KANA_SPOKEN | KANA_EXPAND_LONG,
                                 KANA_SPOKEN | KANA_KEEP_ASCII};
extern const char corpus_start[] asm("_binary_corpus_txt_start");
static kana_workspace_t workspace;
static kana_reader_t reader;
static char input[1024], output[2048];

static int compare_u32(const void *a, const void *b) {
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return (x > y) - (x < y);
}

static void bench(void *arg) {
    (void)arg;
    unsigned idle = uxTaskGetStackHighWaterMark(NULL);
    const esp_partition_t *part = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "dict");
    const void *blob = NULL;
    esp_partition_mmap_handle_t map;
    size_t before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!part || esp_partition_mmap(part, 0, part->size, ESP_PARTITION_MMAP_DATA,
                                    &blob, &map) != ESP_OK) {
        puts("E\tmmap");
        vTaskDelete(NULL);
    }
    size_t mapped = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    const unsigned mhz = esp_rom_get_cpu_ticks_per_us();
    int64_t t0 = esp_timer_get_time();
    int rc = kana_open(&reader, blob, part->size);
    int64_t t1 = esp_timer_get_time();
    printf("I\ttarget=" CONFIG_IDF_TARGET "\tmhz=%u\topen=%d\topen_us=%lld\tworkspace=%u\treader=%u\tmmap_heap=%u\n", mhz, rc,
           (long long)(t1 - t0), (unsigned)sizeof workspace, (unsigned)sizeof reader,
           (unsigned)(before - mapped));
    for (unsigned m = 0; rc == 0 && m < sizeof modes / sizeof *modes; m++) {
        printf("M\t%u\n", modes[m]);
        const char *p = corpus_start;
        for (unsigned line = 0; *p; line++) {
            size_t n = strcspn(p, "\n");
            uint32_t cycles[REPEAT], first = 0;
            int status = 0;
            memcpy(input, p, n);
            input[n] = 0;
            for (int i = 0; i < REPEAT; i++) {
                uint32_t c = esp_cpu_get_cycle_count();
                status = kana_convert(&reader, &workspace, input, output, sizeof output, modes[m]);
                cycles[i] = esp_cpu_get_cycle_count() - c;
                if (!i) first = cycles[0];
            }
            qsort(cycles, REPEAT, sizeof *cycles, compare_u32);
            printf("R\t%u\t%d\t%u\t%u\t%u\t%s\n", line, status, (unsigned)n,
                   (unsigned)(first / mhz), (unsigned)(cycles[REPEAT / 2] / mhz), output);
            p += n + (p[n] == '\n');
            vTaskDelay(1);
        }
    }
    /* printf runs on this stack too, so this is an upper bound for the library. */
    printf("S\tidle_free=%u\tmin_free=%u\n", idle, (unsigned)uxTaskGetStackHighWaterMark(NULL));
    puts("DONE");
    fflush(stdout);
    vTaskDelete(NULL);
}

/* Peak stack of kana_convert alone: a task that does nothing else. */
static TaskHandle_t waiter;
static void stack_probe(void *arg) {
    (void)arg;
    if (reader.ready)
        for (const char *p = corpus_start; *p;) {
            size_t n = strcspn(p, "\n");
            memcpy(input, p, n);
            input[n] = 0;
            for (unsigned m = 0; m < sizeof modes / sizeof *modes; m++)
                kana_convert(&reader, &workspace, input, output, sizeof output, modes[m]);
            p += n + (p[n] == '\n');
        }
    xTaskNotify(waiter, STACK_BYTES - uxTaskGetStackHighWaterMark(NULL), eSetValueWithOverwrite);
    vTaskDelete(NULL);
}

void app_main(void) {
    uint32_t used = 0, empty = 0;
    waiter = xTaskGetCurrentTaskHandle();
    vTaskDelay(pdMS_TO_TICKS(1500));
    puts("\nBEGIN");
    xTaskCreatePinnedToCore(stack_probe, "empty", STACK_BYTES, NULL, 5, NULL, 1);
    xTaskNotifyWait(0, 0, &empty, portMAX_DELAY);
    const esp_partition_t *part = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "dict");
    const void *blob;
    esp_partition_mmap_handle_t map;
    if (part && esp_partition_mmap(part, 0, part->size, ESP_PARTITION_MMAP_DATA, &blob, &map) == ESP_OK) {
        if (kana_open(&reader, blob, part->size) == 0) {
            xTaskCreatePinnedToCore(stack_probe, "stack", STACK_BYTES, NULL, 5, NULL, 1);
            xTaskNotifyWait(0, 0, &used, portMAX_DELAY);
        }
        reader.ready = 0;
        esp_partition_munmap(map);
    }
    printf("K\tconvert_task_stack=%u\tempty_task_stack=%u\n", (unsigned)used, (unsigned)empty);
    xTaskCreatePinnedToCore(bench, "bench", STACK_BYTES, NULL, 5, NULL, 1);
}
