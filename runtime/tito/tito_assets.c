#include "tito_host.h"
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

void tito_asset_path(Host *h, char *out, size_t capacity, const char *name, const char *suffix) {
    char relative[512];
    size_t i;
    for (i=0; name[i] && i+1<sizeof(relative); ++i)
        relative[i] = name[i]=='\\' ? '/' : (char)tolower((unsigned char)name[i]);
    relative[i]=0;
    if (strstr(relative,"..") || strchr(relative,':') || relative[0]=='/') {
        tito_fail(h->program,"Invalid asset path"); out[0]=0; return;
    }
    snprintf(out,capacity,"%s/%s%s",h->assets,relative,suffix);
}
Texture *tito_texture(Host *h, const char *path) {
    unsigned i;
    char absolute[1600];
    SDL_Surface *source;
    Texture *t;
    if (!path[0]) return NULL;
    for (i=0;i<h->texture_count;++i)
        if (!strcmp(h->textures[i].path,path)) return &h->textures[i];
    if (h->texture_count==TITO_TEXTURES) { tito_fail(h->program,"Too many textures"); return NULL; }
    snprintf(absolute,sizeof(absolute),"%s/%s",h->assets,path);
    source=SDL_LoadBMP(absolute);
    if (!source) { fprintf(stderr,"%s: %s\n",absolute,SDL_GetError()); tito_fail(h->program,"Cannot load texture"); return NULL; }
    t=&h->textures[h->texture_count++];
    snprintf(t->path,sizeof(t->path),"%s",path);
    t->surface=SDL_ConvertSurfaceFormat(source,SDL_PIXELFORMAT_ARGB8888,0);
    SDL_FreeSurface(source);
    if (!t->surface) tito_fail(h->program,"Cannot convert texture");
    return t;
}
static int read_bytes(FILE *f, void *out, size_t size) { return fread(out,1,size,f)==size; }
static uint32_t read_u32(FILE *f, int *ok) {
    unsigned char b[4];
    if (!read_bytes(f,b,4)) { *ok=0; return 0; }
    return b[0]|((uint32_t)b[1]<<8)|((uint32_t)b[2]<<16)|((uint32_t)b[3]<<24);
}
static float read_float(FILE *f, int *ok) {
    uint32_t bits=read_u32(f,ok); float value;
    memcpy(&value,&bits,4); return value;
}
Model *tito_model(Host *h, const char *path) {
    char filename[1600],magic[8];
    FILE *f;
    Model *m=NULL;
    unsigned i,j,k;
    int ok=1;
    tito_asset_path(h,filename,sizeof(filename),path,".tmsh");
    f=fopen(filename,"rb");
    if (!f) { fprintf(stderr,"Missing mesh: %s\n",filename); tito_fail(h->program,"Cannot open converted mesh"); return NULL; }
    if (!read_bytes(f,magic,8)||memcmp(magic,"TITOMSH1",8)) goto invalid;
    m=(Model *)calloc(1,sizeof(*m));
    if (!m) goto invalid;
    m->count=read_u32(f,&ok);
    if (!ok||m->count>4096) goto invalid;
    m->parts=(Part *)calloc(m->count,sizeof(Part));
    if (!m->parts) { m->count=0; goto invalid; }
    for (i=0;i<m->count;++i) {
        Part *p=&m->parts[i];
        char texture[512];
        unsigned length;
        p->vertices=read_u32(f,&ok); p->triangles=read_u32(f,&ok);
        p->frames=read_u32(f,&ok); length=read_u32(f,&ok);
        if (!ok||!p->vertices||p->vertices>1000000||p->triangles>1000000||!p->frames||p->frames>10001||length>=sizeof(texture)) goto invalid;
        for (j=0;j<4;++j) p->color[j]=read_float(f,&ok);
        if (!read_bytes(f,texture,length)) goto invalid;
        texture[length]=0;
        p->texture=tito_texture(h,texture);
        p->vertex=(Vertex *)calloc(p->vertices,sizeof(Vertex));
        p->index=(uint32_t *)calloc((size_t)p->triangles*3,sizeof(uint32_t));
        p->matrix=(Mat4 *)calloc(p->frames,sizeof(Mat4));
        if (!p->vertex||!p->index||!p->matrix) goto invalid;
        for (j=0;j<p->vertices;++j) {
            float values[8];
            for (k=0;k<8;++k) values[k]=read_float(f,&ok);
            memcpy(&p->vertex[j],values,sizeof(values));
        }
        for (j=0;j<p->triangles*3;++j) {
            p->index[j]=read_u32(f,&ok);
            if (p->index[j]>=p->vertices) goto invalid;
        }
        for (j=0;j<p->frames;++j)
            for (k=0;k<16;++k) p->matrix[j].m[k]=read_float(f,&ok);
        if (!ok) goto invalid;
    }
    fclose(f);
    return m;
invalid:
    fclose(f); tito_free_model(m);
    tito_fail(h->program,"Invalid converted mesh"); return NULL;
}
void tito_free_model(Model *m) {
    unsigned i;
    if (!m) return;
    for (i=0;i<m->count;++i) { free(m->parts[i].vertex); free(m->parts[i].index); free(m->parts[i].matrix); }
    free(m->parts); free(m);
}
