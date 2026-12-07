#ifndef TITO_HOST_H
#define TITO_HOST_H
#include "tito_runtime.h"
#include <SDL.h>
#include <stdio.h>

#define TITO_WIDTH 800
#define TITO_HEIGHT 600
#define TITO_OBJECTS 10001
#define TITO_MEDIA 64
#define TITO_TEXTURES 128

typedef struct { float x, y, z; } Vec3;
typedef struct { float m[16]; } Mat4;
typedef struct { float x,y,z,nx,ny,nz,u,v; } Vertex;
typedef struct Texture {
    char path[512];
    SDL_Surface *surface;
} Texture;
typedef struct Part {
    unsigned vertices, triangles, frames;
    Vertex *vertex;
    uint32_t *index;
    Mat4 *matrix;
    float color[4];
    Texture *texture;
} Part;
typedef struct Model { unsigned count; Part *parts; } Model;
typedef struct Object {
    Model *model;
    Vec3 position, scale;
    float yaw, frame, start, end, speed, scroll_u, scroll_v;
    int hidden, locked, playing, loop, transparent, unlit, fog, polygon, last_hit;
    Texture *texture;
} Object;
typedef struct Sound {
    Uint8 *data;
    Uint32 bytes, cursor;
    int playing, loop, volume;
} Sound;
typedef struct Host {
    Tito *program;
    Object objects[TITO_OBJECTS];
    Texture textures[TITO_TEXTURES];
    unsigned texture_count;
    Texture *images[TITO_MEDIA], *bitmaps[TITO_MEDIA], *logo;
    Sound sounds[TITO_MEDIA];
    FILE *files[TITO_MEDIA];
    Uint8 file_writable[TITO_MEDIA];
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *screen;
    SDL_AudioDeviceID audio;
    uint32_t *pixels;
    float *depth;
    Vec3 camera, target, light;
    float near_z, far_z, fog_distance, ambient;
    uint32_t backdrop, fog_color;
    int fog, rate, quit, any_key, left, right, jump, enter, escape, scancode;
    int touch, headless, fast, frame_limit, test_level, wait_key, frames, failed;
    int mouse_button;
    struct { SDL_FingerID id; int active, button; } fingers[10];
    uint32_t wait_until, last_frame, now_ms;
    char assets[1024], save[1024], capture[1024];
    FILE *trace;
    FILE *input_script;
    int input_frame, input_button, input_down;
} Host;

Vec3 vec3(float x, float y, float z);
Vec3 vsub(Vec3 a, Vec3 b);
Vec3 vcross(Vec3 a, Vec3 b);
float vdot(Vec3 a, Vec3 b);
Vec3 vnorm(Vec3 v);
Vec3 transform(Mat4 m, Vec3 p);
Mat4 object_matrix(const Object *o);
Mat4 part_matrix(const Part *p, float frame);
Mat4 multiply(Mat4 a, Mat4 b);
Texture *tito_texture(Host *h, const char *path);
Model *tito_model(Host *h, const char *path);
void tito_free_model(Model *m);
void tito_asset_path(Host *h, char *out, size_t capacity, const char *name, const char *suffix);
void tito_render(Host *h);
int tito_collision(Host *h, int a, int b);
void tito_animate(Host *h);
void tito_present(Host *h);
void tito_events(Host *h);
void tito_audio(void *context, Uint8 *stream, int length);
void tito_buttons(Host *h);
int tito_button_at(Host *h, float x, float y);
#endif
