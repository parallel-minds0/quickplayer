// SPDX-License-Identifier: GPL-3.0-only
// quickplayer's SDL2 bridge. All application behavior lives in Scheme.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "scheme-private.h"
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <unistd.h>
#endif
#include <stdint.h>
#include <string.h>
static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static int width,height,testing,frames,failed;
static Uint32 last;
static int tickSent,queued;
static pointer event(scheme *s,const char *name,pointer rest){
    return _cons(s,mk_symbol(s,name),rest,0);
}
static pointer key(scheme *s,const char *name){
    return event(s,"key",event(s,name,s->NIL));
}
static pointer point(scheme *s,const char *name,int x,int y){
    int w,h; SDL_GetWindowSize(window,&w,&h);
    if(w<1 || h<1) return key(s,"escape");
    int px=x<0?-1:(int)((int64_t)x*width/w);
    int py=y<0?-1:(int)((int64_t)y*height/h);
    return event(s,name,_cons(s,mk_integer(s,px),_cons(s,mk_integer(s,py),s->NIL,0),0));
}
static void push_key(SDL_Keycode k){
    SDL_Event e; SDL_zero(e);e.type=SDL_KEYDOWN;e.key.keysym.sym=k;SDL_PushEvent(&e);
}
static void type_form(const char *form){
    // sdl2-compat can crash when pushing synthetic SDL_TEXTINPUT events.
    // Test forms are string literals and outlive the queued event.
    SDL_Event e; SDL_zero(e);
    e.type=SDL_USEREVENT;
    e.user.data1=(void*)form;
    if(SDL_PushEvent(&e)!=1) failed=1;
    push_key(SDLK_RETURN);
}
#include "console.h"
#include "playback.h"
#include "ink.h"
static int upload_pixels(struct scheme_interface *v,pointer p){
    void *base; int pitch;
    if(SDL_LockTexture(texture,NULL,&base,&pitch)) return 0;
    for(int y=0;y<height;y++){
        Uint32 *row=(Uint32*)((char*)base+y*pitch);
        for(int x=0;x<width;x++){
            pointer c=v->vector_elem(p,y*width+x);
            long rgb=v->is_integer(c)?v->ivalue(c):0;
            row[x]=rgb==-2?0xc80c1016u:(rgb<0?0:0xff000000u | (Uint32)rgb);
        }
    }
    SDL_UnlockTexture(texture);
    return 1;
}

// A tiled workspace has no panels over the video. Bake its static pixels
// and ink into one opaque texture, then draw video and live ink above it.
static SDL_Texture *scene;
static int saved_count,use_scene;
static pointer scene_cache(scheme *s,pointer args){
    struct scheme_interface *v=s->vptr;
    int w,h,sw=0,sh=0;
    if(!v->is_pair(args) || SDL_GetRendererOutputSize(renderer,&w,&h)) return s->F;
    if(scene) SDL_QueryTexture(scene,NULL,NULL,&sw,&sh);
    pointer pixels=v->pair_car(args);
    if(pixels==s->F){
        if(!scene || dots || w!=sw || h!=sh) return s->F;
        view_count=saved_count;
    }else{
        if(!dots || !v->is_vector(pixels) || v->vector_length(pixels)!=width*height ||
           !SDL_RenderTargetSupported(renderer)) return s->F;
        if(w!=sw || h!=sh){
            if(scene) SDL_DestroyTexture(scene);
            scene=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_TARGET,w,h);
        }
        if(!scene || !upload_pixels(v,pixels) || SDL_SetRenderTarget(renderer,scene)) return s->F;
        SDL_RenderClear(renderer);
        SDL_SetTextureAlphaMod(texture,255);
        int rc=SDL_RenderCopy(renderer,texture,NULL,NULL);
        if(!rc) finish_layer(255);
        if(SDL_SetRenderTarget(renderer,NULL)) failed=1;
        if(rc || failed) return s->F;
        saved_count=view_count;
    }
    use_scene=1;
    return s->T;
}
static void queue_test(void);
static pointer next_event(scheme *s,pointer args){
    SDL_Event e;
    for(;;){
        media_pump();
        // Inject the drop after SDL conversion. sdl2-compat cannot round-trip a synthetic drop.
        if(probe_file && probe_stage==0){
            probe_stage=1;
            return event(s,"drop",_cons(s,mk_string(s,probe_file),s->NIL,0));
        }
        if(probe_file) playback_probe();
        if(testing && !probe_file){
            if(!queued && frames>=8){
                queued=1;push_key(SDLK_F12);
                probe_mouse(SDL_MOUSEBUTTONDOWN,260,90);
                probe_mouse(SDL_MOUSEBUTTONUP,260,90);
            }else if(queued==1 && typing){queued=2;queue_test();}
            if(SDL_GetTicks()-probe_start>5000) failed=1;
        }
        Uint32 dt=SDL_GetTicks()-last, interval=loaded&&!paused?16:33;
        if(failed) return event(s,"quit",s->NIL);
        if((dt>=interval || (loaded && dirty && dt>=4)) && !tickSent){
            last+=dt; tickSent=1;
            return event(s,"tick",_cons(s,mk_integer(s,dt),s->NIL,0));
        }
        tickSent=0;
        if(!SDL_WaitEventTimeout(&e,dt>=interval?0:interval-dt)) continue;
        switch(e.type){
        case SDL_DROPFILE:{
            pointer path=mk_string(s,e.drop.file);
            SDL_free(e.drop.file);
            return event(s,"drop",_cons(s,path,s->NIL,0));
        }
        case SDL_QUIT: return event(s,"quit",s->NIL);
        case SDL_RENDER_TARGETS_RESET:
        case SDL_RENDER_DEVICE_RESET:
            dirty=1;
            return event(s,"redraw",s->NIL);
        case SDL_WINDOWEVENT:
            if(e.window.event==SDL_WINDOWEVENT_CLOSE) return event(s,"quit",s->NIL);
            if(e.window.event==SDL_WINDOWEVENT_FOCUS_LOST) return key(s,"cancel");
            if(e.window.event==SDL_WINDOWEVENT_LEAVE) return point(s,"hover",-1,-1);
            if(e.window.event==SDL_WINDOWEVENT_EXPOSED || e.window.event==SDL_WINDOWEVENT_SIZE_CHANGED)
                return event(s,"redraw",s->NIL);
            break;
        case SDL_USEREVENT:
            if(testing && typing && e.user.data1) return text_event(s,e.user.data1);
            break;
        case SDL_TEXTINPUT:
            if(typing) return text_event(s,e.text.text);
            break;
        case SDL_KEYDOWN:
            if(e.key.keysym.sym==SDLK_TAB && !e.key.repeat) return key(s,"tab");
            if(typing && e.key.keysym.sym!=SDLK_F12 && e.key.keysym.sym!=SDLK_ESCAPE){
                pointer edit=edit_key(s,&e.key);
                if(edit!=s->F) return edit;
                break;
            }
            if(e.key.keysym.mod & (KMOD_ALT|KMOD_GUI)) break;
            if(e.key.keysym.mod & KMOD_CTRL){
                switch(e.key.keysym.sym){
                case SDLK_z:if(!e.key.repeat) return key(s,(e.key.keysym.mod & KMOD_SHIFT)?"redo":"undo");break;
                case SDLK_y:if(!e.key.repeat) return key(s,"redo");break;
                case SDLK_PLUS:case SDLK_EQUALS:case SDLK_KP_PLUS:return key(s,"ctrl-plus");
                case SDLK_MINUS:case SDLK_KP_MINUS:return key(s,"ctrl-minus");
                case SDLK_LEFT:return key(s,"ctrl-left");
                case SDLK_RIGHT:return key(s,"ctrl-right");
                }
                break;
            }
            if(e.key.keysym.mod & KMOD_SHIFT){
                switch(e.key.keysym.sym){
                case SDLK_LEFT:return key(s,"shift-left");
                case SDLK_RIGHT:return key(s,"shift-right");
                case SDLK_UP:return key(s,"shift-up");
                case SDLK_DOWN:return key(s,"shift-down");
                case SDLK_8:return key(s,"star");
                case SDLK_3:return key(s,"hash");
                case SDLK_LEFTBRACKET:return key(s,"brace-left");
                case SDLK_RIGHTBRACKET:return key(s,"brace-right");
                case SDLK_j:if(!e.key.repeat) return key(s,"shift-j");break;
                }
                break;
            }
            switch(e.key.keysym.sym){
            case SDLK_LEFT:return key(s,"left");
            case SDLK_RIGHT:return key(s,"right");
            case SDLK_UP:return key(s,"up");
            case SDLK_DOWN:return key(s,"down");
            case SDLK_PAGEUP:return key(s,"page-up");
            case SDLK_PAGEDOWN:return key(s,"page-down");
            case SDLK_9:return key(s,"nine");
            case SDLK_0:return key(s,"zero");
            case SDLK_SLASH:case SDLK_KP_DIVIDE:return key(s,"slash");
            case SDLK_ASTERISK:case SDLK_KP_MULTIPLY:return key(s,"star");
            case SDLK_LEFTBRACKET:return key(s,"bracket-left");
            case SDLK_RIGHTBRACKET:return key(s,"bracket-right");
            case SDLK_PERIOD:return key(s,"period");
            case SDLK_COMMA:return key(s,"comma");
            }
            if(e.key.repeat) break;
            switch(e.key.keysym.sym){
            case SDLK_c:return key(s,"cut");
            case SDLK_s:return key(s,"stitch");
            case SDLK_DELETE:return key(s,"delete-clip");
            case SDLK_f:return key(s,"fullscreen");
            case SDLK_m:case SDLK_AUDIOMUTE:return key(s,"mute");
            case SDLK_F12:return key(s,"f12");
            case SDLK_SPACE:case SDLK_AUDIOPLAY:return key(s,"space");
            case SDLK_p:return key(s,"p");
            case SDLK_q:return key(s,"q");
            case SDLK_v:return key(s,"v");
            case SDLK_j:return key(s,"j");
            case SDLK_HASH:return key(s,"hash");
            case SDLK_BACKSPACE:return key(s,"backspace");
            case SDLK_ESCAPE:return key(s,"escape");
            }
            break;
        case SDL_MOUSEWHEEL:{
            int sign=e.wheel.direction==SDL_MOUSEWHEEL_FLIPPED?-1:1;
            int y=e.wheel.y*sign,x=e.wheel.x*sign;
            if(y){
                int mx,my;
                SDL_GetMouseState(&mx,&my);
                pointer pos=point(s,"pointer",mx,my);
                return event(s,"wheel-y",_cons(s,mk_integer(s,y),s->vptr->pair_cdr(pos),0));
            }
            if(typing) break;
            if(x) return event(s,"wheel-x",_cons(s,mk_integer(s,x),s->NIL,0));
            break;
        }
        case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP:
            if(e.button.button==SDL_BUTTON_MIDDLE)
                return point(s,e.type==SDL_MOUSEBUTTONDOWN?"pan-down":"pan-up",e.button.x,e.button.y);
            if(e.type==SDL_MOUSEBUTTONDOWN && e.button.button==SDL_BUTTON_RIGHT)
                return point(s,"right-click",e.button.x,e.button.y);
            if(e.button.button==SDL_BUTTON_LEFT)
                return point(s,e.type==SDL_MOUSEBUTTONUP?"up":e.button.clicks==2?"double":"down",e.button.x,e.button.y);
            break;
        case SDL_MOUSEMOTION:
            // Collapse only consecutive motion events, never a button or key.
            for(int i=0;i<128;i++){
                SDL_Event next;
                if(SDL_PeepEvents(&next,1,SDL_PEEKEVENT,SDL_FIRSTEVENT,SDL_LASTEVENT)!=1 ||
                   next.type!=SDL_MOUSEMOTION || next.motion.state!=e.motion.state ||
                   next.motion.windowID!=e.motion.windowID) break;
                if(SDL_PeepEvents(&next,1,SDL_GETEVENT,SDL_MOUSEMOTION,SDL_MOUSEMOTION)!=1) break;
                e=next;
            }
            if(e.motion.state & SDL_BUTTON_MMASK)
                return point(s,"pan-move",e.motion.x,e.motion.y);
            return point(s,(e.motion.state & SDL_BUTTON_LMASK)?"move":"hover",e.motion.x,e.motion.y);
        }
    }
}
// Bulk write only. Scheme clips and chooses the rectangle.
static pointer fill(scheme *s,pointer a){
    struct scheme_interface *v=s->vptr;
    if(v->list_length(s,a)!=7) return s->F;
    pointer p=v->pair_car(a);
    if(!v->is_vector(p)) return s->F;
    long n[5];
    for(int i=0;i<5;i++){
        a=v->pair_cdr(a); pointer val=v->pair_car(a);
        if(!v->is_integer(val)) return s->F;
        n[i]=v->ivalue(val);
        if(n[i]<0 || n[i]>v->vector_length(p)) return s->F;
    }
    pointer color=v->pair_car(v->pair_cdr(a));
    if(!v->is_integer(color) || n[0]<1 || n[3]>n[0] || n[4]>v->vector_length(p)/n[0]) return s->F;
    for(long y=n[2];y<n[4];y++) for(long x=n[1];x<n[3];x++)
        v->set_vector_elem(p,y*n[0]+x,color);
    return s->T;
}
static pointer fullscreen(scheme *s,pointer a){
    int on=!!(SDL_GetWindowFlags(window)&SDL_WINDOW_FULLSCREEN);
    if(s->vptr->is_pair(a)){
        int desired=s->vptr->pair_car(a)!=s->F;
        if(SDL_SetWindowFullscreen(window,desired?SDL_WINDOW_FULLSCREEN_DESKTOP:0)==0) on=desired;
    }
    return on?s->T:s->F;
}
static pointer present(scheme *s,pointer a){
    struct scheme_interface *v=s->vptr;
    if(!v->is_pair(a)) goto bad;
    pointer p=v->pair_car(a);
    if(!v->is_vector(p) || v->vector_length(p)!=width*height) goto bad;
    pointer rest=v->pair_cdr(a);
    int alpha=255;
    if(v->is_pair(rest) && v->is_integer(v->pair_car(rest)))
        alpha=SDL_clamp(v->ivalue(v->pair_car(rest)),0,255);
    if(view_count==1 && views[0].w==width && views[0].h==height){
        SDL_RenderClear(renderer);
        if(!video_present()) goto bad;
        view_count=0;finish_layer(alpha);SDL_RenderPresent(renderer);frames++;return s->T;
    }
    if(use_scene){
        use_scene=0;
        if(SDL_RenderCopy(renderer,scene,NULL,NULL) || !video_present()) goto bad;
    }else{
        if(!upload_pixels(v,p)) goto bad;
        SDL_RenderClear(renderer);
        if(!video_present()) goto bad;
        SDL_SetTextureAlphaMod(texture,(Uint8)alpha);
        if(SDL_RenderCopy(renderer,texture,NULL,NULL)) goto bad;
    }
    view_count=0;
    finish_layer(alpha);
    SDL_RenderPresent(renderer); frames++;
    return s->T;
bad:
    failed=1;return s->F;
}
static pointer open_window(scheme *s,pointer a){
    struct scheme_interface *v=s->vptr;
    if(window || v->list_length(s,a)!=2) return s->F;
    pointer w=v->pair_car(a),h=v->pair_car(v->pair_cdr(a));
    if(!v->is_integer(w)||!v->is_integer(h)||v->ivalue(w)<1||v->ivalue(h)<1||
       v->ivalue(w)>4096||v->ivalue(h)>4096) return s->F;
    width=v->ivalue(w);height=v->ivalue(h);
    window=SDL_CreateWindow("quickplayer   |   Drop a video here   |   F12 Workspace",
        SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,width*3,height*3,
        SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (testing?SDL_WINDOW_HIDDEN:SDL_WINDOW_SHOWN));
    if(!window) goto bad;
    renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED);
    if(!renderer) renderer=SDL_CreateRenderer(window,-1,SDL_RENDERER_SOFTWARE);
    if(!renderer) goto bad;
    texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,width,height);
    if(!texture) goto bad;
    SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND);
    SDL_EventState(SDL_DROPFILE,SDL_ENABLE);
    SDL_StopTextInput();
    probe_start=SDL_GetTicks();
    last=SDL_GetTicks();
    return s->T;
bad:
    failed=1;return s->F;
}
static void queue_test(void){
        SDL_Event e; SDL_zero(e);
        type_form("(define console-test-base 40)");
        type_form("(missing)");
        type_form("(let loop () (loop))");
        type_form("(define console-test-value (+ console-test-base 2))");
        type_form("(accent! 255 160 75)");
        push_key(SDLK_ESCAPE);e.type=SDL_KEYDOWN;
        e.key.keysym.sym=SDLK_SPACE;SDL_PushEvent(&e);
        SDL_zero(e);e.type=SDL_MOUSEBUTTONDOWN;e.button.button=1;e.button.x=750;e.button.y=21;SDL_PushEvent(&e);
        SDL_zero(e);e.type=SDL_MOUSEMOTION;e.motion.state=1;e.motion.x=420;e.motion.y=165;SDL_PushEvent(&e);
        SDL_zero(e);e.type=SDL_MOUSEBUTTONUP;e.button.button=1;e.button.x=420;e.button.y=165;SDL_PushEvent(&e);
        e.type=SDL_QUIT;SDL_PushEvent(&e);
}
static int load_file(scheme *s,const char *path){
    FILE *fp=fopen(path,"rb");
    if(!fp) return 1;
    scheme_load_named_file(s,fp,path);fclose(fp);return s->retcode;
}
static void bind_proc(scheme *s,const char *name,foreign_func f){
    scheme_define(s,s->global_env,mk_symbol(s,name),mk_foreign_func(s,f));
}
int main(int argc,char **argv){
    testing=argc>1 && !strcmp(argv[1],"--self-test");
    if(argc==3 && !strcmp(argv[1],"--playback-test")){probe_file=argv[2];testing=1;}
    SDL_SetMainReady();
    if(SDL_Init(SDL_INIT_VIDEO)) {fprintf(stderr,"%s\n",SDL_GetError());return 1;}
#ifdef _WIN32
    wchar_t path[32768]; DWORD n=GetModuleFileNameW(NULL,path,32768);
    if(!n||n>=32768||!wcsrchr(path,L'\\')) return 1;
    *wcsrchr(path,L'\\')=0;
    if(_wchdir(path)) return 1;
#else
    char *path=SDL_GetBasePath();
    if(!path||chdir(path)) return 1;
    SDL_free(path);
#endif
    if(!load_font()){fprintf(stderr,"Missing UI font\n");return 1;}
    scheme *s=scheme_init_new();
    if(!s) return 1;
    scheme_set_input_port_file(s,stdin);scheme_set_output_port_file(s,stdout);
    bind_proc(s,"host-ink",ink);
    bind_proc(s,"host-cache",scene_cache);
    bind_proc(s,"host-focus",text_focus);
    bind_proc(s,"host-budget",budget);
    bind_proc(s,"host-open",open_window);bind_proc(s,"host-event",next_event);
    bind_proc(s,"host-present",present);bind_proc(s,"host-fill",fill);
    bind_proc(s,"host-fullscreen",fullscreen);
    bind_proc(s,"host-load",media_load);bind_proc(s,"host-media",media_control);
    bind_proc(s,"host-view",media_view);
    scheme_define(s,s->global_env,mk_symbol(s,"host-test?"),testing&&!probe_file?s->T:s->F);
    int rc=load_file(s,"init.scm")||load_file(s,"desktop.scm")||failed||!frames||(probe_file && probe_stage!=20);
    if(rc && !testing) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"quickplayer","Startup or rendering failed. Check the bundled Scheme files and SDL video driver.",window);
    if(testing) fprintf(stderr,"SDL %s, frames %d, status %d%s%s\n",SDL_GetCurrentVideoDriver(),frames,rc,rc?": ":"",rc?SDL_GetError():"");
    if(scene) SDL_DestroyTexture(scene);
    if(layer) SDL_DestroyTexture(layer);
    for(int i=0;i<1024;i++) if(labels[i].bits) stbtt_FreeBitmap(labels[i].bits,NULL);
    release_icons();
    release_glyphs();
    SDL_free(font_file);
    media_close();
    scheme_deinit(s);free(s);
    SDL_DestroyTexture(texture);SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);
    SDL_Quit();return rc;
}
