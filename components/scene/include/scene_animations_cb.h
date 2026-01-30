#include "stdint.h"

void anim_opa_cb(void* var, int32_t v);
void anim_scale_cb(void* var, int32_t v);
void anim_recolor_flash_cb(void *var, int32_t v);
void anim_shake_cb(void *var, int32_t v);

void anim_del_async_cb(lv_anim_t *a);