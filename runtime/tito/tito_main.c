#include "tito_host.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

static void capture(Host *h) {
    if (h->capture[0]) {
        SDL_Surface *surface=SDL_CreateRGBSurfaceWithFormatFrom(h->pixels,800,600,32,800*4,SDL_PIXELFORMAT_ARGB8888);
        if (!surface||SDL_SaveBMP(surface,h->capture)!=0) { fprintf(stderr,"Capture: %s\n",SDL_GetError()); h->failed=1; }
        SDL_FreeSurface(surface);
    }
}
static void cleanup(Host *h) {
    unsigned i;
    if (h->audio) SDL_CloseAudioDevice(h->audio);
    for (i=0;i<TITO_OBJECTS;++i) tito_free_model(h->objects[i].model);
    for (i=0;i<TITO_MEDIA;++i) { SDL_FreeWAV(h->sounds[i].data); if (h->files[i]) fclose(h->files[i]); }
    for (i=0;i<h->texture_count;++i) SDL_FreeSurface(h->textures[i].surface);
    if (h->trace) fclose(h->trace);
    if (h->input_script) fclose(h->input_script);
    tito_dispose(h->program); free(h->program);
    free(h->pixels); free(h->depth);
    SDL_DestroyTexture(h->screen); SDL_DestroyRenderer(h->renderer); SDL_DestroyWindow(h->window);
    free(h); SDL_Quit();
}
void tito_present(Host *h) {
    SDL_UpdateTexture(h->screen,NULL,h->pixels,800*4);
    SDL_SetRenderDrawColor(h->renderer,0,0,0,255); SDL_RenderClear(h->renderer);
    SDL_RenderCopy(h->renderer,h->screen,NULL,NULL);
    if (h->touch) tito_buttons(h);
    SDL_RenderPresent(h->renderer);
}
static void frame(void *context) {
    Host *h=(Host *)context;
    Tito *t=h->program;
    uint32_t start=SDL_GetTicks();
#ifndef __EMSCRIPTEN__
    uint32_t elapsed;
#endif
    h->now_ms=h->fast?h->now_ms+(uint32_t)(1000/h->rate):start;
    h->last_frame=h->now_ms;
    tito_events(h);
    if (h->wait_key&&h->any_key) h->wait_key=0;
    if (!h->wait_key&&(int32_t)(h->now_ms-h->wait_until)>=0) {
        h->wait_until=h->now_ms;
        t->yielded=0; tito_program_step(t,4000);
    }
    tito_render(h); tito_present(h);
    ++h->frames;
    if (h->trace) fprintf(h->trace,"{\"frame\":%d,\"pc\":%u,\"line\":%u,\"level\":%d,\"speed\":%d,\"distance\":%d,\"lane\":%d,\"offset\":%d,\"action\":%d,\"falling\":%d,\"animation\":%.3f}\n",
        h->frames,t->pc,t->source_line,tito_i(t,3005),tito_i(t,3012),tito_i(t,3013),tito_i(t,3015),tito_i(t,3014),tito_i(t,3018),tito_i(t,3019),h->objects[34].frame);
    if (t->halted||h->quit||(h->frame_limit&&h->frames>=h->frame_limit)) {
        capture(h); h->quit=1;
#ifdef __EMSCRIPTEN__
        emscripten_cancel_main_loop();
#endif
        return;
    }
#ifndef __EMSCRIPTEN__
    elapsed=SDL_GetTicks()-start;
    if (!h->fast&&elapsed<1000u/(unsigned)h->rate) SDL_Delay(1000u/(unsigned)h->rate-elapsed);
#endif
}
int main(int argc,char **argv) {
    Host *h;
    SDL_AudioSpec wanted={0};
    const char *asset_path=NULL,*save_path=NULL,*trace_path=NULL,*input_path=NULL;
    char *pref=NULL;
    int i,window_width=800,window_height=600;
#ifndef __EMSCRIPTEN__
    int result;
#endif
    h=(Host *)calloc(1,sizeof(*h));
    if (!h) return 1;
    h->program=(Tito *)calloc(1,sizeof(Tito));
    h->pixels=(uint32_t *)calloc(800*600,4); h->depth=(float *)calloc(800*600,sizeof(float));
    if (!h->program||!h->pixels||!h->depth) { free(h->program); free(h->pixels); free(h->depth); free(h); return 1; }
    h->program->host=h; h->rate=45; h->near_z=1; h->far_z=50000; h->ambient=1;
    h->target=vec3(0,0,1); h->light=vec3(0,1500,2000);
#if defined(__ANDROID__) || defined(__IPHONEOS__)
    h->touch=1;
#endif
    for (i=1;i<argc;++i) {
        if (!strcmp(argv[i],"--assets")&&i+1<argc) asset_path=argv[++i];
        else if (!strcmp(argv[i],"--save")&&i+1<argc) save_path=argv[++i];
        else if (!strcmp(argv[i],"--trace")&&i+1<argc) trace_path=argv[++i];
        else if (!strcmp(argv[i],"--input")&&i+1<argc) input_path=argv[++i];
        else if (!strcmp(argv[i],"--capture")&&i+1<argc) snprintf(h->capture,sizeof(h->capture),"%s",argv[++i]);
        else if (!strcmp(argv[i],"--frames")&&i+1<argc) h->frame_limit=atoi(argv[++i]);
        else if (!strcmp(argv[i],"--test-level")&&i+1<argc) h->test_level=atoi(argv[++i]);
        else if (!strcmp(argv[i],"--headless")) h->headless=1;
        else if (!strcmp(argv[i],"--fast")) h->fast=1;
        else if (!strcmp(argv[i],"--buttons")) h->touch=1;
        else if (!strcmp(argv[i],"--size")&&i+2<argc) { window_width=atoi(argv[++i]); window_height=atoi(argv[++i]); }
        else { fprintf(stderr,"Usage: %s [--assets DIR] [--save DIR] [--buttons] [--size WIDTH HEIGHT] [--headless] [--fast] [--frames N] [--test-level 1..6] [--trace FILE] [--capture BMP] [--input FILE]\n",argv[0]); return 1; }
    }
    if (h->test_level<0||h->test_level>6) { fprintf(stderr,"Invalid test level\n"); return 1; }
    if (window_width<1||window_height<1) { fprintf(stderr,"Invalid window size\n"); return 1; }
    if (h->headless) { SDL_setenv("SDL_VIDEODRIVER","dummy",1); SDL_setenv("SDL_AUDIODRIVER","dummy",1); }
    SDL_SetHint(SDL_HINT_ORIENTATIONS,"LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"linear");
    if (SDL_Init(SDL_INIT_VIDEO|SDL_INIT_AUDIO|SDL_INIT_EVENTS|SDL_INIT_TIMER)!=0) {
        fprintf(stderr,"SDL: %s\n",SDL_GetError()); return 1;
    }
    if (asset_path) snprintf(h->assets,sizeof(h->assets),"%s",asset_path);
    else {
        char *base=SDL_GetBasePath();
        snprintf(h->assets,sizeof(h->assets),"%sassets",base?base:""); SDL_free(base);
    }
    if (!save_path) { pref=SDL_GetPrefPath("TitoRecomp","TitoMineCartRacing"); save_path=pref?pref:"."; }
    snprintf(h->save,sizeof(h->save),"%s",save_path); SDL_free(pref);
    if (trace_path) { h->trace=fopen(trace_path,"w"); if (!h->trace) { fprintf(stderr,"Cannot open trace\n"); return 1; } }
    if (input_path) {
        h->input_script=fopen(input_path,"r");
        if (!h->input_script||fscanf(h->input_script,"%d %d %d",&h->input_frame,&h->input_button,&h->input_down)!=3) {
            fprintf(stderr,"Cannot read input script\n"); return 1;
        }
        h->touch=1;
    }
    h->window=SDL_CreateWindow("Tito Mine Cart Racing — C recompilation",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,window_width,window_height,
        SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI|(h->headless?SDL_WINDOW_HIDDEN:0));
    h->renderer=SDL_CreateRenderer(h->window,-1,h->headless?SDL_RENDERER_SOFTWARE:0);
    if (!h->window||!h->renderer) { fprintf(stderr,"Window: %s\n",SDL_GetError()); cleanup(h); return 1; }
    SDL_RenderSetLogicalSize(h->renderer,800,600);
    h->screen=SDL_CreateTexture(h->renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,800,600);
    if (!h->screen) { fprintf(stderr,"Screen: %s\n",SDL_GetError()); cleanup(h); return 1; }
    wanted.freq=48000; wanted.format=AUDIO_S16SYS; wanted.channels=2; wanted.samples=1024;
    wanted.callback=tito_audio; wanted.userdata=h;
    h->audio=SDL_OpenAudioDevice(NULL,0,&wanted,NULL,0);
    if (h->audio) SDL_PauseAudioDevice(h->audio,0);
    else fprintf(stderr,"Audio unavailable: %s\n",SDL_GetError());
    tito_program_init(h->program); h->last_frame=h->fast?0:SDL_GetTicks();
#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop_arg(frame,h,h->rate,1);
    return 0;
#else
    while (!h->quit) frame(h);
    result=h->failed?1:0;
    printf("Tito: %d frames, original line %u, level %d, distance %d\n",h->frames,h->program->source_line,tito_i(h->program,3005),tito_i(h->program,3013));
    cleanup(h); return result;
#endif
}
