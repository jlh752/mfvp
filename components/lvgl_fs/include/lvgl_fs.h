#pragma once

#include "lvgl.h"
#include <stdint.h>
#include <stdbool.h>

void *fs_open(lv_fs_drv_t *drv, const char *path, lv_fs_mode_t mode);
lv_fs_res_t fs_read(lv_fs_drv_t *drv, void *file_p, void *buf, uint32_t btr, uint32_t *br);
lv_fs_res_t fs_write(lv_fs_drv_t *drv, void *file_p, const void *buf, uint32_t btw, uint32_t *bw);
lv_fs_res_t fs_seek(lv_fs_drv_t *drv, void *file_p, uint32_t pos, lv_fs_whence_t whence);
lv_fs_res_t fs_tell(lv_fs_drv_t *drv, void *file_p, uint32_t *pos);
lv_fs_res_t fs_close(lv_fs_drv_t *drv, void *file_p);
bool lvgl_fs_stat(const char *path, uint32_t *size);
uint32_t lvgl_fs_size(const char *path);
bool lvgl_fs_read_file(const char *path, uint8_t **out_buf, size_t *out_size);
bool lvgl_fs_write_file(const char *path, const uint8_t *buf, size_t size);

void *fs_dir_open(lv_fs_drv_t *drv, const char *path);
lv_fs_res_t fs_dir_read(lv_fs_drv_t *drv, void *rddir_p, char *fn);
lv_fs_res_t fs_dir_close(lv_fs_drv_t *drv, void *rddir_p);

void lvgl_fs_register(char letter);
