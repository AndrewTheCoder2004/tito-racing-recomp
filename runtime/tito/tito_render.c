#include "tito_host.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

Vec3 vec3(float x,float y,float z) { Vec3 v={x,y,z}; return v; }
Vec3 vsub(Vec3 a,Vec3 b) { return vec3(a.x-b.x,a.y-b.y,a.z-b.z); }
Vec3 vcross(Vec3 a,Vec3 b) { return vec3(a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x); }
float vdot(Vec3 a,Vec3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
Vec3 vnorm(Vec3 v) { float n=sqrtf(vdot(v,v)); return n>1e-12f ? vec3(v.x/n,v.y/n,v.z/n) : vec3(0,0,1); }
Vec3 transform(Mat4 m,Vec3 p) {
    return vec3(m.m[0]*p.x+m.m[1]*p.y+m.m[2]*p.z+m.m[3],
                m.m[4]*p.x+m.m[5]*p.y+m.m[6]*p.z+m.m[7],
                m.m[8]*p.x+m.m[9]*p.y+m.m[10]*p.z+m.m[11]);
}
Mat4 multiply(Mat4 a,Mat4 b) {
    Mat4 c={{0}}; unsigned i,j,k;
    for (i=0;i<4;++i) for (j=0;j<4;++j) for (k=0;k<4;++k) c.m[i*4+j]+=a.m[i*4+k]*b.m[k*4+j];
    return c;
}
Mat4 object_matrix(const Object *o) {
    float r=o->yaw*0.0174532925199433f,c=cosf(r),s=sinf(r);
    Mat4 m={{c*o->scale.x,0,s*o->scale.z,o->position.x,
             0,o->scale.y,0,o->position.y,
             -s*o->scale.x,0,c*o->scale.z,o->position.z,0,0,0,1}};
    return m;
}
Mat4 part_matrix(const Part *p,float frame) {
    unsigned a,b,i;
    float f;
    Mat4 m;
    if (frame<0) frame=0;
    if (frame>p->frames-1) frame=(float)(p->frames-1);
    a=(unsigned)frame; b=a+1<p->frames ? a+1:a; f=frame-a;
    for (i=0;i<16;++i) m.m[i]=p->matrix[a].m[i]+(p->matrix[b].m[i]-p->matrix[a].m[i])*f;
    return m;
}
void tito_animate(Host *h) {
    unsigned i;
    for (i=1;i<TITO_OBJECTS;++i) {
        Object *o=&h->objects[i];
        if (!o->model||!o->playing) continue;
        /* Original engine at 0x4689d7: current += speed / 25, once per SYNC. */
        o->frame+=o->speed/25.0f;
        if (o->frame>o->end) {
            if (o->loop) o->frame=o->start;
            else { o->frame=o->end; o->playing=0; }
        }
        if (o->loop&&o->speed<0&&o->frame<o->start) o->frame=o->end;
    }
}
typedef struct { float x,y,z,u,v; } ClipVertex;
typedef struct { float x,y,q,u,v; } ScreenVertex;

static int clip_near(const ClipVertex *in,int count,ClipVertex *out,float near_z) {
    int i,n=0;
    for (i=0;i<count;++i) {
        ClipVertex a=in[i],b=in[(i+1)%count];
        int ia=a.z>=near_z,ib=b.z>=near_z;
        if (ia) out[n++]=a;
        if (ia!=ib) {
            float f=(near_z-a.z)/(b.z-a.z);
            ClipVertex p={a.x+(b.x-a.x)*f,a.y+(b.y-a.y)*f,near_z,a.u+(b.u-a.u)*f,a.v+(b.v-a.v)*f};
            out[n++]=p;
        }
    }
    return n;
}
static float edge(ScreenVertex a,ScreenVertex b,float x,float y) { return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x); }
static int clampi(int x,int low,int high) { return x<low?low:(x>high?high:x); }
static void raster(Host *h,const ClipVertex *points,Texture *texture,const Object *o,const float *color,float lighting) {
    ScreenVertex v[3];
    float area, inv, focal=400.0f;
    int i,x,y,minx,maxx,miny,maxy;
    SDL_Surface *tex=texture?texture->surface:NULL;
    for (i=0;i<3;++i) {
        float q=1.0f/points[i].z;
        v[i].x=400+points[i].x*q*focal; v[i].y=300-points[i].y*q*focal;
        v[i].q=q; v[i].u=points[i].u*q; v[i].v=points[i].v*q;
    }
    area=edge(v[0],v[1],v[2].x,v[2].y);
    if (fabsf(area)<0.001f) return;
    inv=1.0f/area;
    minx=clampi((int)floorf(fminf(v[0].x,fminf(v[1].x,v[2].x))),0,799);
    maxx=clampi((int)ceilf(fmaxf(v[0].x,fmaxf(v[1].x,v[2].x))),0,799);
    miny=clampi((int)floorf(fminf(v[0].y,fminf(v[1].y,v[2].y))),0,599);
    maxy=clampi((int)ceilf(fmaxf(v[0].y,fmaxf(v[1].y,v[2].y))),0,599);
    for (y=miny;y<=maxy;++y) for (x=minx;x<=maxx;++x) {
        float w0=edge(v[1],v[2],x+0.5f,y+0.5f)*inv;
        float w1=edge(v[2],v[0],x+0.5f,y+0.5f)*inv;
        float w2=1-w0-w1,q,z,fog=0;
        unsigned pixel;
        uint32_t rgb=0xffffff;
        int r,g,b;
        if (w0<0||w1<0||w2<0) continue;
        q=w0*v[0].q+w1*v[1].q+w2*v[2].q;
        pixel=(unsigned)y*800+x;
        if (q<=h->depth[pixel]) continue;
        z=1.0f/q;
        if (!o->locked&&z>h->far_z) continue;
        if (tex) {
            float u=(w0*v[0].u+w1*v[1].u+w2*v[2].u)/q+o->scroll_u;
            float t=(w0*v[0].v+w1*v[1].v+w2*v[2].v)/q+o->scroll_v;
            int tx=(int)((u-floorf(u))*tex->w),ty=(int)((t-floorf(t))*tex->h);
            rgb=((uint32_t *)((Uint8 *)tex->pixels+ty*tex->pitch))[tx];
            if ((o->transparent||o->locked)&&!(rgb&0xffffff)) continue;
        }
        r=clampi((int)(((rgb>>16)&255)*color[0]*lighting),0,255);
        g=clampi((int)(((rgb>>8)&255)*color[1]*lighting),0,255);
        b=clampi((int)((rgb&255)*color[2]*lighting),0,255);
        if (h->fog&&o->fog&&!o->locked&&h->fog_distance>0) {
            fog=fminf(z/h->fog_distance,1);
            r=(int)(r+(int)((h->fog_color>>16)&255)*fog-r*fog);
            g=(int)(g+(int)((h->fog_color>>8)&255)*fog-g*fog);
            b=(int)(b+(int)(h->fog_color&255)*fog-b*fog);
        }
        h->pixels[pixel]=0xff000000|((unsigned)r<<16)|((unsigned)g<<8)|(unsigned)b;
        h->depth[pixel]=q;
    }
}
static void draw_object(Host *h,const Object *o,Vec3 right,Vec3 up,Vec3 forward) {
    unsigned p,i,j;
    Mat4 world=object_matrix(o);
    for (p=0;p<o->model->count;++p) {
        const Part *part=&o->model->parts[p];
        Mat4 m=multiply(world,part_matrix(part,o->frame));
        for (i=0;i<part->triangles;++i) {
            ClipVertex input[3],clipped[5];
            Vec3 xyz[3];
            float light=1;
            int n;
            for (j=0;j<3;++j) {
                const Vertex *v=&part->vertex[part->index[i*3+j]];
                Vec3 point=transform(m,vec3(v->x,v->y,v->z));
                xyz[j]=point;
                if (!o->locked) {
                    Vec3 relative=vsub(point,h->camera);
                    point=vec3(vdot(relative,right),vdot(relative,up),vdot(relative,forward));
                }
                input[j].x=point.x; input[j].y=point.y; input[j].z=point.z;
                input[j].u=v->u; input[j].v=v->v;
            }
            if (!o->unlit&&!o->locked) {
                Vec3 normal=vnorm(vcross(vsub(xyz[1],xyz[0]),vsub(xyz[2],xyz[0])));
                Vec3 direction=vnorm(vsub(h->light,xyz[0]));
                light=fminf(1,h->ambient+0.8f*fabsf(vdot(normal,direction)));
            }
            n=clip_near(input,3,clipped,o->locked?1:h->near_z);
            for (j=1;j+1<(unsigned)n;++j) {
                ClipVertex triangle[3]={clipped[0],clipped[j],clipped[j+1]};
                raster(h,triangle,o->texture?o->texture:part->texture,o,part->color,light);
            }
        }
    }
}
void tito_render(Host *h) {
    unsigned i,pass;
    Vec3 forward=vnorm(vsub(h->target,h->camera));
    Vec3 right=vnorm(vcross(vec3(0,1,0),forward));
    Vec3 up=vcross(forward,right);
    for (i=0;i<800*600;++i) { h->pixels[i]=0xff000000|h->backdrop; h->depth[i]=0; }
    if (h->logo&&h->logo->surface) {
        SDL_Surface *image=h->logo->surface;
        for (i=0;i<800*600;++i) {
            int x=(int)(i%800)*image->w/800,y=(int)(i/800)*image->h/600;
            h->pixels[i]=((uint32_t *)((Uint8 *)image->pixels+y*image->pitch))[x];
        }
        return;
    }
    for (pass=0;pass<2;++pass) {
        if (pass) memset(h->depth,0,800*600*sizeof(float));
        for (i=1;i<TITO_OBJECTS;++i) {
            Object *o=&h->objects[i];
            if (!o->model||o->hidden||o->locked!=(int)pass) continue;
            draw_object(h,o,right,up,forward);
        }
    }
}

/* Separating-axis triangle / AABB intersection. Uses the real collision mesh. */
static int axis_overlap(Vec3 axis,const Vec3 *v,Vec3 half) {
    float a=vdot(axis,v[0]),b=vdot(axis,v[1]),c=vdot(axis,v[2]);
    float radius=fabsf(axis.x)*half.x+fabsf(axis.y)*half.y+fabsf(axis.z)*half.z;
    return fminf(a,fminf(b,c))<=radius&&fmaxf(a,fmaxf(b,c))>=-radius;
}
static int triangle_box(const Vec3 *triangle,Vec3 center,Vec3 half) {
    Vec3 v[3],edges[3],axes[3]={{1,0,0},{0,1,0},{0,0,1}};
    unsigned i,j;
    for (i=0;i<3;++i) v[i]=vsub(triangle[i],center);
    for (i=0;i<3;++i) {
        if (!axis_overlap(axes[i],v,half)) return 0;
        edges[i]=vsub(v[(i+1)%3],v[i]);
    }
    if (!axis_overlap(vcross(edges[0],edges[1]),v,half)) return 0;
    for (i=0;i<3;++i) for (j=0;j<3;++j)
        if (!axis_overlap(vcross(edges[i],axes[j]),v,half)) return 0;
    return 1;
}
static void object_bounds(const Object *o,Vec3 *low,Vec3 *high) {
    unsigned i,j;
    Mat4 world=object_matrix(o);
    *low=vec3(1e30f,1e30f,1e30f); *high=vec3(-1e30f,-1e30f,-1e30f);
    for (i=0;i<o->model->count;++i) {
        Part *p=&o->model->parts[i];
        Mat4 m=multiply(world,part_matrix(p,o->frame));
        for (j=0;j<p->vertices;++j) {
            Vertex *v=&p->vertex[j]; Vec3 x=transform(m,vec3(v->x,v->y,v->z));
            low->x=fminf(low->x,x.x); low->y=fminf(low->y,x.y); low->z=fminf(low->z,x.z);
            high->x=fmaxf(high->x,x.x); high->y=fmaxf(high->y,x.y); high->z=fmaxf(high->z,x.z);
        }
    }
}
int tito_collision(Host *h,int a,int b) {
    Object *box,*mesh;
    Vec3 low,high,center,half;
    Mat4 world;
    unsigned i,j,k;
    if (a<1||b<1||a>=TITO_OBJECTS||b>=TITO_OBJECTS) return 0;
    box=&h->objects[a]; mesh=&h->objects[b];
    if (!box->model||!mesh->model) return 0;
    if (box->polygon&&!mesh->polygon) { Object *temp=box; box=mesh; mesh=temp; }
    object_bounds(box,&low,&high);
    center=vec3((low.x+high.x)/2,(low.y+high.y)/2,(low.z+high.z)/2);
    half=vec3((high.x-low.x)/2,(high.y-low.y)/2,(high.z-low.z)/2);
    world=object_matrix(mesh);
    for (i=0;i<mesh->model->count;++i) {
        Part *p=&mesh->model->parts[i];
        Mat4 m=multiply(world,part_matrix(p,mesh->frame));
        for (j=0;j<p->triangles;++j) {
            Vec3 triangle[3];
            for (k=0;k<3;++k) {
                Vertex *v=&p->vertex[p->index[j*3+k]];
                triangle[k]=transform(m,vec3(v->x,v->y,v->z));
            }
            if (triangle_box(triangle,center,half)) return 1;
        }
    }
    return 0;
}
