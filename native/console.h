// SPDX-License-Identifier: GPL-3.0-only
// SDL editing events. Scheme owns the input, history and evaluator.
static int typing;
static pointer text_focus(scheme *s,pointer args){
    int on=s->vptr->is_pair(args)&&s->vptr->pair_car(args)!=s->F;
    if(on && s->vptr->is_string(s->vptr->pair_car(args))) on=2;
    if(on!=typing){
        typing=on;
        if(on) SDL_StartTextInput(); else SDL_StopTextInput();
    }
    return typing?s->T:s->F;
}
static pointer text_event(scheme *s,const char *raw){
    // TinyScheme indexes bytes. Reject non-ASCII rather than corrupting a form.
    char line[1025];int n=0;
    for(const unsigned char *p=(const unsigned char*)raw;*p;p++){
        if((*p>126 && typing!=2)||n>=1024) return key(s,"bad-input");
        if(typing==2 && *p=='\r') continue;
        if(typing==2 && *p=='\n'){line[n++]='\n';continue;}
        line[n++]=*p<32?' ':(char)*p;
    }
    line[n]=0;
    return event(s,"text",_cons(s,mk_string(s,line),s->NIL,0));
}
static pointer edit_key(scheme *s,SDL_KeyboardEvent *k){
    if(typing==2 && (k->keysym.mod & KMOD_SHIFT) && k->keysym.sym==SDLK_RETURN)
        return key(s,"newline");
    if(k->keysym.mod & KMOD_CTRL){
        if(k->keysym.sym==SDLK_v && !k->repeat){
            char *str=SDL_GetClipboardText();
            pointer result=text_event(s,str?str:"");SDL_free(str);return result;
        }
        if(k->keysym.sym==SDLK_l) return key(s,"clear");
        if(k->keysym.sym==SDLK_u) return key(s,"erase");
    }
    switch(k->keysym.sym){
    case SDLK_RETURN:case SDLK_KP_ENTER: return key(s,"enter");
    case SDLK_BACKSPACE:return key(s,"backspace");
    case SDLK_DELETE:return key(s,"delete");
    case SDLK_UP:return key(s,"up");
    case SDLK_DOWN:return key(s,"down");
    case SDLK_LEFT:return key(s,"left");
    case SDLK_RIGHT:return key(s,"right");
    case SDLK_HOME:return key(s,"home");
    case SDLK_END:return key(s,"end");
    case SDLK_PAGEUP:return key(s,"older");
    case SDLK_PAGEDOWN:return key(s,"newer");
    }
    return s->F;
}
// A runaway Scheme loop should not strand the player in the evaluator.
extern unsigned long qp_steps;
static pointer budget(scheme *s,pointer a){
    static int nesting;
    if(s->vptr->is_pair(a)&&s->vptr->pair_car(a)!=s->F){
        nesting=s->nesting_stack[s->file_i];qp_steps=750000;
    }else{
        qp_steps=0;s->nesting_stack[s->file_i]=nesting;
    }
    return s->T;
}
