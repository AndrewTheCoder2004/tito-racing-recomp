/* Exercise the recovered file-writing subroutine, then reload through startup. */
#define SDL_MAIN_HANDLED
#include "tito_host.h"
#include <stdlib.h>
#include <string.h>

int main(int argc,char **argv) {
    Host *h;
    Tito *t;
    char path[1600],data[4]={0};
    FILE *file;
    unsigned i;
    int result=1;
    if (argc!=3) { fprintf(stderr,"Usage: tito_progress_check ASSETS EXISTING_TEMP_SAVE_DIR\n"); return 1; }
    h=(Host *)calloc(1,sizeof(*h));
    t=(Tito *)calloc(1,sizeof(*t));
    if (!h||!t) { free(h); free(t); return 1; }
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_TIMER)!=0) goto done;
    h->program=t; t->host=h;
    snprintf(h->assets,sizeof(h->assets),"%s",argv[1]);
    snprintf(h->save,sizeof(h->save),"%s",argv[2]);
    snprintf(path,sizeof(path),"%s/Data.txt",h->save);
    /* Refuse an occupied directory: the test owns only its newly created file. */
    file=fopen(path,"rb");
    if (file) { fclose(file); fprintf(stderr,"Use a fresh save directory\n"); goto done; }
    tito_program_init(t);
    t->cells[3000].u=4;
    t->pc=3010; /* Original GOSUB which persists the unlocked level. */
    t->returns[0]=3044; t->depth=1; /* Return to the original END. */
    tito_program_step(t,100);
    if (!t->halted||h->failed) goto done;
    file=fopen(path,"rb");
    if (!file) goto done;
    i=(unsigned)fread(data,1,sizeof(data),file); fclose(file);
    if (i!=2||data[0]!='4'||data[1]!=0) goto done;
    tito_dispose(t);
    tito_program_init(t);
    tito_program_step(t,4000); /* Startup must read that file before the logo. */
    if (t->halted||h->failed||!h->wait_key||tito_i(t,3000)!=4) goto done;
    result=0;
    printf("Original save routine and startup reload: level 4, passed\n");
done:
    for (i=0;i<TITO_MEDIA;++i) { SDL_FreeWAV(h->sounds[i].data); if (h->files[i]) fclose(h->files[i]); }
    for (i=0;i<h->texture_count;++i) SDL_FreeSurface(h->textures[i].surface);
    tito_dispose(t); free(t); free(h); SDL_Quit();
    return result;
}
