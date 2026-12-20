// SPDX-License-Identifier: GPL-3.0-only
// Each native pane has its own SDL renderer and textures. Scheme presents
// one complete window at a time, sharing a single libmpv playback clock.
typedef struct PaneWindow {
    SDL_Window *handle;
    SDL_Renderer *draw;
    SDL_Texture *ink,*video_frame;
    int grid_w,grid_h;
    int ink_w,ink_h,video_w,video_h;
    Uint32 id;
    int x,y,offset_x,offset_y,home_x,home_y;
    struct PaneWindow *next;
} PaneWindow;
static PaneWindow *panes,*drawing;
static int main_dirty;
static Uint32 native_drag,header_drag;
static unsigned opened_panes;
static void desktop_mouse(int *x,int *y){
    if(testing){
        SDL_GetWindowPosition(window,x,y);
        *x+=test_pointer_x;*y+=test_pointer_y;
    }else SDL_GetGlobalMouseState(x,y);
}

// Ignore layout changes and moves initiated by our own header drag.
// On some desktops MOVED is delivered only after the native move loop exits.
static int moved_by_title(PaneWindow *p){
    int x,y,w,mx,my,top=0;
    SDL_GetWindowPosition(p->handle,&x,&y);
    if(x==p->x && y==p->y) return 0;
    p->x=x;p->y=y;
    if(testing || header_drag || (SDL_GetWindowFlags(p->handle)&
        (SDL_WINDOW_MAXIMIZED|SDL_WINDOW_MINIMIZED|SDL_WINDOW_FULLSCREEN))) return 0;
    SDL_GetWindowSize(p->handle,&w,NULL);
    SDL_GetWindowBordersSize(p->handle,&top,NULL,NULL,NULL);
    desktop_mouse(&mx,&my);
    return mx>=x && mx<x+w && my<y && my>=y-SDL_max(top,36);
}
static void place_pane(PaneWindow *p,int x,int y){
    SDL_SetWindowPosition(p->handle,x,y);
    SDL_GetWindowPosition(p->handle,&p->x,&p->y);
}
static pointer workspace_pointer(scheme *s){
    int mx,my,x,y,w,h;
    desktop_mouse(&mx,&my);
    SDL_GetWindowPosition(window,&x,&y);
    SDL_GetWindowSize(window,&w,&h);
    if(w<=0 || h<=0 || mx<x || my<y || mx>=x+w || my>=y+h) return s->F;
    return _cons(s,mk_integer(s,(int64_t)(mx-x)*width/w),
                 _cons(s,mk_integer(s,(int64_t)(my-y)*height/h),s->NIL,0),0);
}

static PaneWindow *pane_by_id(Uint32 id){
    for(PaneWindow *p=panes;p;p=p->next) if(p->id==id) return p;
    return NULL;
}
static void event_grid(int *w,int *h){
    PaneWindow *p=pane_by_id(input_pane);
    if(p){*w=p->grid_w;*h=p->grid_h;}
}
static void free_pane(PaneWindow *p){
    if(p->draw) SDL_DestroyRenderer(p->draw);
    if(p->handle) SDL_DestroyWindow(p->handle);
    SDL_free(p);
}
static int create_pane(const char *title){
    PaneWindow *p=SDL_calloc(1,sizeof(*p));
    if(!p) return 0;
    p->handle=SDL_CreateWindow(title,SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
        960,540,SDL_WINDOW_RESIZABLE|SDL_WINDOW_ALLOW_HIGHDPI|
        (testing?SDL_WINDOW_HIDDEN:SDL_WINDOW_SHOWN));
    if(!p->handle) goto bad;
    set_window_icon(p->handle);
    p->draw=SDL_CreateRenderer(p->handle,-1,SDL_RENDERER_ACCELERATED);
    if(!p->draw) p->draw=SDL_CreateRenderer(p->handle,-1,SDL_RENDERER_SOFTWARE);
    if(!p->draw) goto bad;
    p->grid_w=320;p->grid_h=180;
    p->id=SDL_GetWindowID(p->handle);
    SDL_GetWindowPosition(p->handle,&p->x,&p->y);
    p->next=panes;panes=p;
    opened_panes++;
    return p->id;
bad:
    free_pane(p);return 0;
}
static void swap_pane(PaneWindow *p){
#define SWAP(type,a,b) do{type tmp=a;a=b;b=tmp;}while(0)
    SWAP(SDL_Renderer*,renderer,p->draw);
    SWAP(int,width,p->grid_w);SWAP(int,height,p->grid_h);
    SWAP(SDL_Texture*,layer,p->ink);
    SWAP(SDL_Texture*,picture,p->video_frame);
    SWAP(int,iw,p->ink_w);SWAP(int,ih,p->ink_h);
    SWAP(int,vw,p->video_w);SWAP(int,vh,p->video_h);
#undef SWAP
}
static pointer window_bounds(scheme *s,SDL_Window *win,pointer value){
    struct scheme_interface *v=s->vptr;
    int n[5];
    if(value==s->F){
        SDL_GetWindowPosition(win,n,n+1);
        SDL_GetWindowSize(win,n+2,n+3);
        n[4]=(SDL_GetWindowFlags(win)&SDL_WINDOW_MAXIMIZED)!=0;
        pointer result=v->mk_vector(s,5);
        for(int i=0;i<5;i++) v->set_vector_elem(result,i,mk_integer(s,n[i]));
        return result;
    }
    if(!v->is_vector(value)||v->vector_length(value)!=5) return s->F;
    for(int i=0;i<5;i++){
        pointer item=v->vector_elem(value,i);
        if(!v->is_integer(item)||v->ivalue(item)<-100000||v->ivalue(item)>100000) return s->F;
        n[i]=v->ivalue(item);
    }
    int w=SDL_clamp(n[2],144,16384),h=SDL_clamp(n[3],90,16384),visible=0;
    SDL_Rect title={n[0],n[1],w,28},display,overlap;
    for(int i=0;i<SDL_GetNumVideoDisplays();i++)
        if(!SDL_GetDisplayUsableBounds(i,&display) &&
           SDL_IntersectRect(&title,&display,&overlap) && overlap.w>=80){visible=1;break;}
    if(!visible && !SDL_GetDisplayUsableBounds(0,&display)){
        w=SDL_min(w,display.w);h=SDL_min(h,display.h);
        n[0]=display.x+(display.w-w)/2;n[1]=display.y+(display.h-h)/2;
    }
    SDL_RestoreWindow(win);
    SDL_SetWindowSize(win,w,h);
    SDL_SetWindowPosition(win,n[0],n[1]);
    if(n[4]) SDL_MaximizeWindow(win);
    return s->T;
}
static pointer pane_control(scheme *s,pointer a){
    struct scheme_interface *v=s->vptr;
    if(!v->is_pair(a)||!v->is_string(v->pair_car(a))) return s->F;
    const char *op=v->string_value(v->pair_car(a));
    if(!strcmp(op,"event")) return mk_integer(s,input_pane);
    if(!strcmp(op,"pointer")) return workspace_pointer(s);
    a=v->pair_cdr(a);
    if(!v->is_pair(a) || dots || view_count || use_scene) return s->F;
    pointer arg=v->pair_car(a);
    if(!strcmp(op,"open") && !drawing && v->is_string(arg)){
        int id=create_pane(v->string_value(arg));
        return id?mk_integer(s,id):s->F;
    }
    if(!v->is_integer(arg)) return s->F;
    PaneWindow *p=pane_by_id(v->ivalue(arg));
    if(!strcmp(op,"bounds") && (p || !v->ivalue(arg))){
        pointer tail=v->pair_cdr(a);
        pointer result=window_bounds(s,p?p->handle:window,v->is_pair(tail)?v->pair_car(tail):s->F);
        if(p) SDL_GetWindowPosition(p->handle,&p->x,&p->y);
        return result;
    }
    if(!p) return s->F;
    if(!strcmp(op,"position")){
        int mx,my;
        desktop_mouse(&mx,&my);
        place_pane(p,mx-100,my-22);
    }else if(!strcmp(op,"grab")){
        int mx,my;
        desktop_mouse(&mx,&my);
        SDL_GetWindowPosition(p->handle,&p->home_x,&p->home_y);
        p->offset_x=mx-p->home_x;p->offset_y=my-p->home_y;
        header_drag=p->id;
        if(!testing) SDL_CaptureMouse(SDL_TRUE);
    }else if(!strcmp(op,"follow") && header_drag==p->id){
        int mx,my;
        desktop_mouse(&mx,&my);
        if(abs(mx-p->home_x-p->offset_x)<6 && abs(my-p->home_y-p->offset_y)<6) return s->F;
        SDL_SetWindowOpacity(p->handle,0.65f);
        place_pane(p,mx-p->offset_x,my-p->offset_y);
    }else if((!strcmp(op,"release") || !strcmp(op,"cancel")) && header_drag==p->id){
        if(!strcmp(op,"cancel")) place_pane(p,p->home_x,p->home_y);
        SDL_SetWindowOpacity(p->handle,1.f);
        SDL_CaptureMouse(SDL_FALSE);
        header_drag=0;
    }else if(!strcmp(op,"begin") && !drawing){
        drawing=p;main_dirty=dirty;dirty=1;swap_pane(p);
    }else if(!strcmp(op,"end") && drawing==p){
        swap_pane(p);drawing=NULL;dirty=main_dirty;
    }else if(!strcmp(op,"close") && !drawing){
        if(native_drag==p->id) native_drag=0;
        if(header_drag==p->id){SDL_CaptureMouse(SDL_FALSE);header_drag=0;}
        PaneWindow **link=&panes;
        while(*link!=p) link=&(*link)->next;
        *link=p->next;
        if(input_pane==p->id) input_pane=0;
        free_pane(p);
    }else return s->F;
    return s->T;
}
