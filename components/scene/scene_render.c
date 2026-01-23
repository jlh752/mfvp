#include "stdbool.h"
#include "stdint.h"
#include "lvgl.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"

#include "scene_internal.h"
#include "scene_types.h"
#include "scene_render.h"
#include "scene_entities.h"
#include "scene_pathfinding.h"
#include "sprite_manager.h"
#include "game_state.h"
#include "datafiles.h"
#include "lvgl_port.h"

#define TRANSITION_TIME_MS 500
#define DISPLAY_HOR_RES 480
#define DISPLAY_VER_RES 320

#define CLICKABLE_MARGIN 4//extra click area for clickable entities

static const char *TAG = "scene_render";

static void clear_styles(lv_obj_t* obj);
static lv_obj_t* create_layer(lv_obj_t* screen);
static int entity_y_comparator(const void *a, const void *b);
static void transition_midway_callback(lv_anim_t * a);
static void transition_finished_callback();
static void anim_opa_cb(void * var, int32_t v);
static void entity_click_cb(lv_event_t *e);

static lv_obj_t * heap_label;
static lv_timer_t * heap_timer;
static uint32_t last_heap = 0;
static void heap_update_timer_cb(lv_timer_t * timer);
static void init_heap_label();
static void play_spawn_fx(ui_slot_t* ent_ui, game_entity_t* ent);

static void update_z_order(void);
static void entity_update_graphics(game_entity_t* ent, ui_slot_t* ent_ui, uint32_t current_msec);
static void create_ui_for_entity(int slot_idx, game_entity_t* ent);

static void start_animation(ui_slot_t* u_slot, entity_animation_t animation, int16_t duration);

void scene_render_init(){
    lv_obj_t* screen = lv_scr_act();
    clear_styles(screen);
    lv_obj_set_size(screen, DISPLAY_HOR_RES, DISPLAY_VER_RES);
    lv_obj_set_style_bg_color(screen, lv_color_black(), 0);

    scene.bg_layer = create_layer(screen);
    scene.bg_canvas = lv_canvas_create(scene.bg_layer);
    lv_obj_add_flag(scene.bg_layer, LV_OBJ_FLAG_CLICKABLE);

    scene.entities_back_layer = create_layer(screen);
    scene.entities_layer = create_layer(screen);
    scene.entities_front_layer = create_layer(screen);
    scene.game_objects = create_layer(screen);
    scene.fg_layer = create_layer(screen);
    scene.ui_layer = create_layer(screen);
    
    scene.transition_layer = create_layer(screen);
    lv_obj_set_style_bg_color(scene.transition_layer, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(scene.transition_layer, 0, 0);

    init_heap_label();
}

bool should_run_graphics_update(){
    return scene.scene_state != SCENE_STATE_TRANSITION 
          && (game_state_get() == GAME_STATE_RUNNING || game_state_get() == GAME_STATE_CUTSCENE);
}

//respond to changes in the game objects by manipulating the graphics objects
void scene_render_update(int32_t current_msec){
    for (int i = 0; i < MAX_ENTITIES; i++) {
        game_entity_t* ent = &scene.entities[i];
        ui_slot_t* ent_ui = &scene.ui_registry[i];
        if(ent->active){
            //cleanup old
            if(ent_ui->instance_id != ent->instance_id && ent_ui->instance_id != 0){
                if(ent_ui->graphics_obj != NULL){
                    lv_obj_del(ent_ui->graphics_obj);
                    ent_ui->graphics_obj = NULL;
                }

                if(ent_ui->asset_ptr) { 
                    sprite_free(ent_ui->asset_ptr);
                    ent_ui->asset_ptr = NULL;
                }
                ent_ui->instance_id = 0;
            }
            
            //new
            if (ent->active && ent_ui->graphics_obj == NULL) {
                create_ui_for_entity(i, ent);
            }else{
                entity_update_graphics(ent, ent_ui, current_msec);
            }
        } else{
            //cleanup removed
            if (ent_ui->graphics_obj != NULL) {
                lv_obj_del(ent_ui->graphics_obj);
                ent_ui->graphics_obj = NULL;

                if(ent_ui->asset_ptr) { 
                    sprite_free(ent_ui->asset_ptr);
                    ent_ui->asset_ptr = NULL;
                }
                ent_ui->instance_id = 0;
            }
        }
    }

    if(scene.need_rerun_zorder) {
        update_z_order(); 
        scene.need_rerun_zorder = false;
    }
}

static void clear_styles(lv_obj_t* obj){
    //lv_obj_remove_style_all(obj);
    lv_obj_set_style_bg_opa(obj,0,0);
    lv_obj_set_style_pad_left(obj,0,0);
    lv_obj_set_style_pad_right(obj,0,0);
    lv_obj_set_style_pad_top(obj,0,0);
    lv_obj_set_style_pad_bottom(obj,0,0);
    lv_obj_set_style_border_width(obj,0,0);
    lv_obj_set_style_outline_width(obj,0,0);
}

void populate_environment_graphics(){

    scene.scene_tiles = sprite_get_asset(scene.scene_data.src_info.tile_src);

    int16_t* tile_count = scene.scene_data.dimensions;
    int8_t* tile_dims = scene.scene_data.src_info.tile_dimensions;

    uint16_t bg_w = tile_count[0] * tile_dims[0];
    uint16_t bg_h = tile_count[1] * tile_dims[1];
    size_t buffer_size = bg_w * bg_h * (sizeof(lv_color_t) + 1);//+1 fpr alpha
    if (scene.bg_canvas_buf == NULL) {
        scene.bg_canvas_buf = heap_caps_malloc(buffer_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }

    lv_canvas_set_buffer(scene.bg_canvas, scene.bg_canvas_buf,
        bg_w, bg_h,
        LV_IMG_CF_TRUE_COLOR_ALPHA);
    lv_obj_set_size(scene.bg_canvas, bg_w, bg_h);
    lv_canvas_fill_bg(scene.bg_canvas, lv_palette_main(LV_PALETTE_GREY), LV_OPA_COVER);

    for (int i = 0; i < scene.scene_data.bg_tile_count; i++) {
        int x = i % tile_count[0];
        int y = i / tile_count[0];
        int tile_idx = scene.scene_data.bg_tiles[i];

        if (tile_idx > 0) {
            canvas_blit_tile(
                scene.bg_canvas,
                scene.scene_tiles,
                tile_dims[0],
                tile_dims[1],
                tile_idx - 1,
                x * tile_dims[0],
                y * tile_dims[1]
            );
        }
    }
    lv_obj_invalidate(scene.bg_canvas);

    for (int i = 0; i < scene.scene_data.fg_tile_count; i++) {
        int x = i % tile_count[0];
        int y = i / tile_count[0];
        int tile_idx = scene.scene_data.fg_tiles[i];
        if (tile_idx > 0) {
            lv_obj_t* t = sprite_create_tile(scene.fg_layer, scene.scene_tiles, 
                tile_dims[0], tile_dims[1], tile_idx - 1);
            lv_obj_set_pos(t, x * tile_dims[0], y * tile_dims[1]);
        }
    }
}

static void entity_click_cb(lv_event_t *e)
{
    uint16_t *instance_id = lv_event_get_user_data(e);
    ESP_LOGI(TAG, "CLICK entity %d", *instance_id);
    if (!instance_id) return;

    event_t ev = {
        .type = EVENT_TYPE_ENTITY_CLICK
    };

    ev.data.ui.target = *instance_id;
    //ev.data.ui.value = 0; // optional (button, tile index, etc.)

    event_bus_post(&ev);
}

static void create_ui_for_entity(int slot_idx, game_entity_t* ent) {
    ui_slot_t* u_slot = &scene.ui_registry[slot_idx];

    if (u_slot->graphics_obj) {
        lv_obj_del(u_slot->graphics_obj);
        u_slot->graphics_obj = NULL;
    }

    u_slot->is_animating_pos = false;
    u_slot->asset_ptr = sprite_get_asset(ent->def->src_info.tile_src);
    if (!u_slot->asset_ptr) return;

    u_slot->graphics_obj = sprite_create_tile(
        scene.entities_layer, 
        u_slot->asset_ptr,
        ent->def->src_info.tile_dimensions[0],
        ent->def->src_info.tile_dimensions[1],
        0
    );
    u_slot->instance_id = ent->instance_id;
    
    lv_obj_clear_flag(u_slot->graphics_obj, LV_OBJ_FLAG_SCROLLABLE);
    if(ent->def->has_click){
        ESP_LOGI(TAG, "Bind click for entity %s in slot %d", ent->def->name, slot_idx);
        lv_obj_set_ext_click_area(u_slot->graphics_obj, CLICKABLE_MARGIN);
        lv_obj_add_event_cb(u_slot->graphics_obj, entity_click_cb, LV_EVENT_CLICKED, &ent->instance_id);
        lv_obj_add_flag(u_slot->graphics_obj, LV_OBJ_FLAG_CLICKABLE);
    }else{
        lv_obj_clear_flag(u_slot->graphics_obj, LV_OBJ_FLAG_CLICKABLE);
    }

    lv_obj_set_pos(u_slot->graphics_obj, (int16_t)ent->x, (int16_t)ent->y);

    start_animation(u_slot, ent->def->passive_animation, 0);

    if(ent->should_broadcast_spawn){
        play_spawn_fx(u_slot, ent);
        ent->should_broadcast_spawn = false;
    }
    
    ESP_LOGI(TAG, "Spawned UI for entity %s in slot %d", ent->def->name, slot_idx);
}

static void anim_shake_cb(void *var, int32_t v)
{
    /* v is delta X from the original position */
    lv_obj_t *obj = var;
    lv_coord_t x = lv_obj_get_x(obj);
    lv_coord_t y = lv_obj_get_y(obj);
    lv_obj_set_pos(obj, x + v, y);
}

static void anim_recolor_flash_cb(void *var, int32_t v)
{
    /* v = opacity (0..255) */
    lv_obj_set_style_img_recolor_opa(var, v, LV_PART_MAIN);
}

static void start_damage_flash(ui_slot_t *u_slot, int16_t duration)
{
    if (!u_slot || !u_slot->graphics_obj)
        return;

    /* Default duration if not specified */
    if (duration <= 0)
        duration = 120;

    /* Force red tint */
    lv_obj_set_style_img_recolor(
        u_slot->graphics_obj,
        lv_color_hex(0xFF0000),
        LV_PART_MAIN
    );

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, u_slot->graphics_obj);
    lv_anim_set_exec_cb(&a, anim_recolor_flash_cb);

    /* Flash in then out */
    lv_anim_set_values(&a, 0, 180);
    lv_anim_set_time(&a, duration);
    lv_anim_set_playback_time(&a, duration);

    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);

    lv_anim_start(&a);
}
static void start_animation(ui_slot_t* u_slot, entity_animation_t animation, int16_t duration){//0 = infinite
    if (!u_slot || !u_slot->graphics_obj)
        return;
ESP_LOGI(TAG, "start_animation %d", animation);
    /* Kill any existing animations on this object */
    lv_anim_del(u_slot->graphics_obj, NULL);

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, u_slot->graphics_obj);

    uint32_t repeat_count = (duration == 0)
        ? LV_ANIM_REPEAT_INFINITE
        : 1;

    lv_anim_set_repeat_count(&a, repeat_count);

    /* Default timing if caller passes 0 */
    if (duration <= 0)
        duration = 600;

    switch(animation) {

        case ANIMATION_PULSE:
            start_damage_flash(u_slot, 0);
            //anim_scale_cb
            break;

        case ANIMATION_SHAKE:
            
            break;

        default:
            /* No animation */
            lv_anim_del(u_slot->graphics_obj, NULL);
            lv_obj_set_style_img_recolor_opa(u_slot->graphics_obj, 0, LV_PART_MAIN);
            break;
    }
}

static void entity_update_graphics(game_entity_t* ent, ui_slot_t* ent_ui, uint32_t current_msec){
    if (!ent_ui || !ent_ui->graphics_obj) return;

    //allow lvgl animations to control positioning sometimes
    if(!ent_ui->is_animating_pos){
        int16_t offset_y = scene.scene_data.src_info.tile_dimensions[1] - ent->def->src_info.tile_dimensions[1];
        int16_t offset_x = (scene.scene_data.src_info.tile_dimensions[0] - ent->def->src_info.tile_dimensions[0]) / 2;
        lv_obj_set_pos(ent_ui->graphics_obj, (int16_t)ent->x + offset_x, (int16_t)ent->y + offset_y);
    }

    //using manual animation rather than lv_animimg due to tiling
    bool valid_animation = ent->current_animation && ent->current_animation->animation_speed != 0;
    if(valid_animation && ent->next_frame_ms < current_msec){
        void* img_src = (void*)lv_img_get_src(ent_ui->graphics_obj);
        ent->current_frame_idx = (ent->current_frame_idx+1) % ent->current_animation->frame_count;
        sprite_set_tile_index(ent_ui->graphics_obj, img_src,
            ent->def->src_info.tile_dimensions[0], ent->def->src_info.tile_dimensions[1],
            ent->current_animation->frames[ent->current_frame_idx]);
        ent->next_frame_ms = current_msec + 1000 / ent->current_animation->animation_speed;

        //de-active frame animation if only have 1 frame
        if(ent->current_animation->frame_count == 1)
            ent->current_animation->animation_speed = 0;
    }

    //hold actions
    if (ent->is_held && ent->owner) {
        ui_slot_t *pet_ui = find_entity_ui(ent->owner->instance_id);
        if (!pet_ui || !pet_ui->graphics_obj) return;

        int16_t px = lv_obj_get_x(pet_ui->graphics_obj);
        int16_t py = lv_obj_get_y(pet_ui->graphics_obj);
        int16_t pw = ent->owner->def->src_info.tile_dimensions[0];
        int16_t ph = ent->owner->def->src_info.tile_dimensions[1];

        int16_t ox = 0, oy = 0;
        lv_obj_t* target_layer = scene.entities_front_layer;
        switch (ent->owner->state) {
            case ENTITY_STATE_WALK_R:
                ox =  pw / 2;
                oy =  ph / 4;
                break;

            case ENTITY_STATE_WALK_L:
                ox = -pw / 2;
                oy =  ph / 4;
                break;

            case ENTITY_STATE_WALK_U:
                oy = -ph / 4;
                target_layer = scene.entities_back_layer;
                break;

            case ENTITY_STATE_WALK_D:
            default:
                oy =  ph / 2;
                break;
        }

        if (lv_obj_get_parent(ent_ui->graphics_obj) != target_layer) {
            lv_obj_set_parent(ent_ui->graphics_obj, target_layer);
        }
        if(!ent->was_prev_held){
            lv_obj_clear_flag(ent_ui->graphics_obj, LV_OBJ_FLAG_CLICKABLE);
            ent->was_prev_held = true;
        }

        lv_obj_set_pos(ent_ui->graphics_obj, px + ox, py + oy);
    }

    if (!ent->is_held && ent->was_prev_held){
        if (lv_obj_get_parent(ent_ui->graphics_obj) != scene.entities_layer){
            lv_obj_set_parent(ent_ui->graphics_obj, scene.entities_layer);
        }

        if(ent->def->has_click){
            lv_obj_add_flag(ent_ui->graphics_obj, LV_OBJ_FLAG_CLICKABLE);
        }
        ent->was_prev_held = false;
    }
}

void start_transition_animation(bool fade_out) {
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, scene.transition_layer);
    lv_anim_set_time(&a, TRANSITION_TIME_MS);
    lv_obj_move_foreground(scene.transition_layer);

    lv_obj_clear_flag(scene.transition_layer, LV_OBJ_FLAG_HIDDEN);
    if (fade_out) {
        lv_anim_set_values(&a, 0, 255);
        lv_anim_set_ready_cb(&a, transition_midway_callback); 
    } else {
        lv_anim_set_values(&a, 255, 0);
        lv_anim_set_ready_cb(&a, transition_finished_callback); 
    }
    
    lv_anim_set_exec_cb(&a, (lv_anim_exec_xcb_t)anim_opa_cb);
    lv_anim_start(&a);
}

static void transition_midway_callback(lv_anim_t * a) {
    for(int i = 1; i < MAX_ENTITIES; i++) {
        scene.entities[i].active = false;
    }

    scene_definition_t next_scene_data;
    memset(&next_scene_data, 0, sizeof(scene_definition_t));
    if (scene_load(scene.manifest.scenes[scene.transition_target_scene].src, &next_scene_data, &scene.manifest) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to load next scene!");
        return;
    }

    sprite_asset_t* next_tileset = sprite_get_asset(next_scene_data.src_info.tile_src);

    for(int i = 0; i < MAX_ENTITIES; i++) {
        if(scene.ui_registry[i].graphics_obj) {
            scene.ui_registry[i].graphics_obj = NULL;
            if(scene.ui_registry[i].asset_ptr) {
                sprite_free(scene.ui_registry[i].asset_ptr);
                scene.ui_registry[i].asset_ptr = NULL;
            }
            scene.ui_registry[i].instance_id = 0;
        }
    }

    lv_obj_clean(scene.fg_layer);
    lv_obj_clean(scene.entities_layer);

    if(scene.scene_tiles) sprite_free(scene.scene_tiles);

    if(scene.walkable_indexes){
        free(scene.walkable_indexes);
        scene.walkable_indexes = NULL;
        scene.walkable_count = 0;
    }

    scene_free(&scene.scene_data);

    scene.scene_data = next_scene_data;
    scene.scene_tiles = next_tileset;

    if (scene.bg_canvas_buf) {
        heap_caps_free(scene.bg_canvas_buf);
        scene.bg_canvas_buf = NULL;
    }

    scene.previous_scene = scene.current_scene;
    scene.current_scene = scene.transition_target_scene;

    populate_environment_graphics();
    
    //inform logic side
    event_bus_post(&(event_t){ .type = EVENT_TYPE_SCENE_TRANSITION_MIDWAY });
    
    start_transition_animation(false);
}

static const int32_t ANIM_PROPORTION_MAX = 1000;
static void throw_anim_exec_cb(void *var, int32_t v)
{
    throw_anim_ctx_t *ctx = (throw_anim_ctx_t *)var;

    float t = (float)v / ANIM_PROPORTION_MAX;

    int16_t x = ctx->start_x +
        (int16_t)((ctx->end_x - ctx->start_x) * t);

    int16_t y = ctx->start_y +
        (int16_t)((ctx->end_y - ctx->start_y) * t);

    // simple arc
    float arc = 1.0f - (2.0f * t - 1.0f) * (2.0f * t - 1.0f);
    y -= (int16_t)(arc * 12);

    lv_obj_set_pos(ctx->obj, x, y);
}
static void throw_anim_ready_cb(lv_anim_t *a)
{
    throw_anim_ctx_t *ctx = a->var;
    ui_slot_t * ui = (ui_slot_t *)a->user_data;
    game_entity_t *ent = find_entity(ui->instance_id);

    if (ent) {
        ent->x = ctx->end_x;
        ent->y = ctx->end_y;
    }

    ui->is_animating_pos = false;

    lv_mem_free(ctx);
}
void start_throw_animation(game_entity_t *item, ui_slot_t *ui, game_entity_t *owner)
{
    scene_definition_t *s = &scene.scene_data;

    int16_t tx, ty;
    if (!find_nearby_walkable_tile(owner, 2, 3, &tx, &ty))
        return;

    int16_t end_x = tx * s->src_info.tile_dimensions[0];
    int16_t end_y = ty * s->src_info.tile_dimensions[1];

    throw_anim_ctx_t *ctx = lv_mem_alloc(sizeof(*ctx));
    if (!ctx) return;

    ctx->obj = ui->graphics_obj;
    ctx->start_x = lv_obj_get_x(ui->graphics_obj);
    ctx->start_y = lv_obj_get_y(ui->graphics_obj);
    ctx->end_x = end_x;
    ctx->end_y = end_y;

    ui->is_animating_pos = true;

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, ctx);
    lv_anim_set_exec_cb(&a, throw_anim_exec_cb);
    lv_anim_set_ready_cb(&a, throw_anim_ready_cb);
    lv_anim_set_user_data(&a, ui);
    lv_anim_set_values(&a, 0, ANIM_PROPORTION_MAX);
    lv_anim_set_time(&a, 500);
    lv_anim_set_path_cb(&a, lv_anim_path_linear);
    lv_anim_start(&a);
}

static void transition_finished_callback(){
    scene.scene_state = SCENE_STATE_REGULAR;
    lv_obj_add_flag(scene.transition_layer, LV_OBJ_FLAG_HIDDEN);
    game_state_set(GAME_STATE_RUNNING);//reenable interactions
}

ui_slot_t* find_entity_ui(int16_t instance_id){
    for (size_t i = 0; i < MAX_ENTITIES; i++) {
        if(scene.ui_registry[i].instance_id == instance_id){
            return &scene.ui_registry[i];
        }
    }
    return NULL;
}

static lv_obj_t* create_layer(lv_obj_t* screen){
    lv_obj_t* layer = lv_obj_create(screen);
    clear_styles(layer);
    lv_obj_set_size(layer, LV_PCT(100), LV_PCT(100));
    lv_obj_clear_flag(layer, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(layer, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(layer, LV_OBJ_FLAG_GESTURE_BUBBLE);
    return layer;
}

static int entity_y_comparator(const void *a, const void *b) {
    game_entity_t ent_a = scene.entities[*(int*)a], ent_b = scene.entities[*(int*)b];
    float feet_a = ent_a.y + ent_a.def->src_info.tile_dimensions[1];
    float feet_b = ent_b.y + ent_b.def->src_info.tile_dimensions[1];

    if(feet_a == feet_b){
        if(ent_a.def->type != ent_b.def->type){
            if(ent_a.def->type == ENTITY_TYPE_PET)
                return 1;
            if(ent_a.def->type == ENTITY_TYPE_TOY)
                return 1;
            if(ent_a.def->type == ENTITY_TYPE_FRIEND)
                return 1;
        }
        return (ent_a.x < ent_b.x) ? -1 : (ent_a.x > ent_b.x);
    }
    return (feet_a < feet_b) ? -1 : (feet_a > feet_b);
}

static void update_z_order() {
    int sort_indices[MAX_ENTITIES];
    int count = 0;
    for(int i = 0; i < MAX_ENTITIES; i++) {
        if(scene.entities[i].active && scene.ui_registry[i].graphics_obj) {
            sort_indices[count++] = i;
        }
    }

    qsort(sort_indices, count, sizeof(int), entity_y_comparator);

    for(int i = 0; i < count; i++) {
        if(!scene.ui_registry[sort_indices[i]].is_animating_pos){
            lv_obj_move_to_index(scene.ui_registry[sort_indices[i]].graphics_obj, i);
        }
    }
}

static void anim_opa_cb(void * var, int32_t v)
{
    lv_obj_set_style_bg_opa((lv_obj_t *)var, (lv_opa_t)v, LV_PART_MAIN);
    lv_obj_set_style_border_opa((lv_obj_t *)var, (lv_opa_t)v, LV_PART_MAIN);
}
static void anim_scale_cb(void * var, int32_t v)
{
    lv_obj_set_style_transform_width((lv_obj_t *)var, v/2.0, LV_PART_MAIN);
    lv_obj_set_style_transform_height((lv_obj_t *)var, v/2.0, LV_PART_MAIN);
}
void play_move_fx(int16_t x, int16_t y)
{
    int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
    int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];
    
    lv_obj_t *fx = lv_obj_create(scene.fg_layer);
    clear_styles(fx);
    lv_obj_set_size(fx, tile_w, tile_h);
    lv_obj_set_pos(fx, x * tile_w, y * tile_h);
    
    lv_obj_set_style_bg_color(fx, lv_palette_main(LV_PALETTE_CYAN), 0);
    lv_obj_set_style_bg_opa(fx, LV_OPA_60, 0);
    lv_obj_set_style_border_width(fx, 2, 0);
    lv_obj_set_style_transform_pivot_x(fx, tile_w / 2, 0);
    lv_obj_set_style_transform_pivot_y(fx, tile_h / 2, 0);
    lv_obj_set_style_border_color(fx, lv_palette_lighten(LV_PALETTE_CYAN, 2), 0);
    lv_obj_set_style_radius(fx, LV_RADIUS_CIRCLE, 0); 
    lv_obj_clear_flag(fx, LV_OBJ_FLAG_CLICKABLE);

    lv_anim_t a_scale;
    lv_anim_init(&a_scale);
    lv_anim_set_var(&a_scale, fx);
    lv_anim_set_time(&a_scale, 300);
    lv_anim_set_values(&a_scale, 0, tile_w * 1.5);
    lv_anim_set_exec_cb(&a_scale, (lv_anim_exec_xcb_t)anim_scale_cb);
    lv_anim_set_path_cb(&a_scale, lv_anim_path_overshoot);
    lv_anim_set_ready_cb(&a_scale, lv_obj_del_anim_ready_cb);
    lv_anim_start(&a_scale);

    lv_anim_t a_fade;
    lv_anim_init(&a_fade);
    lv_anim_set_var(&a_fade, fx);
    lv_anim_set_time(&a_fade, 300); 
    lv_anim_set_values(&a_fade, LV_OPA_60, LV_OPA_0);
    lv_anim_set_exec_cb(&a_fade, (lv_anim_exec_xcb_t)anim_opa_cb);
    lv_anim_set_path_cb(&a_fade, lv_anim_path_ease_in);
    lv_anim_start(&a_fade);
}

static void spawn_fx_finished_cb(lv_anim_t * a) {
    ui_slot_t * slot = (ui_slot_t *)a->user_data;
    
    if (slot->graphics_obj) {
        lv_obj_set_parent(slot->graphics_obj, scene.entities_layer);
    }
    
    slot->is_animating_pos = false;
    scene.need_rerun_zorder = true;
}

void play_spawn_fx(ui_slot_t* ent_ui, game_entity_t* ent) {
    if (!ent || !ent_ui->graphics_obj) return;

    ent_ui->is_animating_pos = true;
    lv_obj_t* obj = ent_ui->graphics_obj;

    lv_obj_set_parent(obj, scene.ui_layer);

    int16_t w = ent->def->src_info.tile_dimensions[0];
    int16_t h = ent->def->src_info.tile_dimensions[1];

    int16_t start_x = (LV_HOR_RES / 2) - (w / 2);
    int16_t start_y = (LV_VER_RES / 2) - (h / 2);

    lv_obj_t* card = lv_obj_create(scene.ui_layer);
    lv_obj_set_size(card, LV_HOR_RES/4, 1.4*LV_HOR_RES/4);
    lv_obj_center(card);
    lv_obj_set_style_bg_color(card, lv_color_white(), 0);
    lv_obj_set_style_radius(card, 8, 0);
    lv_obj_set_style_border_width(card, 4, 0);
    lv_obj_set_style_border_color(card, lv_palette_main(LV_PALETTE_BLUE_GREY), 0);
    lv_obj_set_style_shadow_width(card, 20, 0);
    lv_obj_set_style_shadow_opa(card, LV_OPA_40, 0);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t* label = lv_label_create(card);
    lv_label_set_text(label, ent->def->name);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_20, 0);
    lv_obj_align(label, LV_ALIGN_BOTTOM_MID, 0, -10);

    lv_obj_set_size(obj, w, h);
    lv_obj_set_pos(obj, start_x, start_y);
    lv_obj_move_foreground(obj);

    uint32_t hold_time = 800;
    uint32_t move_time = 600;
    
    lv_anim_t a_card;
    lv_anim_init(&a_card);
    lv_anim_set_var(&a_card, card);
    lv_anim_set_delay(&a_card, hold_time);
    lv_anim_set_time(&a_card, 400);
    lv_anim_set_values(&a_card, LV_OPA_COVER, 0);
    lv_anim_set_exec_cb(&a_card, (lv_anim_exec_xcb_t)anim_opa_cb);
    lv_anim_set_ready_cb(&a_card, lv_obj_del_anim_ready_cb);
    lv_anim_start(&a_card);

    lv_anim_t a_x, a_y;
    lv_anim_init(&a_x);
    lv_anim_set_var(&a_x, obj);
    lv_anim_set_delay(&a_x, hold_time + 200);
    lv_anim_set_time(&a_x, move_time);
    lv_anim_set_values(&a_x, start_x, (int32_t)ent->x);
    lv_anim_set_exec_cb(&a_x, (lv_anim_exec_xcb_t)lv_obj_set_x);
    lv_anim_set_path_cb(&a_x, lv_anim_path_ease_in_out);
    lv_anim_start(&a_x);

    lv_anim_init(&a_y);
    lv_anim_set_var(&a_y, obj);
    lv_anim_set_user_data(&a_y, ent_ui);
    lv_anim_set_delay(&a_y, hold_time + 200);
    lv_anim_set_time(&a_y, move_time);
    lv_anim_set_values(&a_y, start_y, (int32_t)ent->y);
    lv_anim_set_exec_cb(&a_y, (lv_anim_exec_xcb_t)lv_obj_set_y);
    lv_anim_set_path_cb(&a_y, lv_anim_path_ease_in_out);
    lv_anim_set_ready_cb(&a_y, spawn_fx_finished_cb);
    lv_anim_start(&a_y);
}

static void init_heap_label(){
    heap_label = lv_label_create(scene.ui_layer);
    lv_obj_set_align(heap_label, LV_ALIGN_TOP_MID);
    lv_obj_set_pos(heap_label, 0, 0); 
    
    lv_obj_set_style_text_color(heap_label, lv_color_hex(0x00FF00), 0);
    lv_obj_set_style_bg_color(heap_label, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(heap_label, LV_OPA_50, 0);
    lv_obj_set_style_pad_all(heap_label, 2, 0);

    heap_timer = lv_timer_create(heap_update_timer_cb, 500, NULL);
}
static void heap_update_timer_cb(lv_timer_t * timer) {
    uint32_t current_heap = esp_get_free_heap_size();
    uint32_t free_internal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    
    if (current_heap < last_heap) {
        lv_obj_set_style_text_color(heap_label, lv_palette_main(LV_PALETTE_RED), 0);
    } else {
        lv_obj_set_style_text_color(heap_label, lv_palette_main(LV_PALETTE_GREEN), 0);
    }
    
    last_heap = current_heap;
    lv_label_set_text_fmt(heap_label, "Heap: %lu KB | I: %lu KB",
        current_heap / 1024, free_internal / 1024);
}