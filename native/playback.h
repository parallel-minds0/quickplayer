// SPDX-License-Identifier: GPL-3.0-only
// Included by host.c. Only the SDL thread touches the renderer and Scheme.
#include <mpv/client.h>
#include <mpv/render.h>

static mpv_handle *player;
static mpv_render_context *video;
static SDL_Texture *picture;
static int vw,vh,loaded,paused,ended,dirty,media_ms,duration_ms;
static SDL_Rect views[64];
static int view_count;
static char *source;
static char audio_output[96];
static const char *probe_file;
static int probe_frames,probe_stage,probe_nonblack;
static Uint32 probe_start;
static SDL_atomic_t updated;
static int64_t dropped;
static double avsync;
static int sync_seen;
static char hw[64]="software";
static Uint32 wake_event;

static void on_frame(void *ctx){ if(!SDL_AtomicSet(&updated,1) && wake_event!=(Uint32)-1){
    SDL_Event e;SDL_zero(e);e.type=wake_event;SDL_PushEvent(&e);
} }
static void media_error(const char *msg){
    loaded=0;
    SDL_SetWindowTitle(window,"quickplayer   |   Cannot play this file. Drop another video.");
    if(probe_file) { fprintf(stderr,"%s\n",msg);failed=1; }
    else SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"quickplayer",msg,window);
}
static void media_close(void){
    if(video) mpv_render_context_free(video);
    if(player) mpv_terminate_destroy(player);
    if(picture) SDL_DestroyTexture(picture);
    SDL_free(source);
    player=NULL;video=NULL;picture=NULL;source=NULL;
}
static int media_init(void){
    wake_event=SDL_RegisterEvents(1);
    player=mpv_create();
    if(!player) return 0;
    mpv_set_option_string(player,"config","no");
    mpv_set_option_string(player,"load-scripts","no");
    mpv_set_option_string(player,"ytdl","no");
    mpv_set_option_string(player,"load-unsafe-playlists","no");
    mpv_set_option_string(player,"audio-display","no");
    mpv_set_option_string(player,"vo","libmpv");
    mpv_set_option_string(player,"hwdec","auto-copy");
    mpv_set_option_string(player,"keep-open","yes");
    mpv_set_option_string(player,"osd-level","0");
    mpv_set_option_string(player,"audio-client-name","quickplayer");
    if(probe_file) mpv_set_option_string(player,"volume","0");
    if(mpv_initialize(player)<0) return 0;
    mpv_render_param init[]={{MPV_RENDER_PARAM_API_TYPE,(void*)MPV_RENDER_API_TYPE_SW},{0}};
    if(mpv_render_context_create(&video,player,init)<0) return 0;
    mpv_render_context_set_update_callback(video,on_frame,NULL);
    mpv_observe_property(player,1,"time-pos",MPV_FORMAT_DOUBLE);
    mpv_observe_property(player,2,"duration",MPV_FORMAT_DOUBLE);
    mpv_observe_property(player,3,"pause",MPV_FORMAT_FLAG);
    mpv_observe_property(player,4,"eof-reached",MPV_FORMAT_FLAG);
    mpv_observe_property(player,5,"current-ao",MPV_FORMAT_STRING);
    if(probe_file){
        mpv_observe_property(player,6,"frame-drop-count",MPV_FORMAT_INT64);
        mpv_observe_property(player,7,"avsync",MPV_FORMAT_DOUBLE);
        mpv_observe_property(player,8,"hwdec-current",MPV_FORMAT_STRING);
    }
    return 1;
}
static void update_title(void){
    if(!loaded||!source) return;
    const char *name=source;
    for(const char *p=source;*p;p++) if(*p=='/'||*p=='\\') name=p+1;
    char title[1024];
    SDL_snprintf(title,sizeof(title),"quickplayer   |   %s   |   %s%02d:%02d / %02d:%02d   |   F12 Workspace",
      name,ended?"Finished  ":paused?"Paused  ":"",media_ms/60000,media_ms/1000%60,
      duration_ms/60000,duration_ms/1000%60);
    SDL_SetWindowTitle(window,title);
}
static void media_pump(void){
    if(!player) return;
    for(;;){
        mpv_event *e=mpv_wait_event(player,0);
        if(!e||e->event_id==MPV_EVENT_NONE) break;
        if(e->event_id==MPV_EVENT_FILE_LOADED){loaded=1;dirty=1;update_title();}
        if(e->event_id==MPV_EVENT_END_FILE){
            mpv_event_end_file *end=e->data;
            if(end->reason==MPV_END_FILE_REASON_ERROR) media_error(mpv_error_string(end->error));
        }
        if(e->event_id==MPV_EVENT_COMMAND_REPLY && e->error<0 && e->reply_userdata==9)
            media_error(mpv_error_string(e->error));
        if(e->event_id!=MPV_EVENT_PROPERTY_CHANGE) continue;
        mpv_event_property *p=e->data;
        if(!p->data||p->format==MPV_FORMAT_NONE) continue;
        int second=media_ms/1000;
        switch(e->reply_userdata){
        case 6: dropped=*(int64_t*)p->data;break;
        case 7: sync_seen=1;avsync=*(double*)p->data;break;
        case 8: SDL_strlcpy(hw,*(char**)p->data,sizeof(hw));break;
        case 1: media_ms=(int)(*(double*)p->data*1000);break;
        case 2: duration_ms=(int)(*(double*)p->data*1000);break;
        case 3: paused=*(int*)p->data;break;
        case 4: ended=*(int*)p->data;break;
        case 5: SDL_strlcpy(audio_output,*(char**)p->data,sizeof(audio_output));break;
        }
        if(second!=media_ms/1000||(e->reply_userdata!=1 && e->reply_userdata<6)) update_title();
    }
    if(video && SDL_AtomicSet(&updated,0))
        if(mpv_render_context_update(video)&MPV_RENDER_UPDATE_FRAME) dirty=1;
}
static void set_pause(int value){
    mpv_set_property_async(player,0,"pause",MPV_FORMAT_FLAG,&value);
}
static void seek_media(const char *seconds,const char *mode){
    const char *cmd[]={"seek",seconds,mode,NULL};mpv_command_async(player,0,cmd);
}
static pointer media_load(scheme *s,pointer a){
    struct scheme_interface *v=s->vptr;
    if(!v->is_pair(a)||!v->is_string(v->pair_car(a))) return s->F;
    if(!player && !media_init()){
        media_close();media_error("Unable to initialize libmpv.");return s->F;
    }
    SDL_free(source);source=SDL_strdup(v->string_value(v->pair_car(a)));
    loaded=paused=ended=media_ms=duration_ms=0;
    SDL_SetWindowTitle(window,"quickplayer   |   Opening video...");
    const char *cmd[]={"loadfile",source,"replace",NULL};
    if(mpv_command_async(player,9,cmd)<0){media_error("Could not open video.");return s->F;}
    set_pause(0);
    return s->T;
}
static pointer media_control(scheme *s,pointer a){
    struct scheme_interface *v=s->vptr;
    if(!player||!v->is_pair(a)||!v->is_string(v->pair_car(a))) return s->F;
    const char *op=v->string_value(v->pair_car(a));
    if(!strcmp(op,"play")||!strcmp(op,"pause")){
        int stop=!strcmp(op,"pause");
        if(!stop && ended) seek_media("0","absolute+exact");
        set_pause(stop);return s->T;
    }
    if(!strcmp(op,"speed")){
        pointer rest=v->pair_cdr(a);
        if(!v->is_pair(rest)||!v->is_number(v->pair_car(rest))) return s->F;
        double rate=v->rvalue(v->pair_car(rest));
        if(!(rate>=0.1 && rate<=4.0)) return s->F;
        return mpv_set_property_async(player,0,"speed",MPV_FORMAT_DOUBLE,&rate)>=0?s->T:s->F;
    }
    if(!strcmp(op,"volume") || !strcmp(op,"seek")){
        pointer rest=v->pair_cdr(a);
        if(!v->is_pair(rest)||!v->is_integer(v->pair_car(rest))) return s->F;
        long value=v->ivalue(v->pair_car(rest));
        if(!strcmp(op,"volume")){
            double volume=probe_file?0:SDL_clamp(value,0,100);
            return mpv_set_property_async(player,0,"volume",MPV_FORMAT_DOUBLE,&volume)>=0?s->T:s->F;
        }
        char time[48];
        value=SDL_clamp(value,0,duration_ms);
        SDL_snprintf(time,sizeof(time),"%ld.%03ld",value/1000,value%1000);
        seek_media(time,"absolute+exact");
        return s->T;
    }
    if(!strcmp(op,"position")) return mk_integer(s,media_ms);
    if(!strcmp(op,"duration")) return mk_integer(s,duration_ms);
    if(!strcmp(op,"playing")) return loaded&&!paused&&!ended?s->T:s->F;
    if(!strcmp(op,"toggle")){
        if(ended){ seek_media("0","absolute+exact");set_pause(0); }
        else {const char *cmd[]={"cycle","pause",NULL};mpv_command_async(player,0,cmd);}
    }else if(!strcmp(op,"left")) seek_media("-1","relative+exact");
    else if(!strcmp(op,"right")) seek_media("1","relative+exact");
    return s->T;
}
static pointer media_view(scheme *s,pointer a){
    struct scheme_interface *v=s->vptr;
    if(view_count>=64 || v->list_length(s,a)!=4) return s->F;
    int n[4];
    for(int i=0;i<4;i++){
        pointer p=v->pair_car(a);
        if(!v->is_integer(p)||v->ivalue(p)<0||v->ivalue(p)>4096) return s->F;
        n[i]=(int)v->ivalue(p);a=v->pair_cdr(a);
    }
    if(!n[2]||!n[3]||n[0]+n[2]>width||n[1]+n[3]>height) return s->F;
    views[view_count++]=(SDL_Rect){n[0],n[1],n[2],n[3]};
    return s->T;
}
static SDL_Rect scale_view(SDL_Rect r,int w,int h){
    int x=r.x*w/width,y=r.y*h/height;
    return (SDL_Rect){x,y,(r.x+r.w)*w/width-x,(r.y+r.h)*h/height-y};
}
static int video_present(void){
    int w,h;
    if(!loaded||!view_count) return 1;
    if(SDL_GetRendererOutputSize(renderer,&w,&h)||w<1||h<1) return 1;
    SDL_Rect target=scale_view(views[0],w,h);
    if(target.w<1||target.h<1) return 1;
    if(!picture||vw!=target.w||vh!=target.h){
        if(picture) SDL_DestroyTexture(picture);
        vw=target.w;vh=target.h;
        picture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGB888,SDL_TEXTUREACCESS_STREAMING,vw,vh);
        dirty=1;
    }
    if(!picture) return 0;
    if(dirty){
        void *pixels;int pitch;
        if(SDL_LockTexture(picture,NULL,&pixels,&pitch)) return 0;
        int size[]={vw,vh},block=0;size_t stride=pitch;
        mpv_render_param params[]={
          {MPV_RENDER_PARAM_SW_SIZE,size},{MPV_RENDER_PARAM_SW_FORMAT,"bgr0"},
          {MPV_RENDER_PARAM_SW_STRIDE,&stride},{MPV_RENDER_PARAM_SW_POINTER,pixels},
          {MPV_RENDER_PARAM_BLOCK_FOR_TARGET_TIME,&block},{0}};
        int rc=mpv_render_context_render(video,params);
        if(probe_file && rc>=0){
            probe_frames++;
            for(int y=0;y<vh;y+=17) for(int x=0;x<vw;x+=17)
                if(((Uint32*)((char*)pixels+y*pitch))[x]&0xf0f0f0) probe_nonblack=1;
        }
        SDL_UnlockTexture(picture);
        if(rc<0) return 0;
        dirty=0;
    }
    for(int i=0;i<view_count;i++){
        SDL_Rect r=scale_view(views[i],w,h);
        if(SDL_RenderCopy(renderer,picture,NULL,&r)) return 0;
    }
    return 1;
}

// Exercise the same event path as a desktop drop. No system volume changes.
static void probe_mouse(Uint32 type,int x,int y){
    SDL_Event e;SDL_zero(e);e.type=type;
    if(type==SDL_MOUSEMOTION){
        e.motion.x=x*3;e.motion.y=y*3;e.motion.state=SDL_BUTTON_LMASK;
    }else{
        e.button.button=SDL_BUTTON_LEFT;e.button.x=x*3;e.button.y=y*3;
    }
    SDL_PushEvent(&e);
}
static void playback_probe(void){
    Uint32 t=SDL_GetTicks()-probe_start;
    SDL_Event e;SDL_zero(e);e.type=SDL_KEYDOWN;
    if(t>23000){
        fprintf(stderr,"Playback timeout stage=%d loaded=%d time=%d frames=%d audio=%s\n",
                probe_stage,loaded,media_ms,probe_frames,audio_output);
        failed=1;return;
    }
    switch(probe_stage){
    case 0:e.type=SDL_DROPFILE;e.drop.file=SDL_strdup(probe_file);break;
    case 1:if(media_ms<800||probe_frames<3||!probe_nonblack||!audio_output[0]) return;
        probe_mouse(SDL_MOUSEBUTTONDOWN,12,170);
        probe_mouse(SDL_MOUSEBUTTONUP,12,170);
        probe_stage++;return;
    case 2:if(!paused) return;
        probe_mouse(SDL_MOUSEBUTTONDOWN,9,159);
        probe_mouse(SDL_MOUSEMOTION,10,159);
        probe_mouse(SDL_MOUSEBUTTONUP,10,159);
        probe_stage++;return;
    case 3:if(abs(media_ms-(int)(duration_ms*2.0/303))>150) return;
        e.key.keysym.sym=SDLK_F12;break;
    case 4:if(!paused) return;
        probe_mouse(SDL_MOUSEBUTTONDOWN,250,80);
        probe_mouse(SDL_MOUSEBUTTONUP,250,80);
        probe_stage++;return;
    case 5:if(!typing) return;
        type_form("(define (jump) (seek 2))");
        type_form("(jump)");
        type_form("(layout! 60 70)");
        type_form("(accent! 255 160 75)");
        type_form("(speed 1.25)");
        probe_stage++;return;
    case 6:if(!paused||abs(media_ms-2000)>150) return;
        type_form("(play)");probe_stage++;return;
    case 7:if(paused||media_ms<2800) return;
        type_form("(pause)");probe_stage++;return;
    case 8:if(!paused) return;
        type_form("(speed 1)");
        type_form("(reset-ui!)");
        push_key(SDLK_ESCAPE);
        probe_mouse(SDL_MOUSEBUTTONDOWN,15,143);
        probe_mouse(SDL_MOUSEBUTTONUP,15,143);
        probe_stage++;return;
    case 9:if(paused||media_ms<3500) return;e.key.keysym.sym=SDLK_F12;break;
    case 10:if(media_ms<9200 || !sync_seen) return;
        fprintf(stderr,"HW=%s drops=%lld A/V offset=%.3f s\n",hw,(long long)dropped,avsync);
        fprintf(stderr,"Playback probe: %d ms of %d ms, %d renders, audio=%s, elapsed=%u ms\n",
                media_ms,duration_ms,probe_frames,audio_output,t);
        e.type=SDL_QUIT;break;
    default:return;
    }
    SDL_PushEvent(&e);probe_stage++;
}
