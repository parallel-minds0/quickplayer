// SPDX-License-Identifier: GPL-3.0-only
// Monochrome SVG assets. Only the coverage is cached, so Scheme can tint
// icons on hover or theme changes without parsing or rasterizing again.
#define NANOSVG_IMPLEMENTATION
#include "nanosvg/nanosvg.h"
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvg/nanosvgrast.h"

typedef struct Icon {
    char name[64];
    NSVGimage *image;
    struct { unsigned char *alpha; int size; } masks[2];
    int recent;
    struct Icon *next;
} Icon;
static Icon *icons;
static NSVGrasterizer *icon_raster;

static Icon *find_icon(const char *name){
    for(Icon *i=icons;i;i=i->next) if(!strcmp(i->name,name)) return i;
    size_t len=strlen(name);
    if(!len || len>=sizeof(((Icon*)0)->name) ||
       strspn(name,"abcdefghijklmnopqrstuvwxyz0123456789-")!=len) return NULL;
    char path[96];
    SDL_snprintf(path,sizeof(path),"assets/icons/%s.svg",name);
    NSVGimage *image=nsvgParseFromFile(path,"px",96);
    if(!image || !image->shapes || !(image->width>0 && image->height>0)){
        fprintf(stderr,"Missing or invalid icon: %s\n",path);
        if(image) nsvgDelete(image);
        return NULL;
    }
    Icon *i=SDL_calloc(1,sizeof(*i));
    if(!i){nsvgDelete(image);return NULL;}
    SDL_strlcpy(i->name,name,sizeof(i->name));
    i->image=image;i->next=icons;icons=i;
    return i;
}
static const unsigned char *icon_mask(Icon *i,int size){
    for(int k=0;k<2;k++) if(i->masks[k].size==size){
        i->recent=k;
        return i->masks[k].alpha;
    }
    if(!icon_raster) icon_raster=nsvgCreateRasterizer();
    if(!icon_raster) return NULL;
    unsigned char *rgba=SDL_malloc(size*size*4);
    if(!rgba) return NULL;
    float w=i->image->width,h=i->image->height,scale=size/fmaxf(w,h);
    nsvgRasterize(icon_raster,i->image,(size-w*scale)/2,(size-h*scale)/2,
                  scale,rgba,size,size,size*4);
    for(int j=0;j<size*size;j++) rgba[j]=rgba[4*j+3];
    if(size<=32) sharpen_mask(rgba,size*size);
    int k=1-i->recent;
    SDL_free(i->masks[k].alpha);
    unsigned char *mask=SDL_realloc(rgba,size*size);
    i->masks[k].alpha=mask?mask:rgba;
    i->masks[k].size=size;i->recent=k;
    return i->masks[k].alpha;
}
static int draw_icon(const char *name,float x,float y,float extent,Uint32 color){
    Icon *i=find_icon(name);
    if(!i || extent<=0) return 0;
    int size=SDL_clamp((int)roundf(extent),1,512);
    const unsigned char *alpha=icon_mask(i,size);
    if(!alpha) return 0;
    int l=(int)roundf(x-size*.5f),t=(int)roundf(y-size*.5f);
    rows(t,t+size);
    for(int j=0;j<size;j++) for(int k=0;k<size;k++)
        dot(l+k,t+j,color,alpha[j*size+k]);
    return 1;
}
static void set_window_icon(SDL_Window *target){
    Icon *icon=find_icon("quickplayer");
    if(!icon) return;
    if(!icon_raster) icon_raster=nsvgCreateRasterizer();
    if(!icon_raster) return;
    SDL_Surface *s=SDL_CreateRGBSurfaceWithFormat(0,128,128,32,SDL_PIXELFORMAT_RGBA32);
    if(!s) return;
    nsvgRasterize(icon_raster,icon->image,0,0,128.f/icon->image->width,
                  s->pixels,s->w,s->h,s->pitch);
    SDL_SetWindowIcon(target,s);
    SDL_FreeSurface(s);
}
static void release_icons(void){
    while(icons){
        Icon *i=icons;icons=i->next;
        for(int k=0;k<2;k++) SDL_free(i->masks[k].alpha);
        nsvgDelete(i->image);SDL_free(i);
    }
    if(icon_raster) nsvgDeleteRasterizer(icon_raster);
}
