#include <stdio.h>
#include "esp_partition.h"
#include "esp_err.h"
#include "kana_c.h"

static kana_workspace_t workspace;
static kana_reader_t reader;

void app_main(void) {
    const esp_partition_t *part=esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "dict");
    if(!part){puts("dict partition missing");return;}
    const void *blob=NULL;
    esp_partition_mmap_handle_t handle;
    esp_err_t err=esp_partition_mmap(part,0,part->size,
                          ESP_PARTITION_MMAP_DATA,&blob,&handle);
    if(err!=ESP_OK){printf("mmap: %s\n",esp_err_to_name(err));return;}
    int rc=kana_open(&reader,blob,part->size);
    if(rc==0){
        char out[1024];
        rc=kana_koyori_prepare(&reader,&workspace,"今日は東京へ出張します。",out,sizeof out);
        if(rc>=0)printf("kana: %s (status=%d)\n",out,rc);
    }
    if(rc<0)printf("kana error: %d\n",rc);
    esp_partition_munmap(handle);
}
