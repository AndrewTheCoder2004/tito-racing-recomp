#include "tito_host.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <math.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

static Object *object(Host *h,int id) {
    if (id<1||id>=TITO_OBJECTS) { tito_fail(h->program,"Object ID out of range"); return &h->objects[0]; }
    return &h->objects[id];
}
static int media(int id) { return id>=0&&id<TITO_MEDIA; }
static Texture *bitmap(Host *h,const char *name) {
    char absolute[1600];
    tito_asset_path(h,absolute,sizeof(absolute),name,".bmp");
    return tito_texture(h,absolute+strlen(h->assets)+1);
}
static void sound_load(Host *h,int id,const char *name) {
    SDL_AudioSpec spec;
    Uint8 *data=NULL;
    Uint32 length=0;
    char path[1600];
    if (!media(id)) { tito_fail(h->program,"Sound ID out of range"); return; }
    tito_asset_path(h,path,sizeof(path),name,".wav");
    if (!SDL_LoadWAV(path,&spec,&data,&length)||spec.format!=AUDIO_S16LSB||spec.channels!=2||spec.freq!=48000) {
        SDL_FreeWAV(data); tito_fail(h->program,"Cannot load converted PCM sound"); return;
    }
    if (h->audio) SDL_LockAudioDevice(h->audio);
    SDL_FreeWAV(h->sounds[id].data);
    memset(&h->sounds[id],0,sizeof(Sound));
    h->sounds[id].data=data; h->sounds[id].bytes=length; h->sounds[id].volume=100;
    if (h->audio) SDL_UnlockAudioDevice(h->audio);
}
void tito_audio(void *context,Uint8 *stream,int length) {
    Host *h=(Host *)context;
    int sample,id;
    memset(stream,0,(size_t)length);
    for (sample=0;sample<length/2;++sample) {
        int sum=0;
        for (id=0;id<TITO_MEDIA;++id) {
            Sound *s=&h->sounds[id];
            int16_t value;
            if (!s->playing||!s->data||s->bytes<2) continue;
            if (s->cursor>=s->bytes) {
                if (s->loop) s->cursor=0;
                else { s->playing=0; continue; }
            }
            value=(int16_t)((unsigned)s->data[s->cursor]|((unsigned)s->data[s->cursor+1]<<8));
            sum+=value*s->volume/100; s->cursor+=2;
        }
        if (sum>32767) sum=32767;
        if (sum<-32768) sum=-32768;
        { int16_t value=(int16_t)sum; memcpy(stream+sample*2,&value,2); }
    }
}
static void save_name(Host *h,char *path,size_t size,const char *name) {
    const char *base=name; size_t i;
    for (i=0;name[i];++i) if (name[i]=='/'||name[i]=='\\') base=name+i+1;
    snprintf(path,size,"%s/%s",h->save,base);
}
void tito_command(Tito *t,unsigned op,const unsigned *args) {
    Host *h=(Host *)t->host;
    int a=0,b=0;
    Object *o;
    char path[1600],buffer[256];
#define I(n) tito_i(t,args[n])
#define F(n) tito_f(t,args[n])
#define S(n) tito_string(t,args[n])
#define SET(n,value) (t->cells[args[n]].u=(uint32_t)(value))
    switch (op) {
    case 212: h->logo=NULL; break;
    case 213: t->halted=1; break;
    case 219: a=I(0); if (media(a)) h->images[a]=h->bitmaps[a]; break;
    case 224: SDL_ShowCursor(h->touch?SDL_ENABLE:SDL_DISABLE); break;
    case 250: SET(0,h->scancode); break;
    case 259: h->wait_key=1; t->yielded=1; break;
    case 312: snprintf(buffer,sizeof(buffer),"%d",I(1)); tito_set_string(t,args[0],buffer); break;
    case 321: tito_set_float(t,args[0],strtof(S(1),NULL)); break;
    case 390: a=I(1); SET(0,a>=0 ? rand()%((unsigned)a+1):0); break;
    case 391: SET(0,((uint32_t)(I(1)&255)<<16)|((uint32_t)(I(2)&255)<<8)|(I(3)&255)); break;
    case 403: tito_animate(h); t->yielded=1; break;
    case 407: h->rate=I(0)>0?I(0):60; break;
    case 410: h->wait_until=h->now_ms+(uint32_t)(I(0)>0?I(0):0); t->yielded=1; break;
    case 1001: h->logo=bitmap(h,S(0)); break;
    case 1002: a=I(1); if (media(a)) h->bitmaps[a]=bitmap(h,S(0)); break;
    case 1009: a=I(0); if (media(a)) h->bitmaps[a]=NULL; break;
    case 1051: a=I(1); SET(0,media(a)&&h->bitmaps[a]!=NULL); break;
    case 1501: if (I(0)!=800||I(1)!=600) tito_fail(t,"Unexpected original display size"); break;
    case 3001: sound_load(h,I(1),S(0)); break;
    case 3003: case 3004: case 3007: case 3008:
        a=I(0);
        if (!media(a)) { tito_fail(t,"Sound ID out of range"); break; }
        if (h->audio) SDL_LockAudioDevice(h->audio);
        if (op==3003) { h->sounds[a].cursor=0; h->sounds[a].playing=1; h->sounds[a].loop=0; }
        if (op==3004) h->sounds[a].playing=0;
        if (op==3007) { h->sounds[a].loop=1; h->sounds[a].playing=1; }
        if (op==3008) { b=I(1); h->sounds[a].volume=b<0?0:(b>100?100:b); }
        if (h->audio) SDL_UnlockAudioDevice(h->audio);
        break;
    case 4503: SET(0,h->left); break;
    case 4504: SET(0,h->right); break;
    case 4507: SET(0,h->enter); break;
    case 4508: SET(0,h->jump); break;
    case 4510: SET(0,h->escape); break;
    case 7000:
        o=object(h,I(1)); tito_free_model(o->model); memset(o,0,sizeof(*o));
        o->scale=vec3(1,1,1); o->speed=25; o->fog=1;
        o->model=tito_model(h,S(0)); h->logo=NULL; break;
    case 7009: o=object(h,I(0)); tito_free_model(o->model); memset(o,0,sizeof(*o)); break;
    case 7021: object(h,I(0))->position=vec3(F(1),F(2),F(3)); break;
    case 7023: object(h,I(0))->hidden=1; break;
    case 7024: object(h,I(0))->hidden=0; break;
    case 7030: object(h,I(0))->yaw=F(1); break;
    case 7031: object(h,I(0))->scale=vec3(F(1)/100,F(2)/100,F(3)/100); break;
    case 7032: object(h,I(0))->locked=1; break;
    case 7035: a=I(1); if (media(a)) object(h,I(0))->texture=h->images[a]; break;
    case 7040: case 7049:
        o=object(h,I(0)); o->transparent=I(2)!=0; o->unlit=I(5)==0;
        if (op==7049) o->fog=I(6)!=0;
        break;
    case 7051: h->camera=vec3(F(0),F(1),F(2)); break;
    case 7052: h->target=vec3(F(0),F(1),F(2)); break;
    case 7061: break; /* Global collision enable: queries below are explicit. */
    case 7071: object(h,I(0))->polygon=1; break;
    case 7081: h->near_z=F(0); h->far_z=F(1); break;
    case 7084: case 7085: break; /* Every camera position is set by the recovered program. */
    case 7201: o=object(h,I(0)); o->scroll_u+=F(1); o->scroll_v+=F(2); break;
    case 7301: case 7302: break;
    case 7305: h->light=vec3(F(1),F(2),F(3)); break;
    case 7315: break; /* Point light direction does not affect this shader. */
    case 7511: a=I(1); SET(0,a>0&&a<TITO_OBJECTS&&h->objects[a].model!=NULL); break;
    case 7519: case 7520:
        a=I(1); b=tito_collision(h,a,I(2));
        if (op==7519) { o=object(h,a); SET(0,b&&!o->last_hit); o->last_hit=b; }
        else SET(0,b);
        break;
    case 7601: object(h,I(0))->playing=0; break;
    case 7605: object(h,I(0))->speed=(float)I(1); break;
    case 7606: case 7609:
        o=object(h,I(0)); o->start=(float)I(1); o->end=(float)I(2);
        o->frame=o->start; o->playing=1; o->loop=op==7606; break;
    case 7618: break; /* Tito uses a zero yaw when fixing the pivot. */
    case 7651: SET(0,object(h,I(1))->playing); break;
    case 7653: tito_set_float(t,args[0],object(h,I(1))->frame); break;
    case 7901: h->fog=1; break;
    case 7903: h->fog_distance=(float)I(0); break;
    case 7904: h->fog_color=(uint32_t)I(0); break;
    case 7911: h->ambient=I(0)/100.0f; break;
    case 7921: break;
    case 7924: h->backdrop=(uint32_t)I(0); break;
    case 8022: save_name(h,path,sizeof(path),S(0)); remove(path); break;
    case 8041: case 8042:
        a=I(0);
        if (!media(a)) { tito_fail(t,"File ID out of range"); break; }
        if (h->files[a]) fclose(h->files[a]);
        save_name(h,path,sizeof(path),S(1));
        h->files[a]=fopen(path,op==8041?"rb":"wb");
        h->file_writable[a]=op==8042;
        if (!h->files[a]&&op==8041) {
            tito_asset_path(h,path,sizeof(path),S(1),""); h->files[a]=fopen(path,"rb");
        }
        if (!h->files[a]) tito_fail(t,"Cannot open progress file");
        break;
    case 8043:
        a=I(0); if (media(a)&&h->files[a]) {
            fclose(h->files[a]); h->files[a]=NULL;
#ifdef __EMSCRIPTEN__
            if (h->file_writable[a]) emscripten_run_script("Module.titoSyncProgress();");
#endif
            h->file_writable[a]=0;
        }
        break;
    case 8056:
        a=I(0); buffer[0]=0;
        if (media(a)&&h->files[a]) {
            size_t i=0; int c;
            while ((c=fgetc(h->files[a]))!=EOF&&c&&c!='\n'&&i+1<sizeof(buffer)) if (c!='\r') buffer[i++]=(char)c;
            buffer[i]=0;
        }
        tito_set_string(t,args[1],buffer); break;
    case 8066:
        a=I(0);
        if (media(a)&&h->files[a]) {
            size_t n=strlen(S(1))+1;
            if (fwrite(S(1),1,n,h->files[a])!=n) tito_fail(t,"Cannot save progress");
        }
        break;
    case 9601: break; /* Escape is handled by the game itself. */
    default: snprintf(buffer,sizeof(buffer),"Unimplemented command %u",op); tito_fail(t,buffer); break;
    }
    if (t->halted&&op!=213) h->failed=1;
#undef I
#undef F
#undef S
#undef SET
}
