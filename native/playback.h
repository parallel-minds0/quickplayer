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
static int preview_sid;
static int sequence_start=-1,probe_target,probe_sequence,probe_length;
static char *queued_sequence,*queued_options;
static int source_audio_count,reading_source;
static int load_sequence(const char *url,const char *options){
    const char *cmd[]={"loadfile",url,"replace",options?"-1":NULL,options,NULL};
    return mpv_command_async(player,9,cmd);
}
static void clear_queue(void){
    SDL_free(queued_sequence);queued_sequence=NULL;
    SDL_free(queued_options);queued_options=NULL;
}
static int audio_streams(void){
    int64_t n=0;
    int count=0;
    mpv_get_property(player,"track-list/count",MPV_FORMAT_INT64,&n);
    for(int64_t i=0;i<n;i++){
        char key[64];
        SDL_snprintf(key,sizeof(key),"track-list/%d/type",(int)i);
        char *type=mpv_get_property_string(player,key);
        if(type && !strcmp(type,"audio")) count++;
        mpv_free(type);
    }
    return count;
}
static void seek_media(const char *seconds,const char *mode);
static char audio_output[96];
static const char *probe_file;
static int probe_frames,probe_stage,probe_nonblack,probe_gap_black,probe_gap_return;
static Uint32 probe_start;
static SDL_atomic_t updated;
static int64_t dropped;
static double avsync;
static int sync_seen,probe_muted;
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
    clear_queue();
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
    mpv_set_option_string(player,"sub-auto","exact");
    mpv_set_option_string(player,"vo","libmpv");
    mpv_set_option_string(player,"hwdec","auto-copy");
    mpv_set_option_string(player,"keep-open","yes");
    mpv_set_option_string(player,"osd-level","0");
    mpv_set_option_string(player,"audio-client-name","quickplayer");
    if(probe_file) mpv_set_option_string(player,"volume","0");
    if(probe_file && SDL_getenv("QP_TEST_NULL_AUDIO"))
        mpv_set_option_string(player,"ao","null");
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
        mpv_observe_property(player,10,"mute",MPV_FORMAT_FLAG);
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
        if(e->event_id==MPV_EVENT_FILE_LOADED){
            preview_sid=0;
            // Multiple Scheme edits can arrive before libmpv finishes opening
            // a sequence. Only the most recent complete sequence is needed.
            if(queued_sequence){
                if(load_sequence(queued_sequence,queued_options)<0) media_error("Could not open sequence.");
                clear_queue();
                continue;
            }
            if(reading_source){source_audio_count=audio_streams();reading_source=0;}
            loaded=1;dirty=1;update_title();
            if(sequence_start>=0){
                char time[48];
                SDL_snprintf(time,sizeof(time),"%d.%03d",sequence_start/1000,sequence_start%1000);
                seek_media(time,"absolute+exact");
                if(probe_file){probe_target=sequence_start;probe_sequence=1;}
                sequence_start=-1;
            }
        }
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
        case 10: probe_muted=*(int*)p->data;break;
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
    clear_queue();
    SDL_free(source);source=SDL_strdup(v->string_value(v->pair_car(a)));
    sequence_start=-1;
    reading_source=1;source_audio_count=0;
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
    if(!strcmp(op,"stop")){
        clear_queue();
        sequence_start=-1;
        const char *cmd[]={"stop",NULL};
        mpv_command(player,cmd);
        loaded=paused=ended=media_ms=duration_ms=reading_source=source_audio_count=0;
        SDL_free(source);source=NULL;
        SDL_SetWindowTitle(window,"Quickplayer");
        return s->T;
    }
    if(!strcmp(op,"ready")) return loaded?s->T:s->F;
    if(!strcmp(op,"audio-count")) return mk_integer(s,source_audio_count);
    if(!strcmp(op,"sequence")){
        pointer rest=v->pair_cdr(a);
        int nargs=v->list_length(s,rest);
        if((!loaded && sequence_start<0) || (nargs!=2 && nargs!=3) || !v->is_string(v->pair_car(rest))) return s->F;
        const char *url=v->string_value(v->pair_car(rest));
        pointer at=v->pair_car(v->pair_cdr(rest));
        if(strncmp(url,"edl://",6) || !v->is_integer(at)) return s->F;
        char *options=NULL;
        if(nargs==3){
            pointer mix=v->pair_car(v->pair_cdr(v->pair_cdr(rest)));
            if(!v->is_string(mix)) return s->F;
            const char *filter=v->string_value(mix);
            size_t len=strlen(filter)+32;
            options=SDL_malloc(len);
            if(!options) return s->F;
            SDL_snprintf(options,len,"lavfi-complex=\"%s\"",filter);
        }
        if(!loaded){
            char *next=SDL_strdup(url);
            if(!next){SDL_free(options);return s->F;}
            clear_queue();queued_sequence=next;queued_options=options;
        }else{
            int rc=load_sequence(url,options);
            SDL_free(options);
            if(rc<0) return s->F;
        }
        sequence_start=media_ms=(int)v->ivalue(at);
        loaded=ended=0;
        return s->T;
    }
    if(!strcmp(op,"play")||!strcmp(op,"pause")){
        int stop=!strcmp(op,"pause");
        if(!stop && ended) seek_media("0","absolute+exact");
        set_pause(stop);return s->T;
    }
    if(!strcmp(op,"command")){
        // Pass individual arguments to libmpv without parsing command text.
        const char *cmd[4]={0};
        int n=0;
        for(a=v->pair_cdr(a);v->is_pair(a);a=v->pair_cdr(a)){
            if(n==3 || !v->is_string(v->pair_car(a))) return s->F;
            cmd[n++]=v->string_value(v->pair_car(a));
        }
        // Refresh the subtitle picker only after mpv has applied the change.
        if(n && (!strcmp(cmd[0],"sub-add") || !strcmp(cmd[0],"sub-remove") ||
                 (n==3 && !strcmp(cmd[0],"set") &&
                  (!strcmp(cmd[1],"sid") || !strcmp(cmd[1],"sub-visibility"))))){
            if(mpv_command(player,cmd)<0) return s->F;
            if(n==2 && !strcmp(cmd[0],"sub-remove") && atoi(cmd[1])==preview_sid) preview_sid=0;
            return s->T;
        }
        return n && mpv_command_async(player,0,cmd)>=0?s->T:s->F;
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
            double volume=probe_file?0:SDL_clamp(value,0,130);
            return mpv_set_property_async(player,0,"volume",MPV_FORMAT_DOUBLE,&volume)>=0?s->T:s->F;
        }
        char time[48];
        if(sequence_start>=0){
            sequence_start=media_ms=(int)value;
            return s->T;
        }
        value=SDL_clamp(value,0,duration_ms);
        SDL_snprintf(time,sizeof(time),"%ld.%03ld",value/1000,value%1000);
        seek_media(time,"absolute+exact");
        return s->T;
    }
    if(!strcmp(op,"position")) return mk_integer(s,sequence_start>=0?sequence_start:media_ms);
    if(!strcmp(op,"duration")) return mk_integer(s,duration_ms);
    if(!strcmp(op,"dirty")) return dirty?s->T:s->F;
    if(!strcmp(op,"playing")) return loaded&&!paused&&!ended?s->T:s->F;
    if(!strcmp(op,"toggle")){
        if(ended){ seek_media("0","absolute+exact");set_pause(0); }
        else {const char *cmd[]={"cycle","pause",NULL};mpv_command_async(player,0,cmd);}
    }else return s->F;
    return s->T;
}
static pointer media_view(scheme *s,pointer a){
    struct scheme_interface *v=s->vptr;
    if(view_count>=64 || v->list_length(s,a)!=4) return s->F;
    int n[4];
    for(int i=0;i<4;i++){
        pointer p=v->pair_car(a);
        if(!v->is_integer(p)||v->ivalue(p)<0||v->ivalue(p)>16384) return s->F;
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
            int visible=0;
            for(int y=0;y<vh;y+=17) for(int x=0;x<vw;x+=17)
                if(((Uint32*)((char*)pixels+y*pitch))[x]&0xf0f0f0) visible=1;
            if(visible) probe_nonblack=1;
            if(probe_stage==18 && media_ms<probe_target-300 && !visible) probe_gap_black=1;
            if(probe_stage==18 && media_ms>probe_target && visible) probe_gap_return=1;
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
    case 10:if(media_ms<4000) return;
        push_key(SDLK_9);push_key(SDLK_m);
        e.key.keysym.sym=SDLK_p;break;
    case 11:if(!paused||!probe_muted) return;
        e.key.keysym.sym=SDLK_RIGHT;e.key.keysym.mod=KMOD_SHIFT;break;
    case 12:if(media_ms<4900) return;
        push_key(SDLK_m);push_key(SDLK_0);
        e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_RIGHT;
        e.button.x=300;e.button.y=200;break;
    case 13:if(paused || probe_muted || media_ms<9200 || !sync_seen) return;
        push_key(SDLK_p);push_key(SDLK_F12);probe_stage++;return;
    case 14:if(!paused) return;
        // Cut at the current position and move the first clip to the end.
        probe_mouse(SDL_MOUSEBUTTONDOWN,110,143);
        probe_mouse(SDL_MOUSEBUTTONUP,110,143);
        probe_mouse(SDL_MOUSEBUTTONDOWN,11,165);
        probe_mouse(SDL_MOUSEMOTION,310,165);
        probe_mouse(SDL_MOUSEBUTTONUP,310,165);
        probe_stage++;return;
    case 15:if(!loaded || !paused || !probe_sequence) return;
        if(abs(media_ms-probe_target)>160) return;
        push_key(SDLK_s);
        push_key(SDLK_SPACE);
        probe_stage++;return;
    case 16:if(paused || media_ms<probe_target+300) return;
        // Undo the stitch, remove the moved clip and verify the shorter EDL.
        probe_mouse(SDL_MOUSEBUTTONDOWN,178,143);
        probe_mouse(SDL_MOUSEBUTTONUP,178,143);
        probe_length=probe_target;probe_sequence=0;
        e.key.keysym.sym=SDLK_DELETE;break;
    case 17:if(!probe_sequence || !loaded || abs(duration_ms-probe_length)>160 || media_ms<probe_target+150) return;
        // Cross the leading gap and check both sides of the media boundary.
        seek_media("-1.5","relative+exact");
        probe_stage++;return;
    case 18:if(!probe_gap_black || !probe_gap_return || media_ms<probe_target+200) return;
        // Duplicate the active row. Both audio inputs must feed the mix.
        probe_sequence=0;
        probe_mouse(SDL_MOUSEBUTTONDOWN,88,127);
        probe_mouse(SDL_MOUSEBUTTONUP,88,127);
        probe_stage++;return;
    case 19:if(!probe_sequence || !loaded || media_ms<probe_target+250) return;
        {
            char *mix=mpv_get_property_string(player,"lavfi-complex");
            if(!mix || !strstr(mix,"amix=inputs=2")) failed=1;
            fprintf(stderr,"Stacked playback: %s\n",mix?mix:"missing mix");
            mpv_free(mix);
        }
        fprintf(stderr,"HW=%s drops=%lld A/V offset=%.3f s\n",hw,(long long)dropped,avsync);
        fprintf(stderr,"Playback probe: %d ms of %d ms, %d renders, audio=%s, elapsed=%u ms\n",
                media_ms,duration_ms,probe_frames,audio_output,t);
        e.type=SDL_QUIT;break;
    default:return;
    }
    SDL_PushEvent(&e);probe_stage++;
}
