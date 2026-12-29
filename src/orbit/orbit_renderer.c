#include "orbit_renderer.h"
#include "raylib.h"
#include <rlgl.h>
#include <stdlib.h>
#include <string.h>


typedef struct s_segment {
    Vector2 prev;
    Vector2 curr;
    Vector2 next;
} segment;


static void copy_str(char *dst, size_t dst_size, const char *src) {
    if (dst_size == 0) return;

    size_t len = strlen(src);
    if (len >= dst_size) {
        len = dst_size - 1; // Truncate to fit '\0'
    }
    memcpy(dst, src, len);
    dst[len] = '\0';
}


static inline void print_segment(const segment* seg) {
    TraceLog(LOG_INFO, "{\n\tPrev: {%.4f, %.4f}\n\tCurr: {%.4f, %.4f}\n\tNext: {%.4f, %.4f}\n}",
        seg->prev.x, seg->prev.y, seg->curr.x, seg->curr.y, seg->next.x, seg->next.y);
}


float screen_resolution[2];
float drawing_thickness;

char vertex_shader_path[255];
char fragment_shader_path[255];

long last_mod_time_vs;
long last_mod_time_fs;
int hot_reload = 0;

Shader shader;
int loc_resolution;
int loc_thickness;


static int generate_segments(Vector2* points, int point_count, segment** out_segments) {
    int segment_count = point_count * 2;
    segment* segments = (segment*)malloc(sizeof(segment) * segment_count);

    if (segments == NULL) {
        TraceLog(LOG_ERROR, "Could not allocate memory\n");
        return -1;
    }

    for (int i = 0; i < point_count; i++) {
        Vector2 curr = points[i];
        Vector2 prev = (i == 0)
            ? (Vector2) {
                2.0f * curr.x - points[1].x,
                2.0f * curr.y - points[1].y
            }
            : points[i - 1];
        Vector2 next = (i == point_count - 1)
            ? (Vector2) {
                2.0f * curr.x - points[point_count - 2].x,
                2.0f * curr.y - points[point_count - 2].y
            }
            : points[i + 1];

        segments[i * 2] = (segment) {
            .curr = curr,
            .next = next,
            .prev = prev
        };
        segments[i * 2 + 1] = (segment) {
            .curr = curr,
            .next = next,
            .prev = prev
        };
    }
    *out_segments = segments;
    return segment_count;
}

static void draw_points(Vector2* points, int point_count, Color color) {
    if (point_count < 2) return;

    float res[2] = { (float)GetScreenWidth(), (float)GetScreenHeight() };
    float hw = res[0] * 0.5f;
    float hh = res[1] * 0.5f;

    for (int i = 0; i < point_count - 1; i++) {
        Vector2 start = {
            hw + res[0] * points[i].x,
            hh - res[1] * points[i].y
        };
        Vector2 end = {
            hw + res[0] * points[i + 1].x,
            hh - res[1] * points[i + 1].y
        };
        DrawLineEx(start, end, 2.0f, color);
    }
}

static void test_render(Color color, float size) {
    BeginShaderMode(shader);
    rlBegin(RL_TRIANGLES);
    rlColor4ub(color.r, color.g, color.b, color.a);
    float hsize = size * 0.5f;

    // BOTTOM LEFT
    rlNormal3f(-0.71f, 0.71f, 1.0f);
    rlTexCoord2f(0.0f, 1.0f);
    rlVertex3f(-hsize, -hsize, 0.0f);

    // TOP RIGHT
    rlNormal3f(0.71f, -0.71f, 1.0f);
    rlTexCoord2f(1.0f, 0.0f);
    rlVertex3f(hsize, hsize, 0.0f);

    // TOP LEFT
    rlNormal3f(-0.71f, -0.71f, 1.0f);
    rlTexCoord2f(0.0f, 0.0f);
    rlVertex3f(-hsize, hsize, 0.0f);


    // BOTTOM LEFT
    rlNormal3f(-0.71f, 0.71f, -1.0f);
    rlTexCoord2f(0.0f, 1.0f);
    rlVertex3f(-hsize, -hsize, 0.0f);

    // TOP RIGHT
    rlNormal3f(0.71f, -0.71f, -1.0f);
    rlTexCoord2f(1.0f, 0.0f);
    rlVertex3f(hsize, hsize, 0.0f);

    // BOTTOM RIGHT
    rlNormal3f(0.71f, 0.71f, -1.0f);
    rlTexCoord2f(1.0f, 1.0f);
    rlVertex3f(hsize, -hsize, 0.0f);

    rlEnd();
    EndShaderMode();
}

static void draw_segments(
    segment* segments,
    int point_count,
    Color color,
    bool closed_loop) {

    if (segments == NULL || point_count < 2) return;

    BeginShaderMode(shader);
    rlBegin(RL_TRIANGLES);

    for (size_t i = 0; i < point_count - 1; i++) {
        segment l0 = segments[i * 2 + 0];
        segment r0 = segments[i * 2 + 1];
        segment l1 = segments[(i + 1) * 2 + 0];
        segment r1 = segments[(i + 1) * 2 + 1];

        // Triangle 1
        rlColor4f(l0.prev.x, l0.prev.y, 0.0f, 0.0);
        rlTexCoord2f(l0.next.x, l0.next.y);
        rlVertex3f(l0.curr.x, l0.curr.y, 0.0f);

        rlColor4f(r0.prev.x, r0.prev.y, 1.0f, 0.0);
        rlTexCoord2f(r0.next.x, r0.next.y);
        rlVertex3f(r0.curr.x, r0.curr.y, 0.0f);

        rlColor4f(l1.prev.x, l1.prev.y, 0.0f, 0.0);
        rlTexCoord2f(l1.next.x, l1.next.y);
        rlVertex3f(l1.curr.x, l1.curr.y, 0.0f);

        // Triangle 2
        rlColor4f(l1.prev.x, l1.prev.y, 0.0f, 0.0);
        rlTexCoord2f(l1.next.x, l1.next.y);
        rlVertex3f(l1.curr.x, l1.curr.y, 0.0f);

        rlColor4f(r0.prev.x, r0.prev.y, 1.0f, 0.0);
        rlTexCoord2f(r0.next.x, r0.next.y);
        rlVertex3f(r0.curr.x, r0.curr.y, 0.0f);

        rlColor4f(r1.prev.x, r1.prev.y, 1.0f, 0.0);
        rlTexCoord2f(r1.next.x, r1.next.y);
        rlVertex3f(r1.curr.x, r1.curr.y, 0.0f);
    }

    rlEnd();
    EndShaderMode();
}

void orbit_load_renderer_shader(
    const char* vs_path,
    const char* fs_path,
    float resolution[2],
    float thickness,
    int _hot_reload) {
    screen_resolution[0] = resolution[0];
    screen_resolution[1] = resolution[1];
    drawing_thickness = thickness;

    last_mod_time_vs = GetFileModTime(vs_path);
    last_mod_time_fs = GetFileModTime(fs_path);
    shader = LoadShader(vs_path, fs_path);
    loc_resolution = GetShaderLocation(shader, "resolution");
    loc_thickness  = GetShaderLocation(shader, "thickness");
    hot_reload = _hot_reload;
    SetShaderValue(shader, loc_resolution, resolution, SHADER_UNIFORM_VEC2);
    SetShaderValue(shader, loc_thickness, &thickness, SHADER_UNIFORM_FLOAT);
    copy_str(vertex_shader_path, sizeof(vertex_shader_path), vs_path);
    copy_str(fragment_shader_path, sizeof(fragment_shader_path), fs_path);
}

void orbit_unload_renderer_shader() {
    UnloadShader(shader);
}

int orbit_generate_points(const orbit* my_orbit, double anglea, double angleb, int resolution, vec2d* points) {
    double angle = anglea;
    double amplitude = angleb - anglea;
    double delta_angle = amplitude / (double)(resolution - 1);

    double semi_latus = my_orbit->semi_major_axis * (1 - my_orbit->eccentricity*my_orbit->eccentricity);
    semi_latus = fabs(semi_latus);

    for (int i = 0; i < resolution; i++) {
        angle = anglea + delta_angle * i;
        double radius = semi_latus / (1 + my_orbit->eccentricity * cos(angle));
        points[i] = (vec2d) {
            .x = radius * cos(angle + my_orbit->argument_of_periapsis),
            .y = radius * sin(angle + my_orbit->argument_of_periapsis)
        };
    }
    return resolution;
}

void orbit_render(
    const orbit* orbit,
    const struct game_camera* camera,
    double anglea,
    double angleb,
    int resolution) {

    if (hot_reload == 1) {
        long current_mod_time_vs = GetFileModTime(vertex_shader_path);
        long current_mod_time_fs = GetFileModTime(fragment_shader_path);
        if (current_mod_time_vs != last_mod_time_vs || current_mod_time_fs != last_mod_time_fs) {
            Shader updated_shader = LoadShader(vertex_shader_path, fragment_shader_path);

            if (IsShaderReady(updated_shader)) {
                shader = updated_shader;
                loc_resolution = GetShaderLocation(shader, "resolution");
                loc_thickness  = GetShaderLocation(shader, "thickness");
                SetShaderValue(shader, loc_resolution, screen_resolution, SHADER_UNIFORM_VEC2);
                SetShaderValue(shader, loc_thickness, &drawing_thickness, SHADER_UNIFORM_FLOAT);
                last_mod_time_vs = current_mod_time_vs;
                last_mod_time_fs = current_mod_time_fs;
            }
        }
    }

    vec2d double_precision_points[resolution];
    Vector2 points[resolution];
    int point_count = orbit_generate_points(orbit, anglea, angleb, resolution, double_precision_points);

    for (int i = 0; i < point_count; i++) {
        points[i].x = 2.f * (double_precision_points[i].x - camera->transform.world_position.x) / camera->width;
        points[i].y = 2.f * (double_precision_points[i].y - camera->transform.world_position.y) / camera->height;
    }

    segment* segments = NULL;
    int segment_count = generate_segments(points, point_count, &segments);
    draw_segments(segments, point_count, MAGENTA, 0);

    if (IsKeyPressed(KEY_F4)) {
        for (int i = 0; i < segment_count; i++) {
            TraceLog(LOG_INFO, "Segment %i:", i);
            print_segment(&segments[i]);
        }
    }

    if (segments != NULL) {
        free(segments);
        segments = NULL;
    }
}
