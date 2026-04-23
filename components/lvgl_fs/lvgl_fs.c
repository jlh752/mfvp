#include "lvgl_fs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include "storage.h"

#include "esp_log.h"

static const char *TAG = "lv_fs";

typedef struct {
    FILE *fp;
} lvgl_file_t;

typedef struct {
    DIR *dir;
} lvgl_dir_t;

void *fs_open(lv_fs_drv_t *drv, const char *path, lv_fs_mode_t mode)
{
    LV_UNUSED(drv);
    char full_path[256];
    snprintf(full_path, sizeof(full_path), "%s%s", LVGL_FS_SD_MOUNT_POINT, path);

    const char *flags = "";

    if (mode == LV_FS_MODE_WR) {
        flags = "wb";
    } else if (mode == LV_FS_MODE_RD) {
        flags = "rb";
    } else if (mode == (LV_FS_MODE_WR | LV_FS_MODE_RD)) {
        flags = "rb+"; 
    }

    ESP_LOGI(TAG, "open: %s -> %s with mode %s", path, full_path, flags);

    FILE *fp = fopen(full_path, flags);
    
    if (!fp && mode == (LV_FS_MODE_WR | LV_FS_MODE_RD)) {
        fp = fopen(full_path, "wb+");
    }

    if (!fp) {
        ESP_LOGE(TAG, "fopen failed: %s (Check if SD is mounted or path is correct)", full_path);
        return NULL;
    }

    lvgl_file_t *file = malloc(sizeof(lvgl_file_t));
    file->fp = fp;
    return file;
}

lv_fs_res_t fs_read(lv_fs_drv_t *drv, void *file_p,
                           void *buf, uint32_t btr, uint32_t *br)
{
    LV_UNUSED(drv);
    lvgl_file_t *file = file_p;

    *br = fread(buf, 1, btr, file->fp);
    return LV_FS_RES_OK;
}

lv_fs_res_t fs_write(lv_fs_drv_t *drv, void *file_p, const void *buf, uint32_t btw, uint32_t *bw){
    LV_UNUSED(drv);
    lvgl_file_t *file = file_p;
    *bw = fwrite(buf, 1, btw, file->fp);
    return LV_FS_RES_OK;
}

lv_fs_res_t fs_seek(lv_fs_drv_t *drv, void *file_p,
                           uint32_t pos, lv_fs_whence_t whence)
{
    LV_UNUSED(drv);
    lvgl_file_t *file = file_p;

    int origin = SEEK_SET;
    if (whence == LV_FS_SEEK_CUR) origin = SEEK_CUR;
    else if (whence == LV_FS_SEEK_END) origin = SEEK_END;

    fseek(file->fp, pos, origin);
    return LV_FS_RES_OK;
}

lv_fs_res_t fs_tell(lv_fs_drv_t *drv, void *file_p, uint32_t *pos)
{
    LV_UNUSED(drv);
    lvgl_file_t *file = file_p;

    *pos = ftell(file->fp);
    return LV_FS_RES_OK;
}

lv_fs_res_t fs_close(lv_fs_drv_t *drv, void *file_p)
{
    LV_UNUSED(drv);
    lvgl_file_t *file = file_p;

    fclose(file->fp);
    free(file);
    return LV_FS_RES_OK;
}

bool lvgl_fs_stat(const char *path, uint32_t *size)
{
    char full_path[256];
    snprintf(full_path, sizeof(full_path), "%s%s",
             LVGL_FS_SD_MOUNT_POINT, path);

    struct stat st;
    if (stat(full_path, &st) != 0) {
        ESP_LOGE(TAG, "stat failed: %s", full_path);
        return false;
    }

    if (size) {
        *size = st.st_size;
    }

    return true;
}

uint32_t lvgl_fs_size(const char *path)
{
    uint32_t size = 0;
    if (!lvgl_fs_stat(path, &size)) {
        return 0;
    }
    return size;
}

bool lvgl_fs_read_file(const char *path, uint8_t **out_buf, size_t *out_size)
{
    lv_fs_file_t file;
    lv_fs_res_t res;
    uint32_t size = 0;
    res = lv_fs_open(&file, path, LV_FS_MODE_RD);
    if (res != LV_FS_RES_OK) {
        ESP_LOGE(TAG, "lv_fs_open failed: %s", path);
        return false;
    }

    lv_fs_seek(&file, 0, LV_FS_SEEK_END);
    lv_fs_tell(&file, &size);
    lv_fs_seek(&file, 0, LV_FS_SEEK_SET);

    if (size == 0) {
        ESP_LOGE(TAG, "File empty: %s", path);
        lv_fs_close(&file);
        return false;
    }

    uint8_t *buf = malloc(size);
    if (!buf) {
        ESP_LOGE(TAG, "malloc failed (%lu bytes)", size);
        lv_fs_close(&file);
        return false;
    }

    uint32_t br = 0;
    res = lv_fs_read(&file, buf, size, &br);
    lv_fs_close(&file);

    if (res != LV_FS_RES_OK || br != size) {
        ESP_LOGE(TAG, "lv_fs_read failed (%lu/%lu)", br, size);
        free(buf);
        return false;
    }

    *out_buf = buf;
    *out_size = size;
    return true;
}

bool lvgl_fs_write_file(const char *path, const uint8_t *buf, size_t size)
{
    lv_fs_file_t file;
    lv_fs_res_t res;
    
    res = lv_fs_open(&file, path, LV_FS_MODE_WR);
    if (res != LV_FS_RES_OK) {
        ESP_LOGE(TAG, "lv_fs_open for write failed: %s", path);
        return false;
    }

    uint32_t bw = 0;
    res = lv_fs_write(&file, buf, (uint32_t)size, &bw);
    lv_fs_close(&file);

    if (res != LV_FS_RES_OK || bw != size) {
        ESP_LOGE(TAG, "lv_fs_write failed (%lu/%lu)", bw, size);
        return false;
    }

    return true;
}

void *fs_dir_open(lv_fs_drv_t *drv, const char *path)
{
    LV_UNUSED(drv);

    char full_path[256];
    snprintf(full_path, sizeof(full_path), "%s%s",
             LVGL_FS_SD_MOUNT_POINT, path);

    ESP_LOGI(TAG, "dir_open: %s -> %s", path, full_path);

    DIR *d = opendir(full_path);
    if (!d) {
        ESP_LOGE(TAG, "opendir failed: %s", full_path);
        return NULL;
    }

    lvgl_dir_t *dir = malloc(sizeof(lvgl_dir_t));
    dir->dir = d;
    return dir;
}

lv_fs_res_t fs_dir_read(lv_fs_drv_t *drv, void *rddir_p, char *fn)
{
    LV_UNUSED(drv);
    lvgl_dir_t *dir = rddir_p;

    struct dirent *ent = readdir(dir->dir);
    if (!ent) {
        fn[0] = '\0';
        return LV_FS_RES_OK;
    }

    strcpy(fn, ent->d_name);
    return LV_FS_RES_OK;
}

lv_fs_res_t fs_dir_close(lv_fs_drv_t *drv, void *rddir_p)
{
    LV_UNUSED(drv);
    lvgl_dir_t *dir = rddir_p;

    closedir(dir->dir);
    free(dir);
    return LV_FS_RES_OK;
}

void lvgl_fs_register(char letter)
{
    static lv_fs_drv_t drv;

    lv_fs_drv_init(&drv);

    drv.letter        = letter;
    drv.open_cb       = fs_open;
    drv.read_cb       = fs_read;
    drv.write_cb      = fs_write;
    drv.seek_cb       = fs_seek;
    drv.tell_cb       = fs_tell;
    drv.close_cb      = fs_close;
    drv.dir_open_cb   = fs_dir_open;
    drv.dir_read_cb   = fs_dir_read;
    drv.dir_close_cb  = fs_dir_close;

    lv_fs_drv_register(&drv);
    ESP_LOGI(TAG, "LVGL FS registered as %c:/", letter);
}