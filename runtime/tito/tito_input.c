#include "tito_host.h"
#include <string.h>

typedef struct { SDL_Rect rect; const char *label; int value; } Button;
static unsigned buttons(Host *h,Button *out) {
    unsigned n=0,i;
    if (h->logo) { out[n++]=(Button){{280,510,240,60},"START",3}; return n; }
    if (h->objects[5071].model&&!h->objects[34].model) {
        for (i=0;i<6;++i) {
            static const char *labels[]={"1","2","3","4","5","6"};
            out[n++]=(Button){{100+(int)(i%3)*210,420+(int)(i/3)*75,180,60},labels[i],10+(int)i};
        }
    } else {
        out[n++]=(Button){{20,490,130,85},"LEFT",1};
        out[n++]=(Button){{170,490,130,85},"RIGHT",2};
        out[n++]=(Button){{620,490,160,85},"JUMP",3};
    }
    out[n++]=(Button){{680,15,100,48},"MENU",4};
    return n;
}
int tito_button_at(Host *h,float x,float y) {
    Button list[8]; unsigned i,n=buttons(h,list);
    for (i=0;i<n;++i) {
        SDL_Rect r=list[i].rect;
        if (x>=r.x&&x<r.x+r.w&&y>=r.y&&y<r.y+r.h) return list[i].value;
    }
    return 0;
}
static const unsigned char *glyph(char c) {
    static const unsigned char chars[][7]={
        {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
        {14,17,17,15,1,1,14}, {14,17,17,31,17,17,17}, /* A */
        {31,16,16,30,16,16,31}, /* E */ {31,16,16,30,16,16,16}, /* F */
        {14,17,16,23,17,17,15}, /* G */ {17,17,17,31,17,17,17}, /* H */
        {14,4,4,4,4,4,14}, /* I */ {7,2,2,2,18,18,12}, /* J */
        {16,16,16,16,16,16,31}, /* L */ {17,27,21,21,17,17,17}, /* M */
        {17,25,21,19,17,17,17}, /* N */ {30,17,17,30,16,16,16}, /* P */
        {30,17,17,30,20,18,17}, /* R */ {15,16,16,14,1,1,30}, /* S */
        {31,4,4,4,4,4,4}, /* T */ {17,17,17,17,17,17,14} /* U */
    };
    const char *map="0123456789AEFGHIJLMNPRSTU";
    const char *p=strchr(map,c);
    return p?chars[p-map]:NULL;
}
static void text(SDL_Renderer *r,int x,int y,const char *label) {
    while (*label) {
        const unsigned char *g=glyph(*label++); int row,col;
        if (g) for (row=0;row<7;++row) for (col=0;col<5;++col) if (g[row]&(1<<(4-col))) {
            SDL_Rect pixel={x+col*3,y+row*3,3,3}; SDL_RenderFillRect(r,&pixel);
        }
        x+=18;
    }
}
void tito_buttons(Host *h) {
    Button list[8]; unsigned i,n=buttons(h,list);
    SDL_SetRenderDrawBlendMode(h->renderer,SDL_BLENDMODE_BLEND);
    for (i=0;i<n;++i) {
        SDL_Rect r=list[i].rect;
        int disabled=list[i].value>=10&&(list[i].value-9)>tito_i(h->program,3000);
        SDL_SetRenderDrawColor(h->renderer,15,25,35,210); SDL_RenderFillRect(h->renderer,&r);
        SDL_SetRenderDrawColor(h->renderer,disabled?90:220,disabled?90:230,disabled?90:240,255);
        SDL_RenderDrawRect(h->renderer,&r);
        text(h->renderer,r.x+(r.w-(int)strlen(list[i].label)*18)/2,r.y+(r.h-21)/2,list[i].label);
    }
}
static void apply_button(Host *h,int button) {
    if (!button) return;
    h->any_key=1;
    if (button==1) h->left=1;
    if (button==2) h->right=1;
    if (button==3) h->jump=1;
    if (button==4) h->escape=1;
    if (button>=10&&button<=15) h->scancode=button-8;
}
void tito_events(Host *h) {
    SDL_Event event;
    const Uint8 *keys;
    Uint8 pressed[SDL_NUM_SCANCODES]={0};
    unsigned taps=0;
    unsigned i;
    while (h->input_script&&h->input_frame==h->frames+1) {
        Button list[8];
        unsigned count=buttons(h,list);
        for (i=0;i<count;++i) if (list[i].value==h->input_button) break;
        if (i<count||!h->input_down) {
            SDL_Event injected;
            int w,ht,x=0,y=0;
            memset(&injected,0,sizeof(injected));
            injected.type=h->input_down?SDL_FINGERDOWN:SDL_FINGERUP;
            injected.tfinger.fingerId=h->input_button;
            SDL_GetWindowSize(h->window,&w,&ht);
            if (i<count) SDL_RenderLogicalToWindow(h->renderer,
                (float)(list[i].rect.x+list[i].rect.w/2),(float)(list[i].rect.y+list[i].rect.h/2),&x,&y);
            injected.tfinger.x=x/(float)w;
            injected.tfinger.y=y/(float)ht;
            SDL_PushEvent(&injected);
        }
        if (fscanf(h->input_script,"%d %d %d",&h->input_frame,&h->input_button,&h->input_down)!=3) {
            fclose(h->input_script); h->input_script=NULL;
        }
    }
    h->any_key=0;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_QUIT: h->quit=1; break;
        case SDL_KEYDOWN:
            h->any_key=1;
            if ((unsigned)event.key.keysym.scancode<SDL_NUM_SCANCODES) pressed[event.key.keysym.scancode]=1;
            if (event.key.keysym.sym==SDLK_F11) SDL_SetWindowFullscreen(h->window,
                (SDL_GetWindowFlags(h->window)&SDL_WINDOW_FULLSCREEN_DESKTOP)?0:SDL_WINDOW_FULLSCREEN_DESKTOP);
            if (event.key.keysym.sym==SDLK_F2) h->touch=!h->touch;
            break;
        case SDL_MOUSEBUTTONDOWN:
            if (event.button.which!=SDL_TOUCH_MOUSEID) {
                /* SDL's logical-size event filter already scales pointers. */
                h->mouse_button=tito_button_at(h,(float)event.button.x,(float)event.button.y); h->any_key=1;
                taps|=1u<<h->mouse_button;
            }
            break;
        case SDL_MOUSEBUTTONUP: h->mouse_button=0; break;
        case SDL_FINGERDOWN: case SDL_FINGERMOTION: case SDL_FINGERUP:
            h->touch=1;
            for (i=0;i<10;++i) if (h->fingers[i].active&&h->fingers[i].id==event.tfinger.fingerId) break;
            if (i==10&&event.type==SDL_FINGERDOWN) for (i=0;i<10&&h->fingers[i].active;++i) {}
            if (i<10) {
                h->fingers[i].id=event.tfinger.fingerId;
                h->fingers[i].active=event.type!=SDL_FINGERUP;
                h->fingers[i].button=tito_button_at(h,event.tfinger.x*800,event.tfinger.y*600);
                if (event.type==SDL_FINGERDOWN) taps|=1u<<h->fingers[i].button;
            }
            h->any_key=1;
            break;
        case SDL_WINDOWEVENT:
            if (event.window.event==SDL_WINDOWEVENT_FOCUS_LOST) {
                h->mouse_button=0; memset(h->fingers,0,sizeof(h->fingers));
            }
            break;
        }
    }
    keys=SDL_GetKeyboardState(NULL);
#define DOWN(key) (keys[key]||pressed[key])
    h->left=DOWN(SDL_SCANCODE_LEFT)||DOWN(SDL_SCANCODE_A);
    h->right=DOWN(SDL_SCANCODE_RIGHT)||DOWN(SDL_SCANCODE_D);
    h->jump=DOWN(SDL_SCANCODE_SPACE); h->enter=DOWN(SDL_SCANCODE_RETURN);
    h->escape=DOWN(SDL_SCANCODE_ESCAPE); h->scancode=0;
    for (i=0;i<6;++i) if (DOWN(SDL_SCANCODE_1+i)) h->scancode=2+(int)i;
#undef DOWN
    if (h->touch) apply_button(h,h->mouse_button);
    if (h->touch) for (i=1;i<=15;++i) if (taps&(1u<<i)) apply_button(h,(int)i);
    for (i=0;i<10;++i) if (h->fingers[i].active) apply_button(h,h->fingers[i].button);
    if (h->test_level&&h->objects[5071].model&&!h->objects[34].model) h->scancode=h->test_level+1;
    if (h->test_level&&h->wait_key) h->any_key=1;
}
