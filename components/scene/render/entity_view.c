#include "stdint.h"
#include "lvgl.h"
#include "esp_log.h"

#include "datafiles.h"
#include "scene_internal.h"
#include "scene_types.h"
#include "scene_render.h"
#include "scene_entities.h"

#define CLICKABLE_MARGIN 4//extra click area for clickable entities

static const char *TAG = "scene_entity_ui";
static void entity_click_cb(lv_event_t *e);
static void create_ui_for_entity(int slot_idx, game_entity_t* ent);
static void entity_update_graphics(game_entity_t* ent, ui_slot_t* ent_ui, uint32_t current_msec);
static void update_z_order();
static int entity_y_comparator(const void* a, const void* b);
static void update_pet_thought_bubble(game_entity_t *ent, ui_slot_t *ui);
static void destroy_thought_bubble(ui_slot_t* ui);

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
                ESP_LOGI("RENDER", "CREATE ENT %s", ent->def->name);
            }else{
                entity_update_graphics(ent, ent_ui, current_msec);
            }
        } else{
            //cleanup removed
            if (ent_ui->graphics_obj != NULL) {
            ESP_LOGI("CLEANUIP", "%s", ent->def->name);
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
}

#define BIN_THROW_DURATION 500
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
        //characters with 1 frame animations should not start with 0 speed to let them transition to new single frame states
        if(ent->current_animation->frame_count == 1)
            ent->current_animation->animation_speed = 0;
    }

    if(ent->bin.going_in_bin && !ent_ui->is_animating_pos){
        game_entity_t* bin = find_entity(ent->bin.target_instance_id);
        if(bin != NULL){
            play_entity_bin_fx(ent_ui, ent, BIN_THROW_DURATION, bin->x, bin->y);
            if(bin->def->has_click && bin->def->click.sound != INVALID_ID){
                event_t snd_ev = {.type = EVENT_TYPE_PLAY_SOUND};
                snd_ev.data.sound.sound_id = bin->def->click.sound;
                event_bus_post(&snd_ev);
                event_t led_ev = {.type = EVENT_TYPE_LED, .data.led.anim = LED_ANIM_PLASMA, .data.led.duration_ms = 2000};
                event_bus_post(&led_ev);
                event_t haptic_ev = {.type = EVENT_TYPE_HAPTIC, .data.haptic.effect1 = 107 };
                event_bus_post(&haptic_ev);
            }
        }
    }

    if(!ent->is_held && !ent_ui->is_animating_pos && ent->dirty_y)
        assign_entity_to_layer(ent_ui, ent->y);

    //hold actions
    if (ent->is_held && ent->owner) {
        ui_slot_t *pet_ui = find_entity_ui(ent->owner->instance_id);
        if (!pet_ui || !pet_ui->graphics_obj) return;

        int16_t px = lv_obj_get_x(pet_ui->graphics_obj);
        int16_t py = lv_obj_get_y(pet_ui->graphics_obj);
        int16_t pw = ent->owner->def->src_info.tile_dimensions[0];
        int16_t ph = ent->owner->def->src_info.tile_dimensions[1];

        int16_t ox = 0, oy = 0;
        int target_layer = pet_ui->current_row + 1;//hold infront;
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
                target_layer = pet_ui->current_row - 1;//hold behind
                break;

            case ENTITY_STATE_WALK_D:
            default:
                oy =  ph / 2;
                break;
        }
        if(target_layer < 0 || target_layer >= scene.entity_layer_count)
            target_layer = pet_ui->current_row;
        if (ent_ui->current_row != target_layer) {
           lv_obj_set_parent(ent_ui->graphics_obj, scene.entities_layers[target_layer]);
           ent_ui->current_row = target_layer;
        }

        if(!ent->was_prev_held){
            lv_obj_clear_flag(ent_ui->graphics_obj, LV_OBJ_FLAG_CLICKABLE);
            ent->was_prev_held = true;
        }

        lv_obj_set_pos(ent_ui->graphics_obj, px + ox, py + oy);
    }

    if (!ent->is_held && ent->was_prev_held){
        if(ent->def->has_click){
            lv_obj_add_flag(ent_ui->graphics_obj, LV_OBJ_FLAG_CLICKABLE);
        }
        ent->was_prev_held = false;
    }

    update_pet_thought_bubble(ent, ent_ui);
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

static void create_ui_for_entity(int slot_idx, game_entity_t* ent){
    ui_slot_t* u_slot = &scene.ui_registry[slot_idx];

    if (u_slot->graphics_obj) {
        lv_obj_del(u_slot->graphics_obj);
        u_slot->graphics_obj = NULL;
    }

    u_slot->is_animating_pos = false;
    u_slot->asset_ptr = sprite_get_asset(ent->def->src_info.tile_src);
    if (!u_slot->asset_ptr) return;

    u_slot->graphics_obj = sprite_create_tile(
        scene.entities_layers[0],
        u_slot->asset_ptr,
        ent->def->src_info.tile_dimensions[0],
        ent->def->src_info.tile_dimensions[1],
        ent->current_animation->frames[ent->current_frame_idx]
    );
    u_slot->instance_id = ent->instance_id;

    if(!ent->is_held && !u_slot->is_animating_pos)
        assign_entity_to_layer(u_slot, ent->y);
    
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
        play_entity_broadcast_fx(u_slot, ent);
        ent->should_broadcast_spawn = false;
    }
    
    ESP_LOGI(TAG, "Spawned UI for entity %s in slot %d", ent->def->name, slot_idx);
}

#define THOUGHT_BUBBLE_PADDING  8
static void update_pet_thought_bubble(game_entity_t *ent, ui_slot_t *ui){
    if (ent->def->type != ENTITY_TYPE_PET)
        return;

    if (ent->craving.phase == CRAVE_PHASE_NONE && ui->thought_bubble.obj) {
        destroy_thought_bubble(ui);
        return;
    }

    if (ent->craving.phase == CRAVE_PHASE_COMPLETE && ui->thought_bubble.id != INVALID_ID) {
        ui->thought_bubble.id = INVALID_ID;
        if (ui->thought_bubble.asset) {
            sprite_free(ui->thought_bubble.asset);
            ui->thought_bubble.asset = NULL;
        }

        lv_obj_clean(ui->thought_bubble.obj);
        ui->thought_bubble.asset = sprite_get_asset(scene.manifest.ui_src_info.tile_src);
        lv_obj_t *icon = sprite_create_tile(ui->thought_bubble.obj, ui->thought_bubble.asset,
            scene.manifest.ui_src_info.tile_dimensions[0], scene.manifest.ui_src_info.tile_dimensions[1],
            ASSET_SMILEY);
        lv_obj_center(icon);
        lv_obj_set_style_pad_all(icon, 0, 0);
        
        return;
    }

    if (ent->craving.phase == CRAVE_PHASE_CRAVING && (!ui->thought_bubble.obj || ui->thought_bubble.id != ent->craving.wanted_manifest_id)) {
        destroy_thought_bubble(ui);

        manifest_entity_t* wanted = NULL;
        for (size_t i = 0; i < scene.manifest.entity_count; i++) {
            if (scene.manifest.entities[i].id == ent->craving.wanted_manifest_id) {
                wanted = &scene.manifest.entities[i];
                break;
            }
        }
        if(wanted == NULL){
            return;
        }

        lv_obj_t *bubble = lv_obj_create(scene.ui_layer);
        ui->thought_bubble.obj = bubble;
        ui->thought_bubble.id = ent->craving.wanted_manifest_id;

        lv_obj_set_size(bubble,
            wanted->src_info.tile_dimensions[0] + THOUGHT_BUBBLE_PADDING,
            wanted->src_info.tile_dimensions[1] + THOUGHT_BUBBLE_PADDING);
        lv_obj_clear_flag(bubble, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);

        lv_obj_set_style_radius(bubble, 4, 0);
        lv_obj_set_style_bg_color(bubble, lv_color_white(), 0);
        lv_obj_set_style_bg_opa(bubble, LV_OPA_COVER, 0);
        lv_obj_set_style_border_color(bubble, lv_color_black(), 0);
        lv_obj_set_style_border_width(bubble, 1, 0);

        ui->thought_bubble.asset = sprite_get_asset(wanted->src_info.tile_src);
        lv_obj_t *icon = sprite_create_tile(bubble, ui->thought_bubble.asset,
            wanted->src_info.tile_dimensions[0], wanted->src_info.tile_dimensions[1],
            wanted->state_frames->frames[0]);
        lv_obj_center(icon);
        lv_obj_set_style_pad_all(icon, 0, 0);
    }

    if(ui->graphics_obj && ui->thought_bubble.obj){
        int16_t px = lv_obj_get_x(ui->graphics_obj);
        int16_t py = lv_obj_get_y(ui->graphics_obj);
        int16_t pw = ent->def->src_info.tile_dimensions[0];

        lv_obj_set_pos(ui->thought_bubble.obj,
            px + (pw / 2),
            py - ent->def->src_info.tile_dimensions[1]/2
        );
    }
}

static void destroy_thought_bubble(ui_slot_t* ui)
{
    if (!ui->thought_bubble.obj)
        return;

    if (ui->thought_bubble.asset) {
        sprite_free(ui->thought_bubble.asset);
        ui->thought_bubble.asset = NULL;
    }

    lv_obj_del(ui->thought_bubble.obj);
    ui->thought_bubble.obj = NULL;
    ui->thought_bubble.id = 0;
}

static int entity_y_comparator(const void* a, const void* b){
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