#include "datafiles.h"
#include "manifest_file.h"
#include "scene_file.h"
#include "lvgl_fs.h"

#include "esp_log.h"
#include "esp_err.h"
#include "cbor.h"
#include "esp_heap_caps.h"
#include <string.h>

static const char *TAG = "DATAFILES";
#define FILE_ROOT "S:"

typedef struct {
    const char* key;
    uint8_t value;
} enum_map_t;

static void free_entity(manifest_entity_t *entity);
static char* cbor_dup_string(CborValue *value);
static char* cbor_dup_pathstring(CborValue *value);
static void parse_src_info(CborValue *map, src_info_t *src);
static void parse_animation_frames(CborValue *map, animation_state_keyframes_t *anim);
static void parse_entity_sound(CborValue *map, entity_sound_t *sound);
static void parse_entity(CborValue *entity_map, manifest_entity_t *entity, manifest_data_t* manifest);
static char* prepend_fileroot_if_missing(const char *path);
static bool hex_to_lv_color(const char *hex, size_t len, lv_color_t *out);
static entity_type_t map_to_entity_type(char* key);
static void load_sounds(sound_src_t* dest, CborValue *map, int16_t max_sounds);

esp_err_t manifest_load(const char* path, manifest_data_t* manifest) {
    memset(manifest, 0, sizeof(manifest_data_t));

    uint8_t *cbor_buf = NULL;
    size_t cbor_size = 0;

    if (!lvgl_fs_read_file(path, &cbor_buf, &cbor_size)) return ESP_FAIL;

    CborParser parser;
    CborValue it;
    if (cbor_parser_init(cbor_buf, cbor_size, 0, &parser, &it) != CborNoError) {
        free(cbor_buf);
        return ESP_ERR_INVALID_ARG;
    }

    CborValue array_val;

    //parse these first so we can link these into entities that don't have their own src
    if (cbor_value_map_find_value(&it, "toys_src", &array_val) == CborNoError && cbor_value_is_map(&array_val)) {
        parse_src_info(&array_val, &manifest->toys_src_info);
    }
    if (cbor_value_map_find_value(&it, "pet_src", &array_val) == CborNoError && cbor_value_is_map(&array_val)) {
        parse_src_info(&array_val, &manifest->pet_src_info);
    }
    if (cbor_value_map_find_value(&it, "friends_src", &array_val) == CborNoError && cbor_value_is_map(&array_val)) {
        parse_src_info(&array_val, &manifest->friends_src_info);
    }
    if (cbor_value_map_find_value(&it, "food_src", &array_val) == CborNoError && cbor_value_is_map(&array_val)) {
        parse_src_info(&array_val, &manifest->food_src_info);
    }
    if (cbor_value_map_find_value(&it, "ui_src", &array_val) == CborNoError && cbor_value_is_map(&array_val)) {
        parse_src_info(&array_val, &manifest->ui_src_info);
    }

    if (cbor_value_map_find_value(&it, "scenes", &array_val) == CborNoError && cbor_value_is_array(&array_val)) {
        cbor_value_get_array_length(&array_val, (size_t*)&manifest->scene_count);
        manifest->scenes = calloc(manifest->scene_count, sizeof(manifest_scene_t));
        
        CborValue scene_it;
        cbor_value_enter_container(&array_val, &scene_it);
        for (int i = 0; i < manifest->scene_count; i++) {
            CborValue name_val, src_val;
            cbor_value_map_find_value(&scene_it, "name", &name_val);
            cbor_value_map_find_value(&scene_it, "src", &src_val);
            manifest->scenes[i].name = cbor_dup_string(&name_val);
            manifest->scenes[i].src = cbor_dup_pathstring(&src_val);
            cbor_value_advance(&scene_it);
        }
    }

    load_sounds(manifest->sound_src, &it, MAX_SOUNDS);

    if (cbor_value_map_find_value(&it, "entities", &array_val) == CborNoError && cbor_value_is_array(&array_val)) {
        cbor_value_get_array_length(&array_val, &manifest->entity_count);
        manifest->entities = calloc(manifest->entity_count, sizeof(manifest_entity_t));

        CborValue entity_it;
        cbor_value_enter_container(&array_val, &entity_it);
        for (int i = 0; i < manifest->entity_count; i++) {
            parse_entity(&entity_it, &manifest->entities[i], manifest);
            cbor_value_advance(&entity_it);
        }
    }

    free(cbor_buf); 
    ESP_LOGI(TAG, "Manifest loaded: %d scenes, %d entities", manifest->scene_count, manifest->entity_count);
    return ESP_OK;
}

esp_err_t scene_load(const char* path, scene_definition_t* scene, manifest_data_t* manifest) {
    uint8_t *cbor_buf = NULL;
    size_t cbor_size = 0;

    if (!lvgl_fs_read_file(path, &cbor_buf, &cbor_size)) return ESP_FAIL;

    CborParser parser;
    CborValue it;
    cbor_parser_init(cbor_buf, cbor_size, 0, &parser, &it);

    CborValue val, arr;

    if (cbor_value_map_find_value(&it, "src_info", &val) == CborNoError) {
        parse_src_info(&val, &scene->src_info);
    }

    load_sounds(scene->sound_src, &it, MAX_SCENE_SOUNDS);

    if (cbor_value_map_find_value(&it, "theme_col_1", &val) == CborNoError && cbor_value_is_text_string(&val)) {
        char hex[8];
        size_t len = sizeof(hex) - 1;

        if (cbor_value_copy_text_string(&val, hex, &len, NULL) == CborNoError) {
            hex[len] = '\0';
            if (!hex_to_lv_color(hex, len, &scene->theme_col_1)) {
                scene->theme_col_1 = lv_color_black();
            }
        }
    }else scene->theme_col_1 = lv_color_black();

    if (cbor_value_map_find_value(&it, "theme_col_2", &val) == CborNoError && cbor_value_is_text_string(&val)) {
        char hex[8];
        size_t len = sizeof(hex) - 1;

        if (cbor_value_copy_text_string(&val, hex, &len, NULL) == CborNoError) {
            hex[len] = '\0';
            if (!hex_to_lv_color(hex, len, &scene->theme_col_2)) {
                scene->theme_col_2 = lv_color_black();
            }
        }
    }else scene->theme_col_2 = lv_color_white();

    if (cbor_value_map_find_value(&it, "pet_start", &val) == CborNoError) {
        int start;
        cbor_value_get_int(&val, &start);
        scene->pet_start_index = (int16_t)start;
    }
    
    if (cbor_value_map_find_value(&it, "bin_tile", &val) == CborNoError) {
        int start;
        cbor_value_get_int(&val, &start);
        scene->bin_index = (int16_t)start;
    }else{
        scene->bin_index =  INVALID_ID;
    }

    if (cbor_value_map_find_value(&it, "dimensions", &val) == CborNoError && cbor_value_is_array(&val)) {
        cbor_value_enter_container(&val, &arr);
        for (int i = 0; i < 2 && !cbor_value_at_end(&arr); i++) {
            int count;
            cbor_value_get_int(&arr, &count);
            scene->dimensions[i] = (int16_t)count;
            cbor_value_advance(&arr);
        }
    }

    const char* layers[] = {"bg_tiles", "fg_tiles"};
    int8_t** targets[] = {&scene->bg_tiles, &scene->fg_tiles};
    size_t* counts[] = {&scene->bg_tile_count, &scene->fg_tile_count};

    for (int l = 0; l < 2; l++) {
        if (cbor_value_map_find_value(&it, layers[l], &val) == CborNoError && cbor_value_is_array(&val)) {
            cbor_value_get_array_length(&val, counts[l]);
            *targets[l] = malloc(sizeof(int8_t) * (*counts[l]));
            
            cbor_value_enter_container(&val, &arr);
            for (int i = 0; i < *counts[l]; i++) {
                int tile_idx;
                cbor_value_get_int(&arr, &tile_idx);
                (*targets[l])[i] = (int8_t)tile_idx;
                cbor_value_advance(&arr);
            }
        }
    }

    if (cbor_value_map_find_value(&it, "walkable", &val) == CborNoError && cbor_value_is_array(&val)) {
        cbor_value_get_array_length(&val, &scene->walkable_len);
        scene->walkable_map = calloc(scene->walkable_len, sizeof(int8_t));
        cbor_value_enter_container(&val, &arr);
        for (int i = 0; i < scene->walkable_len; i++) {
            int byte;
            cbor_value_get_int(&arr, &byte);
            scene->walkable_map[i] = (int8_t)byte;
            cbor_value_advance(&arr);
        }
    }else{
        ESP_LOGE(TAG, "Walkable required");
        return ESP_ERR_INVALID_ARG;
    }

    if (cbor_value_map_find_value(&it, "entities", &val) == CborNoError && cbor_value_is_array(&val)) {
        cbor_value_get_array_length(&val, &scene->entity_count);
        scene->entities = calloc(scene->entity_count, sizeof(manifest_entity_t));

        CborValue ent_it;
        cbor_value_enter_container(&val, &ent_it);
        for (int i = 0; i < scene->entity_count; i++) {
            parse_entity(&ent_it, &scene->entities[i], manifest);
            cbor_value_advance(&ent_it);
        }
    }

    free(cbor_buf);
    return ESP_OK;
}

void manifest_free(manifest_data_t* manifest) {
    if (manifest == NULL) return;

    free(manifest->friends_src_info.tile_src);
    free(manifest->toys_src_info.tile_src);
    free(manifest->pet_src_info.tile_src);
    free(manifest->food_src_info.tile_src);
    free(manifest->ui_src_info.tile_src);

    if (manifest->scenes != NULL) {
        for (int i = 0; i < manifest->scene_count; i++) {
            free(manifest->scenes[i].name);
            free(manifest->scenes[i].src);
        }
        free(manifest->scenes);
    }

    if (manifest->entities != NULL) {
        for (int i = 0; i < manifest->entity_count; i++) {
            free_entity(&manifest->entities[i]);
        }
        free(manifest->entities);
    }

    for (int i = 0; i < MAX_SOUNDS; i++) {
        if(manifest->sound_src[i].path){
            free(manifest->sound_src[i].path);
        }
    }

    memset(manifest, 0, sizeof(manifest_data_t));
}

void scene_free(scene_definition_t* scene) {
    if (scene == NULL) return;

    free(scene->src_info.tile_src);

    if (scene->bg_tiles) {
        free(scene->bg_tiles);
        scene->bg_tiles = NULL;
    }
    if (scene->fg_tiles) {
        free(scene->fg_tiles);
        scene->fg_tiles = NULL;
    }

    if (scene->walkable_map) {
        free(scene->walkable_map);
        scene->walkable_map = NULL;
    }

    for (int i = 0; i < MAX_SCENE_SOUNDS; i++) {
        if(scene->sound_src[i].path){
            free(scene->sound_src[i].path);
            scene->sound_src[i].path = NULL;
        }
    }

    if (scene->entities) {
        for (int i = 0; i < scene->entity_count; i++) {
            free_entity(&scene->entities[i]);
        }
        free(scene->entities);
        scene->entities = NULL;
    }
}

static void free_entity(manifest_entity_t *entity) {
    if (entity == NULL) return;

    if (entity->name) {
        free(entity->name);
        entity->name = NULL;
    }

    if (entity->src_info.tile_src) {
        free(entity->src_info.tile_src);
        entity->src_info.tile_src = NULL;
    }

    if (entity->state_frames) {
        for (int j = 0; j < entity->state_frame_count; j++) {
            if (entity->state_frames[j].frames) {
                free(entity->state_frames[j].frames);
            }
        }
        free(entity->state_frames);
        entity->state_frames = NULL;
    }
}

static char* cbor_dup_string(CborValue *value) {
    if (!cbor_value_is_text_string(value)) return NULL;
    size_t len;
    cbor_value_get_string_length(value, &len);
    char *str = malloc(len + 1);
    if (str) {
        cbor_value_copy_text_string(value, str, &len, NULL);
        str[len] = '\0';
    }
    return str;
}

static char* cbor_dup_pathstring(CborValue *value) {
    if (!cbor_value_is_text_string(value)) return NULL;

    size_t len;
    cbor_value_get_string_length(value, &len);

    char *tmp = malloc(len + 1);
    if (!tmp) return NULL;

    cbor_value_copy_text_string(value, tmp, &len, NULL);
    tmp[len] = '\0';

    char *result = prepend_fileroot_if_missing(tmp);
    free(tmp);

    return result;
}

static void parse_src_info(CborValue *map, src_info_t *src) {
    CborValue val, arr;
    
    if (cbor_value_map_find_value(map, "tile_src", &val) == CborNoError) {
        src->tile_src = cbor_dup_pathstring(&val);
    }

    if (cbor_value_map_find_value(map, "tile_dimensions", &val) == CborNoError && cbor_value_is_array(&val)) {
        cbor_value_enter_container(&val, &arr);
        for (int i = 0; i < 2 && !cbor_value_at_end(&arr); i++) {
            int dim;
            cbor_value_get_int(&arr, &dim);
            src->tile_dimensions[i] = (int8_t)dim;
            cbor_value_advance(&arr);
        }
    }

    if (cbor_value_map_find_value(map, "tile_count", &val) == CborNoError && cbor_value_is_array(&val)) {
        cbor_value_enter_container(&val, &arr);
        for (int i = 0; i < 2 && !cbor_value_at_end(&arr); i++) {
            int count;
            cbor_value_get_int(&arr, &count);
            src->tile_count[i] = (int8_t)count;
            cbor_value_advance(&arr);
        }
    }
}

static void parse_animation_frames(CborValue *map, animation_state_keyframes_t *anim) {
    CborValue val, arr;
    int temp_int;
    
    if (cbor_value_map_find_value(map, "state", &val) == CborNoError && cbor_value_is_integer(&val)) {
        cbor_value_get_int(&val, &temp_int);
        anim->state = temp_int;
    }

    if (cbor_value_map_find_value(map, "anim_speed", &val) == CborNoError && cbor_value_is_integer(&val)) {
        int speed;
        cbor_value_get_int(&val, &speed);
        anim->animation_speed = (int8_t)speed;
    }else{
        anim->animation_speed = 1;
    }

    if (cbor_value_map_find_value(map, "sound", &val) == CborNoError && cbor_value_is_integer(&val)){
        cbor_value_get_int(&val, &temp_int);
        anim->sound = temp_int;
    }else
            anim->sound = INVALID_ID;

    if (cbor_value_map_find_value(map, "frames", &val) == CborNoError && cbor_value_is_array(&val)) {
        cbor_value_get_array_length(&val, &anim->frame_count);
        anim->frames = malloc(sizeof(int8_t) * anim->frame_count);
        
        cbor_value_enter_container(&val, &arr);
        for (int i = 0; i < anim->frame_count; i++) {
            int frame;
            cbor_value_get_int(&arr, &frame);
            anim->frames[i] = (int8_t)frame;
            cbor_value_advance(&arr);
        }
    }
}

static void parse_entity_sound(CborValue *map, entity_sound_t *sound){
    CborValue val;
    int temp_int;
    if (cbor_value_map_find_value(map, "usage", &val) == CborNoError && cbor_value_is_integer(&val)) {
        cbor_value_get_int(&val, &temp_int);
        sound->usage = temp_int;
    }
    if (cbor_value_map_find_value(map, "sound", &val) == CborNoError && cbor_value_is_integer(&val)) {
        cbor_value_get_int(&val, &temp_int);
        sound->id = temp_int;
    }
}

static void parse_entity(CborValue *entity_map, manifest_entity_t *entity, manifest_data_t* manifest) {
    CborValue val;
    char temp[64];
    int temp_int;

    if (cbor_value_map_find_value(entity_map, "id", &val) == CborNoError && cbor_value_is_integer(&val)) {
        cbor_value_get_int(&val, &temp_int);
        entity->id = temp_int;
    }

    if (cbor_value_map_find_value(entity_map, "type", &val) == CborNoError && cbor_value_is_text_string(&val)){
        size_t len;
        cbor_value_get_string_length(&val, &len);
        cbor_value_copy_text_string(&val, temp, &len, NULL);
        temp[len] = '\0';
        entity->type = map_to_entity_type(temp);
    }else
        entity->type = ENTITY_TYPE_GENERAL;
    
    if (cbor_value_map_find_value(entity_map, "name", &val) == CborNoError && cbor_value_is_text_string(&val))
        entity->name = cbor_dup_string(&val);

    if (cbor_value_map_find_value(entity_map, "speed", &val) == CborNoError && cbor_value_is_integer(&val)) {
        int speed;
        cbor_value_get_int(&val, &speed);
        entity->speed = (int8_t)speed;
    }else{
        entity->speed = 1;
    }

    if (cbor_value_map_find_value(entity_map, "tile_location", &val) == CborNoError && cbor_value_is_integer(&val)) {
        cbor_value_get_int(&val, &temp_int);
        entity->tile_location = temp_int;
    }
    else
        entity->tile_location = 0;

    if (cbor_value_map_find_value(entity_map, "blocking", &val) == CborNoError && cbor_value_is_boolean(&val))
        cbor_value_get_boolean(&val, &entity->blocking);
    else
        entity->blocking = false;

    if (cbor_value_map_find_value(entity_map, "click", &val) == CborNoError && cbor_value_is_map(&val)) {
        entity->has_click = true;
        CborValue click_val, subclick_val;
        if (cbor_value_map_find_value(&val, "action", &click_val) == CborNoError && cbor_value_is_integer(&click_val)){
            cbor_value_get_int(&click_val, &temp_int);
            entity->click.action = temp_int;
        }
        else
            entity->click.action = ACTION_NONE;

        if (cbor_value_map_find_value(&val, "animation", &click_val) == CborNoError && cbor_value_is_integer(&click_val)){
            cbor_value_get_int(&click_val, &temp_int);
            entity->click.animation = temp_int;
        }
        else
            entity->click.animation = ANIMATION_NONE;

        if (cbor_value_map_find_value(&val, "sound", &click_val) == CborNoError && cbor_value_is_integer(&click_val)){
            cbor_value_get_int(&click_val, &temp_int);
            entity->click.sound = temp_int;
        }
        else
            entity->click.sound = INVALID_ID;

        if (cbor_value_map_find_value(&val, "led", &click_val) == CborNoError && cbor_value_is_integer(&click_val)){
            cbor_value_get_int(&click_val, &temp_int);
            entity->click.led = temp_int;
        }
        else
            entity->click.led = INVALID_ID;
        
        switch(entity->click.action) {
            case ACTION_SCENE_TRANSITION:
                if (cbor_value_map_find_value(&val, "transition", &click_val) == CborNoError && cbor_value_is_map(&click_val)) {
                    if (cbor_value_map_find_value(&click_val, "transition_type", &subclick_val) == CborNoError && cbor_value_is_integer(&subclick_val)){
                        cbor_value_get_int(&subclick_val, &temp_int);
                        entity->click.data.transition.transition_type = temp_int;
                    }
                    else
                        entity->click.data.transition.transition_type = TRANSITION_NONE;

                    if (cbor_value_map_find_value(&click_val, "scene_destination", &subclick_val) == CborNoError && cbor_value_is_integer(&subclick_val)){
                        cbor_value_get_int(&subclick_val, &temp_int);
                        entity->click.data.transition.scene_destination = temp_int;
                    }
                    else
                        entity->click.data.transition.scene_destination = INVALID_ID;
                        
                    if (cbor_value_map_find_value(&click_val, "completion_sound", &subclick_val) == CborNoError && cbor_value_is_integer(&subclick_val)){
                        cbor_value_get_int(&subclick_val, &temp_int);
                        entity->click.data.transition.completion_sound = temp_int;
                    }
                    else
                        entity->click.data.transition.completion_sound = INVALID_ID;
                        
                    if (cbor_value_map_find_value(&click_val, "exit_direction", &subclick_val) == CborNoError && cbor_value_is_integer(&subclick_val)){
                        cbor_value_get_int(&subclick_val, &temp_int);
                        entity->click.data.transition.exit_direction = temp_int;
                    }
                    else
                        entity->click.data.transition.exit_direction = RIGHT;
                }
                break;
            case ACTION_RUN:
                if (cbor_value_map_find_value(&val, "run", &click_val) == CborNoError && cbor_value_is_map(&click_val)) {
                    if (cbor_value_map_find_value(&click_val, "duration", &subclick_val) == CborNoError && cbor_value_is_integer(&subclick_val)){
                        cbor_value_get_int(&subclick_val, &temp_int);
                        entity->click.data.run.duration = temp_int;
                    }
                    else
                        entity->click.data.run.duration = 5;
                }
                break;
            case ACTION_ANIMATE:
                if (cbor_value_map_find_value(&val, "animate", &click_val) == CborNoError && cbor_value_is_map(&click_val)) {
                    if (cbor_value_map_find_value(&click_val, "state", &subclick_val) == CborNoError && cbor_value_is_integer(&subclick_val)){
                        cbor_value_get_int(&subclick_val, &temp_int);
                        entity->click.data.animate.state = temp_int;
                    }
                    else
                        entity->click.data.animate.state = ENTITY_STATE_IDLE;

                    if (cbor_value_map_find_value(&click_val, "duration", &subclick_val) == CborNoError && cbor_value_is_integer(&subclick_val)){
                        cbor_value_get_int(&subclick_val, &temp_int);
                        entity->click.data.animate.duration = temp_int;
                    }
                    else
                        entity->click.data.animate.duration = 1000;
                        
                    if (cbor_value_map_find_value(&click_val, "after_state", &subclick_val) == CborNoError && cbor_value_is_integer(&subclick_val)){
                        cbor_value_get_int(&subclick_val, &temp_int);
                        entity->click.data.animate.after_state = temp_int;
                    }
                    else
                        entity->click.data.animate.after_state = ENTITY_STATE_IDLE;
                }
                break;
            case ACTION_DOOR:
                if (cbor_value_map_find_value(&val, "door", &click_val) == CborNoError && cbor_value_is_map(&click_val)) {
                    if (cbor_value_map_find_value(&click_val, "is_open", &subclick_val) == CborNoError && cbor_value_is_boolean(&subclick_val))
                        cbor_value_get_boolean(&subclick_val, (bool*)&entity->click.data.door.is_open);
                    else
                        entity->click.data.door.is_open = false;

                    if (cbor_value_map_find_value(&click_val, "closed_state", &subclick_val) == CborNoError && cbor_value_is_integer(&subclick_val)){
                        cbor_value_get_int(&subclick_val, &temp_int);
                        entity->click.data.door.closed_state = temp_int;
                    }else
                        entity->click.data.door.closed_state = INVALID_ID;

                    if (cbor_value_map_find_value(&click_val, "open_state", &subclick_val) == CborNoError && cbor_value_is_integer(&subclick_val)){
                        cbor_value_get_int(&subclick_val, &temp_int);
                        entity->click.data.door.open_state = temp_int;
                    }else
                        entity->click.data.door.open_state = INVALID_ID;

                    if (cbor_value_map_find_value(&click_val, "open_sound", &subclick_val) == CborNoError && cbor_value_is_integer(&subclick_val)){
                        cbor_value_get_int(&subclick_val, &temp_int);
                        entity->click.data.door.open_sound = temp_int;
                    }else
                        entity->click.data.door.open_sound = INVALID_ID;

                    if (cbor_value_map_find_value(&click_val, "close_sound", &subclick_val) == CborNoError && cbor_value_is_integer(&subclick_val)){
                        cbor_value_get_int(&subclick_val, &temp_int);
                        entity->click.data.door.close_sound = temp_int;
                    }else
                        entity->click.data.door.close_sound = INVALID_ID;
                }
                break;
            default:
                break;
        }
    }else if(entity->type == ENTITY_TYPE_TOY || entity->type == ENTITY_TYPE_FOOD){
        //add default click event of pickup
        entity->has_click = true;
        entity->click.action = ACTION_HOLD;
    }else if(entity->type == ENTITY_TYPE_PET || entity->type == ENTITY_TYPE_FRIEND){
        //add default click event so listens to click
        entity->has_click = true;
        entity->click.action = ACTION_NONE;
    }

    if (cbor_value_map_find_value(entity_map, "passive_animation", &val) == CborNoError && cbor_value_is_integer(&val)){
        cbor_value_get_int(&val, &temp_int);
        entity->passive_animation = temp_int;
    } else
            entity->passive_animation = ANIMATION_NONE;

    if (cbor_value_map_find_value(entity_map, "state_frames", &val) == CborNoError && cbor_value_is_array(&val)) {
        size_t count;
        cbor_value_get_array_length(&val, &count);
        entity->state_frame_count = (size_t)count;
        entity->state_frames = malloc(sizeof(animation_state_keyframes_t) * count);

        CborValue anim_it;
        cbor_value_enter_container(&val, &anim_it);
        for (int i = 0; i < count; i++) {
            parse_animation_frames(&anim_it, &entity->state_frames[i]);
            cbor_value_advance(&anim_it);
        }
    }

    if (cbor_value_map_find_value(entity_map, "sounds", &val) == CborNoError && cbor_value_is_array(&val)) {
        size_t count;
        cbor_value_get_array_length(&val, &count);
        entity->sound_count = (size_t)count;
        entity->sounds = malloc(sizeof(entity_sound_t) * count);

        CborValue sound_it;
        cbor_value_enter_container(&val, &sound_it);
        for(int i = 0; i < count; i++) {
            parse_entity_sound(&sound_it, &entity->sounds[i]);
            cbor_value_advance(&sound_it);
        }
    }

    if (cbor_value_map_find_value(entity_map, "src_info", &val) == CborNoError && cbor_value_is_map(&val)) {
        parse_src_info(&val, &entity->src_info);
    }else{
        switch(entity->type){
            case ENTITY_TYPE_FRIEND:
                entity->src_info = manifest->friends_src_info;
                break;
            case ENTITY_TYPE_PET:
                entity->src_info = manifest->pet_src_info;
                break;
            case ENTITY_TYPE_TOY:
                entity->src_info = manifest->toys_src_info;
                break;
            case ENTITY_TYPE_FOOD:
                entity->src_info = manifest->food_src_info;
                break;
            default:
            break;
        }
        if (entity->src_info.tile_src != NULL) {
            entity->src_info.tile_src = strdup(entity->src_info.tile_src);
        }
    }
}

static void load_sounds(sound_src_t* dest, CborValue *map, int16_t max_sounds){
    CborValue array_val;
    int16_t sound_count = 0;

    if (cbor_value_map_find_value(map, "sounds", &array_val) == CborNoError && cbor_value_is_array(&array_val)) {
        CborValue sound_it;
        cbor_value_enter_container(&array_val, &sound_it);

        while (!cbor_value_at_end(&sound_it) && sound_count < max_sounds) {
            CborValue id_val, path_val, instance_val;
            if (cbor_value_map_find_value(&sound_it, "id", &id_val) == CborNoError &&
                cbor_value_map_find_value(&sound_it, "path", &path_val) == CborNoError) {

                int id;
                cbor_value_get_int(&id_val, &id);
                char *path = cbor_dup_string(&path_val);
                if (path) {
                    dest[sound_count].id = id;
                    dest[sound_count].path = path;
                    if(cbor_value_map_find_value(&sound_it, "max_instances", &instance_val) == CborNoError && cbor_value_is_integer(&instance_val)){
                        int max_instances;
                        cbor_value_get_int(&instance_val, &max_instances);
                        dest[sound_count].max_instances = max_instances;
                    }else{
                        dest[sound_count].max_instances = 0;
                    }
                    sound_count++;
                }
            }

            cbor_value_advance(&sound_it);
        }
    }
}

static const enum_map_t entity_type_map[] = {
    {"PET", ENTITY_TYPE_PET},
    {"TOY", ENTITY_TYPE_TOY},
    {"FRIEND",  ENTITY_TYPE_FRIEND},
    {"FOOD",  ENTITY_TYPE_FOOD}
};
static entity_type_t map_to_entity_type(char* key){
    for(int i = 0; i < sizeof(entity_type_map)/sizeof(enum_map_t); i++) {
        if(strcmp(entity_type_map[i].key, key) == 0) return entity_type_map[i].value;
    }
    return ENTITY_TYPE_GENERAL;
}

static char *prepend_fileroot_if_missing(const char *path)
{
    if (!path) return NULL;

    size_t root_len = strlen(FILE_ROOT);

    if (strncmp(path, FILE_ROOT, root_len) == 0 &&
        (path[root_len] == '/' || path[root_len] == '\0')) {
        return strdup(path);
    }

    size_t path_len = strlen(path);
    size_t needs_slash = (path[0] != '/');
    size_t new_size = root_len + needs_slash + path_len + 1;
    char *out = malloc(new_size);
    if (!out) return NULL;

    strcpy(out, FILE_ROOT);
    if (needs_slash) strcat(out, "/");
    strcat(out, path);

    return out;
}

static bool hex_to_lv_color(const char *hex, size_t len, lv_color_t *out)
{
    if (!hex || !out) return false;

    if (len == 7 && hex[0] == '#') {
        hex++;
        len--;
    }

    if (len != 6) return false;

    char buf[3];
    buf[2] = '\0';

    buf[0] = hex[0]; buf[1] = hex[1];
    uint8_t r = (uint8_t) strtoul(buf, NULL, 16);

    buf[0] = hex[2]; buf[1] = hex[3];
    uint8_t g = (uint8_t) strtoul(buf, NULL, 16);

    buf[0] = hex[4]; buf[1] = hex[5];
    uint8_t b = (uint8_t) strtoul(buf, NULL, 16);

    *out = lv_color_make(r, g, b);
    return true;
}