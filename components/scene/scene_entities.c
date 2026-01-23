#include "esp_heap_caps.h"
#include "esp_random.h"
#include "esp_log.h"
#include "esp_err.h"
#include "stdint.h"
#include "math.h"
#include "lvgl.h"
#include "stdlib.h"

#include "scene_internal.h"
#include "scene_types.h"
#include "scene_entities.h"
#include "scene_render.h"
#include "scene_pathfinding.h"
#include "game_state.h"
#include "datafiles.h"

#define PLAYER_WAVE_DURATION_MS 2500
#define PLAYER_TRANSITION_TIMEOUT 2000

static const char *TAG = "scene_entities";

static void update_pet_entity(game_entity_t *pet, uint32_t dt, uint32_t now_ms);
static void update_toy_entity(game_entity_t *toy, uint32_t dt, uint32_t now_ms);
static void update_friend_entity(game_entity_t *friend, uint32_t dt, uint32_t now_ms);
static void tile_to_xy(int16_t index, int16_t* x, int16_t* y);
static void game_bg_touch_cb(lv_event_t* e);
static void cancel_entity_path(game_entity_t *ent);
static animation_state_keyframes_t* find_state_keyframes(game_entity_t* entity, entity_state_t state);
static void check_scene_transition(game_entity_t *ent);
static bool is_entity_offscreen(game_entity_t *ent);
static void populate_walkable_lookup();

static void process_hold_click(game_entity_t *ent);
static void process_animate_click(game_entity_t *ent);
static void process_transition_click(game_entity_t *ent);
static void process_pet_click(game_entity_t *pet);
static void update_timed_state(game_entity_t* ent, uint32_t now_ms);
static void drop_held_item(game_entity_t *item, game_entity_t *owner);

static void change_entity_state(game_entity_t* entity, entity_state_t state);

void update_entities(uint32_t dt, uint32_t now_ms){
    for (int i = 0; i < MAX_ENTITIES; i++) {
        game_entity_t *slot = &scene.entities[i];
        if (!slot->active) continue;
        update_timed_state(slot, now_ms);
        switch(slot->def->type) {
            case ENTITY_TYPE_PET: update_pet_entity(slot, dt, now_ms); break;
            case ENTITY_TYPE_TOY: update_toy_entity(slot, dt, now_ms); break;
            case ENTITY_TYPE_FRIEND: update_friend_entity(slot, dt, now_ms); break;
            default: break;
        }
    }
}
static animation_state_keyframes_t* find_state_keyframes(game_entity_t* entity, entity_state_t state){
    for(int i = 0; i < entity->def->state_frame_count; i++){
        if(entity->def->state_frames[i].state == state){
            return &entity->def->state_frames[i];
            break;
        }
    }
    return NULL;
}

static void change_entity_state(game_entity_t* entity, entity_state_t state){
    if(entity->state != state){
        animation_state_keyframes_t* frames = find_state_keyframes(entity, state);
        if(frames){
            entity->current_animation = frames;
            entity->current_frame_idx = 0;
            entity->next_frame_ms = 0;
        }
        entity->state = state;
        scene.need_rerun_zorder = true;
    }
}

int spawn_entity_random(manifest_entity_t* ent_def, bool should_broadcast) {
    int16_t x, y;
    int rand_walkable_index = esp_random() % scene.walkable_count;
    int walkable_index = scene.walkable_indexes[rand_walkable_index];
    tile_to_xy(walkable_index, &x, &y);
    return spawn_entity(ent_def, x, y, should_broadcast);
}

int spawn_entity(manifest_entity_t* ent_def, int16_t x, int16_t y, bool should_broadcast) {
    for (int i = PET_ENTITY_IND+1; i < MAX_ENTITIES; i++) {
        game_entity_t* ent = &scene.entities[i];
        if (!ent->active) {
            
            ent->active = true;
            ent->def = ent_def;
            ent->x = (float)x;
            ent->y = (float)y;
            ent->state = ENTITY_STATE_IDLE;
            ent->instance_id = ++scene.next_instance_id;//realistically not gonna overflow

            if(ent_def->state_frame_count > 0)
                ent->current_animation = &ent_def->state_frames[0];
            ent->path.active = false;

            ESP_LOGI(TAG, "Entity %s spawned in slot %d. x: %f y: %f", ent_def->name, i, ent->x, ent->y);

            ent->should_broadcast_spawn = should_broadcast;
            
            return i;
        }
    }

    ESP_LOGW(TAG, "Failed to spawn entity: No empty slots available!");
    return -1;
}

void bind_bg_layer_touch(){
    lv_obj_add_event_cb(scene.bg_layer, game_bg_touch_cb, LV_EVENT_RELEASED, NULL);
}

static void game_bg_touch_cb(lv_event_t *e)
{
    lv_point_t p;
    lv_indev_get_point(lv_indev_get_act(), &p);

    event_t ev = {.type = EVENT_TYPE_MOVE_REQUEST};
    ev.data.move_request.x = p.x;
    ev.data.move_request.y = p.y;
    ev.data.move_request.instance_id = scene.entities[PET_ENTITY_IND].instance_id;

    event_bus_post(&ev);
}

void process_entity_click(const event_t *event)
{
    int16_t instance_id = event->data.ui.target;
    game_entity_t *ent = find_entity(instance_id);
    if (!ent || !ent->def || !ent->def->has_click)
        return;

    if (ent->def->type == ENTITY_TYPE_PET) {
        process_pet_click(ent);
    }

    const entity_click_t *click = &ent->def->click;
    switch (click->action) {
        case ACTION_ANIMATE:
            process_animate_click(ent);
            break;
        case ACTION_SCENE_TRANSITION: 
            process_transition_click(ent);
            break;
        case ACTION_HOLD:
            process_hold_click(ent);
            break;
        default:
            break;
    }
}

static void process_pet_click(game_entity_t *pet){
        ESP_LOGI(TAG, "process_pet_click %d", pet->hold.phase);
    switch (pet->hold.phase) {
        case HOLD_PHASE_HELD:
            pet->hold.phase = HOLD_PHASE_DROP;
            ESP_LOGI(TAG, "Pet throw initiated");
            break;

        case HOLD_PHASE_NONE:
        default:
            cancel_entity_path(pet);
            change_entity_state(pet, ENTITY_STATE_WAVE);
            pet->timed_state.active = true;
            pet->timed_state.after_state = ENTITY_STATE_IDLE;

            pet->timed_state.end_time_ms = lv_tick_get() + PLAYER_WAVE_DURATION_MS;
            break;
    }
}


static void process_animate_click(game_entity_t *ent){
    const entity_click_t *click = &ent->def->click;
    cancel_entity_path(ent);
    change_entity_state(ent, click->data.animate.state);
    ent->timed_state.active = true;
    ent->timed_state.after_state = click->data.animate.after_state;

    ent->timed_state.end_time_ms = lv_tick_get() + (click->data.animate.duration);
}

static void process_transition_click(game_entity_t *ent){
    game_entity_t *pet = &scene.entities[PET_ENTITY_IND];

    cancel_entity_path(pet);

    int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
    int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];

    int16_t target_tile_x = ent->x / tile_w;
    int16_t target_tile_y = ent->y / tile_h;
    if (!find_path(pet, target_tile_x, target_tile_y)) {
        ESP_LOGW(TAG, "No path to scene trigger");
        return;
    }

    pet->scene_transition.active = true;
    pet->scene_transition.phase = TRANSITION_PHASE_PATHING;
    pet->scene_transition.init_ms = 0;
    pet->scene_transition.def.scene_destination = ent->def->click.data.transition.scene_destination;
    pet->scene_transition.def.transition_type = ent->def->click.data.transition.transition_type;
    pet->scene_transition.def.completion_sound = ent->def->click.data.transition.completion_sound;
}

static void process_hold_click(game_entity_t *ent){
    game_entity_t *pet = &scene.entities[PET_ENTITY_IND];

    if (pet->hold.phase != HOLD_PHASE_NONE)
        return;

    pet->hold.phase = HOLD_PHASE_PATH_TO_TARGET;
    pet->hold.target_instance_id = ent->instance_id;

    cancel_entity_path(pet);

    int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
    int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];
    int16_t tx = ent->x / tile_w;
    int16_t ty = ent->y / tile_h;

    if (!find_path(pet, tx, ty)) {
        pet->hold.phase = HOLD_PHASE_NONE;
    }
}

static void update_timed_state(game_entity_t* ent, uint32_t now_ms)
{
    if (!ent->active || !ent->timed_state.active)
        return;

    if (now_ms >= ent->timed_state.end_time_ms) {
        ent->state = ent->timed_state.after_state;
        ent->current_animation = find_state_keyframes(ent, ent->state);
        ent->current_frame_idx = 0;
        ent->next_frame_ms = 0;
        ent->timed_state.active = false;
    }
}

game_entity_t* find_entity(int16_t instance_id){
    for (size_t i = 0; i < MAX_ENTITIES; i++) {
        if(scene.entities[i].active)
        if (scene.entities[i].active &&
            scene.entities[i].def &&
            scene.entities[i].instance_id == instance_id) {
            return &scene.entities[i];
            break;
        }
    }
    return NULL;
}
static void populate_walkable_lookup(){
    if(scene.walkable_indexes){
        free(scene.walkable_indexes);
        scene.walkable_indexes = NULL;
        scene.walkable_count = 0;
    }

    int16_t walkable_count = 0;
    for(int i = 0; i < scene.scene_data.walkable_len; i++){
        if(scene.scene_data.walkable_map[i] == 1)
            walkable_count++;
    }
    scene.walkable_indexes = malloc(sizeof(int16_t) * walkable_count);
    scene.walkable_count = walkable_count;
    for(int i = 0, j = 0; i < scene.scene_data.walkable_len; i++){
        if(scene.scene_data.walkable_map[i] == 1){
            scene.walkable_indexes[j++] = i;
        }
    }
}
void scene_entities_populate(){
    populate_walkable_lookup();

    //spawn the pet in the correct spot
    scene.active_pet = INVALID_ID;
    //todo pull and store in gamedata
    for(size_t i = 0; i < scene.manifest.entity_count; i++){
        if(scene.manifest.entities[i].type == ENTITY_TYPE_PET){
            manifest_entity_t* ent = &scene.manifest.entities[i];
            scene.active_pet = ent->id;
            scene.entities[PET_ENTITY_IND].def = ent;
            break;
        }
    }
    if(scene.active_pet == INVALID_ID){
        ESP_LOGE(TAG, "At least one pet in manifest is required");
        return;
    }

    scene.entities[PET_ENTITY_IND].active = true;
    scene.entities[PET_ENTITY_IND].path.active = false;
    scene.entities[PET_ENTITY_IND].velocity_x = 0;
    scene.entities[PET_ENTITY_IND].velocity_y = 0;
    scene.entities[PET_ENTITY_IND].instance_id = ++scene.next_instance_id;
    scene.entities[PET_ENTITY_IND].state = ENTITY_STATE_IDLE;
    if(scene.entities[PET_ENTITY_IND].def->state_frame_count > 0)
        scene.entities[PET_ENTITY_IND].current_animation = &scene.entities[PET_ENTITY_IND].def->state_frames[0];
    
    bool found_transition = false;
    if(scene.previous_scene != INVALID_ID){
        for(size_t i = 0; i < scene.scene_data.entity_count; i++){
            manifest_entity_t* ent = &scene.scene_data.entities[i];
            if(ent->has_click && ent->click.action == ACTION_SCENE_TRANSITION
                && ent->click.data.transition.scene_destination == scene.previous_scene){
                    found_transition = true;
                    int16_t x, y;
                    tile_to_xy(ent->tile_location, &x, &y);
                    scene.entities[PET_ENTITY_IND].x = x;
                    scene.entities[PET_ENTITY_IND].y = y;
                }
        }
        ESP_LOGI(TAG, "found %d", found_transition ? 1 : 0);
    }
    if(!found_transition){
        int16_t x, y;
        tile_to_xy(scene.scene_data.pet_start_index, &x, &y);
        scene.entities[PET_ENTITY_IND].x = x;
        scene.entities[PET_ENTITY_IND].y = y;
    }
    //todo pet wander

    for(int i = PET_ENTITY_IND+1; i < MAX_ENTITIES; i++) {
        scene.entities[i].active = false; 
    }

    for(int i = 0; i < scene.scene_data.entity_count; i++) {
        scene.entities[PET_ENTITY_IND+1+i].active = false;
        manifest_entity_t *ent_def = &scene.scene_data.entities[i];
        if (ent_def->type == ENTITY_TYPE_PET) continue;//can't spawn in pets via this mechanism
        int16_t x, y;
        tile_to_xy(ent_def->tile_location, &x, &y);
        spawn_entity(ent_def, x, y, false);
    }
}

static void update_pet_entity(game_entity_t *pet, uint32_t dt, uint32_t now_ms) {

    check_scene_transition(pet);

    if (pet->scene_transition.active){
        if(pet->scene_transition.init_ms == 0)
            pet->scene_transition.init_ms = now_ms;
        uint32_t ms_elapsed_start = now_ms - pet->scene_transition.init_ms;
        if(pet->scene_transition.phase == TRANSITION_PHASE_EXITING
            && (is_entity_offscreen(pet) || ms_elapsed_start > PLAYER_TRANSITION_TIMEOUT)) {
            event_bus_post(&(event_t){
                .type = EVENT_TYPE_SCENE_TRANSITION,
                .data.scene_transition.scene_destination = pet->scene_transition.def.scene_destination,
                .data.scene_transition.transition_type = pet->scene_transition.def.transition_type,
                .data.scene_transition.completion_sound = pet->scene_transition.def.completion_sound
            });
            pet->scene_transition.active = false;
        }
    }


    if (pet->hold.phase == HOLD_PHASE_DROP) {
        for (int i = 0; i < MAX_ENTITIES; i++) {
            game_entity_t *ent = &scene.entities[i];
            if (ent->is_held && ent->owner == pet) {
                drop_held_item(ent, ent->owner);
                break;
            }
        }
        pet->hold.phase = HOLD_PHASE_NONE;
    }

    if (pet->hold.phase == HOLD_PHASE_ATTACH) {
        pet->hold.phase = HOLD_PHASE_HELD;
    }

    if (!pet->path.active &&
        pet->hold.phase == HOLD_PHASE_PATH_TO_TARGET) {

        game_entity_t *toy = find_entity(pet->hold.target_instance_id);
        if (!toy || toy->is_held) {
            pet->hold.phase = HOLD_PHASE_NONE;
            return;
        }

        toy->is_held = true;
        toy->owner = pet;

        pet->hold.phase = HOLD_PHASE_HELD;
    }

    float speed = scene.scene_data.src_info.tile_dimensions[0] * (float)pet->def->speed * (dt / 1000.0f);
    if (!pet->path.active){
        if(pet->velocity_x > 0)
            pet->x += speed*pet->velocity_x;
        if(pet->velocity_y > 0){
            pet->y += speed*pet->velocity_y;
            scene.need_rerun_zorder = true;
        }
        return;
    }

    pet->velocity_x = 0;
    pet->velocity_y = 0;

    coord_t target = pet->path.steps[pet->path.current_index];

    if (target.x > pet->x) change_entity_state(pet, ENTITY_STATE_WALK_R);
    else if (target.x < pet->x) change_entity_state(pet, ENTITY_STATE_WALK_L);
    else if (target.y > pet->y) change_entity_state(pet, ENTITY_STATE_WALK_D);
    else if (target.y < pet->y) change_entity_state(pet, ENTITY_STATE_WALK_U);

    if (fabs(pet->x - target.x) < speed) pet->x = target.x;
    else pet->x += (target.x > pet->x) ? speed : -speed;

    if (fabs(pet->y - target.y) < speed) pet->y = target.y;
    else {pet->y += (target.y > pet->y) ? speed : -speed;scene.need_rerun_zorder = true;}

    if (pet->x == target.x && pet->y == target.y) {
        pet->path.current_index++;
        if (pet->path.current_index >= pet->path.count) {
            pet->path.active = false;
            if(pet->scene_transition.phase == TRANSITION_PHASE_PATHING){
                pet->scene_transition.exit_dir_x = 0;
                pet->scene_transition.exit_dir_y = 0;
                switch(pet->state){
                    case ENTITY_STATE_WALK_D:
                        pet->scene_transition.exit_dir_y = 1;
                        break;
                    case ENTITY_STATE_WALK_U:
                        pet->scene_transition.exit_dir_y = -1;
                        break;
                    case ENTITY_STATE_WALK_R:
                        pet->scene_transition.exit_dir_x = 1;
                        break;
                    case ENTITY_STATE_WALK_L:
                        pet->scene_transition.exit_dir_x = -1;
                        break;
                    default:
                    break;
                }
            }else{
                change_entity_state(pet, ENTITY_STATE_IDLE);
            }
        }
    }
}

static void check_scene_transition(game_entity_t *ent)
{
    if (!ent->scene_transition.active)
        return;
    if (ent->scene_transition.phase == TRANSITION_PHASE_PATHING &&
        !ent->path.active) {
        ent->scene_transition.phase = TRANSITION_PHASE_EXITING;

        ent->velocity_x = ent->scene_transition.exit_dir_x * ent->def->speed;
        ent->velocity_y = ent->scene_transition.exit_dir_y * ent->def->speed;
    }
}

static bool is_entity_offscreen(game_entity_t *ent)
{
    int16_t tw = scene.scene_data.src_info.tile_dimensions[0];
    int16_t th = scene.scene_data.src_info.tile_dimensions[1];
    int16_t w = scene.scene_data.dimensions[0]*tw;
    int16_t h = scene.scene_data.dimensions[1]*th;

    return ent->x < -tw/2 || ent->y < -th/2 ||
           ent->x > w + tw/2 || ent->y > h + th/2;
}

static void update_toy_entity(game_entity_t *toy, uint32_t dt, uint32_t now_ms) {
    if (toy->is_held) {
        
    } else if (fabs(toy->velocity_x) > 0) {
        
    } else if (fabs(toy->velocity_y) > 0) {
        
    }
}

static void update_friend_entity(game_entity_t *friend, uint32_t dt, uint32_t now_ms) {
    
}

static void tile_to_xy(int16_t index, int16_t* x, int16_t* y){
    int16_t index_x = index % scene.scene_data.dimensions[0];
    *x = index_x * scene.scene_data.src_info.tile_dimensions[0];
    int16_t current_row = index / scene.scene_data.dimensions[0];
    *y = current_row * scene.scene_data.src_info.tile_dimensions[1];
}

static void cancel_entity_path(game_entity_t *ent)
{
    ent->path.active = false;
    ent->path.count = 0;
    ent->path.current_index = 0;
    ent->velocity_x = 0;
    ent->velocity_y = 0;
}

static void drop_held_item(game_entity_t *item, game_entity_t *owner){
    if (!item || !owner)
        return;

    ui_slot_t *item_ui = find_entity_ui(item->instance_id);
    if (!item_ui || !item_ui->graphics_obj)
        return;

    if (item_ui->is_animating_pos)
        return;

    start_throw_animation(item, item_ui, owner);

    item->is_held = false;
    item->owner = NULL;
}