// The window size is in SDL points. Ink and video still render to the
// full renderer output. Scheme chooses a logical layout for each window.
static pointer grid_control(scheme *s,pointer args){
    struct scheme_interface *v=s->vptr;
    if(!v->is_pair(args)){
        int w,h;
        SDL_GetWindowSize(drawing?drawing->handle:window,&w,&h);
        return _cons(s,mk_integer(s,w),_cons(s,mk_integer(s,h),s->NIL,0),0);
    }
    if(v->list_length(s,args)!=2 || dots || view_count) return s->F;
    pointer w=v->pair_car(args),h=v->pair_car(v->pair_cdr(args));
    if(!v->is_integer(w)||!v->is_integer(h)||v->ivalue(w)<1||v->ivalue(h)<1||
       v->ivalue(w)>16384||v->ivalue(h)>16384) return s->F;
    if(width!=v->ivalue(w)||height!=v->ivalue(h)) dirty=1;
    width=v->ivalue(w);height=v->ivalue(h);
    return s->T;
}
static pointer scale_preference(scheme *s,pointer args){
    if(testing) return mk_integer(s,100);
    char *dir=SDL_GetPrefPath("Quickplayer","Quickplayer"),*path=NULL;
    if(!dir) return s->F;
    int len=SDL_asprintf(&path,"%sui-scale.txt",dir);
    SDL_free(dir);
    if(len<0) return s->F;
    struct scheme_interface *v=s->vptr;
    int write=v->is_pair(args),value=100;
    if(write){
        pointer p=v->pair_car(args);
        if(!v->is_integer(p) || v->ivalue(p)<50 || v->ivalue(p)>200){
            SDL_free(path);return s->F;
        }
        value=(int)v->ivalue(p);
    }
    SDL_RWops *file=SDL_RWFromFile(path,write?"wb":"rb");
    SDL_free(path);
    if(!file) return s->F;
    char buf[12]={0};
    int ok=1;
    if(write){
        int n=SDL_snprintf(buf,sizeof(buf),"%d\n",value);
        ok=SDL_RWwrite(file,buf,1,n)==(size_t)n;
    }else{
        SDL_RWread(file,buf,1,sizeof(buf)-1);
        value=SDL_atoi(buf);
    }
    if(SDL_RWclose(file)) ok=0;
    return ok?mk_integer(s,value):s->F;
}
