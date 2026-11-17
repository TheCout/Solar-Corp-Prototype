#include "orbit_renderer.h"
#include "raylib.h"
#include <rlgl.h>

Shader shader;
int loc_resolution;
int loc_thickness;

static float _resolution[2];

static void draw_points(Vector2* points, int point_count, Color color) {
    if (point_count < 2) return;

    float hw = _resolution[0] * 0.5f;
    float hh = _resolution[1] * 0.5f;

    for (int i = 0; i < point_count - 1; i++) {
        Vector2 start = {
            hw + _resolution[0] * points[i].x,
            hh - _resolution[1] * points[i].y
        };
        Vector2 end = {
            hw + _resolution[0] * points[i + 1].x,
            hh - _resolution[1] * points[i + 1].y
        };
        DrawLineEx(start, end, 2.0f, color);
    }
}

static void extrude_points_render(Vector2* points, int point_count, float thickness, Color color, bool closed_loop) {
    if (point_count < 2) return;

    float res[2] = { (float)GetScreenWidth(), (float)GetScreenHeight() };
    SetShaderValue(shader, loc_resolution, res, SHADER_UNIFORM_VEC2);
    SetShaderValue(shader, loc_thickness, &thickness, SHADER_UNIFORM_FLOAT);

    BeginShaderMode(shader);
    rlBegin(RL_QUADS);
    rlColor4ub(color.r, color.g, color.b, color.a);

    // If closedLoop is true (e.g. full ellipse), emitpoint_count+ 1 vertices to seal the seam
    size_t count = closed_loop ? point_count + 1 : point_count;

    for (size_t i = 0; i < count; i++) {
        // Indices for segment start (A) and segment end (B)
        size_t idxA = i;
        size_t idxB = (i + 1) % point_count;

        size_t idxPrevA = (idxA == 0) ? (closed_loop ? point_count - 1 : 0) : idxA - 1;
        size_t idxNextB = (idxB ==point_count - 1) ? (closed_loop ? 0 :point_count - 1) : idxB + 1;

        Vector2 pA     = points[idxA];
        Vector2 pB     = points[idxB];
        Vector2 pPrevA = points[idxPrevA];
        Vector2 pNextB = points[idxNextB];

        // Emit 4 vertices forming one quad segment (Counter-Clockwise)
        // Start Left (side = -1.0f)
        rlNormal3f(pPrevA.x, pPrevA.y, -1.0f);
        rlTexCoord2f(pB.x, pB.y);
        rlVertex3f(pA.x, pA.y, 0.0f);

        // Start Right (side = +1.0f)
        rlNormal3f(pPrevA.x, pPrevA.y, +1.0f);
        rlTexCoord2f(pB.x, pB.y);
        rlVertex3f(pA.x, pA.y, 0.0f);

        // End Right (side = +1.0f)
        rlNormal3f(pA.x, pA.y, +1.0f);
        rlTexCoord2f(pNextB.x, pNextB.y);
        rlVertex3f(pB.x, pB.y, 0.0f);

        // End Left (side = -1.0f)
        rlNormal3f(pA.x, pA.y, -1.0f);
        rlTexCoord2f(pNextB.x, pNextB.y);
        rlVertex3f(pB.x, pB.y, 0.0f);
    }

    rlEnd();
    EndShaderMode();
}

void orbit_load_renderer_shader(
    const char* vs_path,
    const char* fs_path,
    float resolution[2],
    float thickness) {
     shader = LoadShader(vs_path, fs_path);
     loc_resolution = GetShaderLocation(shader, "resolution");
     loc_thickness  = GetShaderLocation(shader, "thickness");
     SetShaderValue(shader, loc_resolution, resolution, SHADER_UNIFORM_VEC2);
     SetShaderValue(shader, loc_thickness, &thickness, SHADER_UNIFORM_FLOAT);
     _resolution[0] = resolution[0];
     _resolution[1] = resolution[1];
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

    vec2d double_precision_points[resolution];
    Vector2 points[resolution];
    int point_count = orbit_generate_points(orbit, anglea, angleb, resolution, double_precision_points);

    if (IsKeyPressed(KEY_F4)) {
        TraceLog(LOG_INFO, "Print orbit vertices");
    }
    for (int i = 0; i < point_count; i++) {
        points[i].x = (double_precision_points[i].x - camera->transform.world_position.x) / camera->width;
        points[i].y = (double_precision_points[i].y - camera->transform.world_position.y) / camera->height;

        if (IsKeyPressed(KEY_F4)) {
            TraceLog(LOG_INFO, "%i Pos: {%.6f, %.6f}", i, double_precision_points[i].x, double_precision_points[i].y);
        }
    }

    draw_points(points, point_count, MAGENTA);
    //extrude_points_render(points, point_count, 2.0f, RAYWHITE, false);
}
