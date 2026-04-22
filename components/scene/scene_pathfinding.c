
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "stdbool.h"

#include "scene_internal.h"
#include "scene_types.h"
#include "scene_pathfinding.h"
#include "scene_entities.h"

static const char *TAG = "pathfinding";

typedef struct {
    uint16_t g_score;
    uint16_t f_score;
    int16_t parent_idx;
    bool closed;
    bool open;
} a_star_node_t;

static uint16_t get_heuristic(int16_t x1, int16_t y1, int16_t x2, int16_t y2);
static bool is_tile_walkable(int n_idx);

bool try_path(game_entity_t* ent, uint16_t x, uint16_t y, bool should_broadcast){
    int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
    int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];

    int16_t target_tile_x = x / tile_w;
    int16_t target_tile_y = y / tile_h;

    ESP_LOGI(TAG, "try_path %s", ent->def->name);
    if(ent){
        bool path_found = find_path(ent, target_tile_x, target_tile_y);
        if(should_broadcast){
            if (path_found) {
                ESP_LOGI(TAG, "Path found! Moving to tile [%d, %d]", target_tile_x, target_tile_y);
                event_t ev = {.type = EVENT_TYPE_MOVE_ACCEPTED};
                ev.data.move_request.x = target_tile_x;
                ev.data.move_request.y = target_tile_y;
                ev.data.move_request.instance_id = ent->instance_id;
                event_bus_post(&ev);
            } else {
                ESP_LOGW(TAG, "Target tile [%d, %d] is unreachable or unwalkable", target_tile_x, target_tile_y);
                event_bus_post(&(event_t){ .type = EVENT_TYPE_MOVE_REJECTED });
            }
        }
        return path_found;
    }
    return false;
}
static size_t nodes_size = 0;
static a_star_node_t *nodes = NULL;
bool find_path(game_entity_t *entity, int16_t target_tile_x, int16_t target_tile_y) {
    scene_definition_t *s = &scene.scene_data;
    int16_t map_w = s->dimensions[0];
    int16_t map_h = s->dimensions[1];
    int total_tiles = map_w * map_h;

    int16_t start_x = (int)entity->x / s->src_info.tile_dimensions[0];
    int16_t start_y = (int)entity->y / s->src_info.tile_dimensions[1];

    
    if(nodes && nodes_size != total_tiles){
        heap_caps_free(nodes);
        nodes = NULL;
        nodes_size = 0;
    }

    if (!nodes) {
        nodes = heap_caps_malloc(total_tiles * sizeof(a_star_node_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        nodes_size = total_tiles;
    }

    memset(nodes, 0, total_tiles * sizeof(a_star_node_t));

    if (!nodes) return false;

    for (int i = 0; i < total_tiles; i++)
        nodes[i].parent_idx = -1;

    int start_idx = start_y * map_w + start_x;
    nodes[start_idx].g_score = 0;
    nodes[start_idx].f_score = get_heuristic(start_x, start_y, target_tile_x, target_tile_y);
    nodes[start_idx].open = true;

    bool found = false;
    while (true) {
        int current_idx = -1;
        uint16_t lowest_f = 0xFFFF;
        for (int i = 0; i < total_tiles; i++) {
            if (nodes[i].open && nodes[i].f_score < lowest_f) {
                lowest_f = nodes[i].f_score;
                current_idx = i;
            }
        }

        if (current_idx == -1) break;//no path possible

        int16_t curr_x = current_idx % map_w;
        int16_t curr_y = current_idx / map_w;

        if (curr_x == target_tile_x && curr_y == target_tile_y) {
            found = true;
            break;
        }

        nodes[current_idx].open = false;
        nodes[current_idx].closed = true;

        int16_t dx[] = {0, 0, -1, 1};
        int16_t dy[] = {-1, 1, 0, 0};
        for (int i = 0; i < 4; i++) {
            int16_t nx = curr_x + dx[i];
            int16_t ny = curr_y + dy[i];
            int n_idx = ny * map_w + nx;

            if (nx < 0 || nx >= map_w || ny < 0 || ny >= map_h) continue;
            
            bool walkable = is_tile_walkable(n_idx);
            if (!walkable || nodes[n_idx].closed) continue;

            uint16_t tentative_g = nodes[current_idx].g_score + 1;

            if (!nodes[n_idx].open || tentative_g < nodes[n_idx].g_score) {
                nodes[n_idx].parent_idx = current_idx;
                nodes[n_idx].g_score = tentative_g;
                nodes[n_idx].f_score = tentative_g + get_heuristic(nx, ny, target_tile_x, target_tile_y);
                nodes[n_idx].open = true;
            }
        }
    }

    if (found) {
        //create path
        entity->path.count = 0;
        cancel_entity_path(entity);
        int curr = target_tile_y * map_w + target_tile_x;
        while (curr != -1 && entity->path.count < MAX_PATH_LENGTH) {
            entity->path.steps[entity->path.count].x = (curr % map_w) * s->src_info.tile_dimensions[0];
            entity->path.steps[entity->path.count].y = (curr / map_w) * s->src_info.tile_dimensions[1];
            entity->path.count++;
            curr = nodes[curr].parent_idx;
        }
        //reverse
        for (int i = 0; i < entity->path.count / 2; i++) {
            coord_t temp = entity->path.steps[i];
            entity->path.steps[i] = entity->path.steps[entity->path.count - 1 - i];
            entity->path.steps[entity->path.count - 1 - i] = temp;
        }
        entity->path.current_index = 0;
        entity->path.active = true;
    }

    return found;
}

static uint16_t get_heuristic(int16_t x1, int16_t y1, int16_t x2, int16_t y2) {
    return abs(x1 - x2) + abs(y1 - y2);
}

static bool is_tile_walkable(int n_idx) {
    return scene.scene_data.walkable_map[n_idx] == 1;
}

bool find_nearby_walkable_tile(game_entity_t *owner, int min_radius, int max_radius, int16_t* out_tx, int16_t* out_ty)
{
    scene_definition_t *s = &scene.scene_data;
    int16_t map_w = s->dimensions[0];
    int16_t map_h = s->dimensions[1];

    int16_t ox = owner->x / s->src_info.tile_dimensions[0];
    int16_t oy = owner->y / s->src_info.tile_dimensions[1];

    for (int attempt = 0; attempt < 20; attempt++) {
        int r = min_radius + rand() % (max_radius - min_radius + 1);
        int dx = (rand() % (2 * r + 1)) - r;
        int dy = (rand() % (2 * r + 1)) - r;
        
        if (abs(dx) + abs(dy) < min_radius)
            continue;

        int tx = ox + dx;
        int ty = oy + dy;

        if (tx < 0 || ty < 0 || tx >= map_w || ty >= map_h)
            continue;

        int idx = ty * map_w + tx;
        if (scene.scene_data.walkable_map[idx] == 1) {

            if(!entity_in_spot(tx*s->src_info.tile_dimensions[0], ty*s->src_info.tile_dimensions[1])){
                *out_tx = tx;
                *out_ty = ty;
                return true;
            }
        }
    }

    //fallback algo
    for (int r = min_radius; r <= max_radius; r++) {
        for (int dy = -r; dy <= r; dy++) {
            for (int dx = -r; dx <= r; dx++) {
                if (abs(dx) + abs(dy) != r) continue;
                int tx = ox + dx;
                int ty = oy + dy;
                if (tx < 0 || ty < 0 || tx >= map_w || ty >= map_h) continue;

                int idx = ty * map_w + tx;
                if (scene.scene_data.walkable_map[idx] == 1) {
                    if(!entity_in_spot(tx*s->src_info.tile_dimensions[0], ty*s->src_info.tile_dimensions[1])){
                        *out_tx = tx;
                        *out_ty = ty;
                        return true;
                    }
                }
            }
        }
    }

    return false;
}

void cancel_entity_path(game_entity_t *ent){
    ent->path.active = false;
    ent->path.count = 0;
    ent->path.current_index = 0;
    ent->velocity_x = 0;
    ent->velocity_y = 0;
    
    if(ent->scene_transition.phase == TRANSITION_PHASE_PATHING){
        ent->scene_transition.phase = TRANSITION_PHASE_NONE;
    }

    if(ent->hold.phase == HOLD_PHASE_PATH_TO_TARGET){
        ent->hold.phase = HOLD_PHASE_NONE;
    }

    ent->bin.phase = BIN_PHASE_NONE;
}

void set_tile_walkable(int16_t x, int16_t y, bool walkable){
    scene_definition_t *s = &scene.scene_data;
    if (x < 0 || x >= s->dimensions[0] || y < 0 || y >= s->dimensions[1]) {
        return;
    }

    int idx = y * s->dimensions[0] + x;
    if ((s->walkable_map[idx] == 1) != walkable) {
        s->walkable_map[idx] = walkable ? 1 : 0;
        
        ESP_LOGI(TAG, "Tile [%d, %d] walkability set to %s. Refreshing paths.", 
                 x, y, walkable ? "walkable" : "blocked");
        
        refresh_all_paths();
    }
}

//the pathing situation has changed, recalculate path for all entities current moving
void refresh_all_paths(){
    for(int i = 0; i < MAX_ENTITIES; i++){
        if(scene.entities[i].active && scene.entities[i].path.active){
            refresh_entity_path(&scene.entities[i]);
        }
    }
}

void refresh_entity_path(game_entity_t *ent){
    if (!ent || !ent->path.active || ent->path.count == 0) {
        return;
    }

    coord_t goal = ent->path.steps[ent->path.count - 1];
    int16_t tile_w = scene.scene_data.src_info.tile_dimensions[0];
    int16_t tile_h = scene.scene_data.src_info.tile_dimensions[1];
    int16_t target_tile_x = goal.x / tile_w;
    int16_t target_tile_y = goal.y / tile_h;

    bool still_possible = find_path(ent, target_tile_x, target_tile_y);
    if (!still_possible) {
        ESP_LOGW(TAG, "Path for %s is no longer valid. Cancelling.", ent->def->name);
        cancel_entity_path(ent);
    }
}