// SPDX-License-Identifier: GPL-3.0-only
// SRT interchange for the Scheme cue vector. Times are integer milliseconds.
#include <errno.h>
#define MAX_CUES 10000
#define MAX_SRT (8*1024*1024)
static int cue_time(const char *p){
    if(p[2]!=':' || p[5]!=':' || (p[8]!=',' && p[8]!='.')) return -1;
    int n=0;
    for(int i=0;i<12;i++){
        if(i==2 || i==5 || i==8) continue;
        if(p[i]<'0'||p[i]>'9') return -1;
        n=n*10+p[i]-'0';
    }
    if(p[3]>'5'||p[6]>'5') return -1;
    return (n/10000000)*3600000+(n/100000%100)*60000+n%100000;
}
static int parse_srt(scheme *s,char *p,pointer cues){
    struct scheme_interface *v=s->vptr;
    int count=0;
    while(*p){
        p+=strspn(p,"\n");
        if(!*p) break;
        size_t digits=strspn(p,"0123456789");
        if(digits && p[digits]=='\n') p+=digits+1;
        if(strcspn(p,"\n")!=29 || strncmp(p+12," --> ",5) || p[29]!='\n') return -1;
        int start=cue_time(p),end=cue_time(p+17);
        if(start<0 || end<=start || count>=MAX_CUES) return -1;
        p+=30;
        char *stop=strstr(p,"\n\n");
        if(!stop) stop=p+strlen(p);
        int len=(int)(stop-p);
        if(len && p[len-1]=='\n') len--;
        if(len<1 || len>4096 || *p=='\n') return -1;
        if(cues){
            pointer row=v->mk_vector(s,3);
            v->set_vector_elem(cues,count,row);
            v->set_vector_elem(row,0,mk_integer(s,start));
            v->set_vector_elem(row,1,mk_integer(s,end));
            char tail=p[len];
            p[len]=0;
            v->set_vector_elem(row,2,mk_string(s,p));
            p[len]=tail;
        }
        count++;p=stop;
    }
    return count;
}
static pointer read_srt(scheme *s,const char *path){
    SDL_RWops *file=SDL_RWFromFile(path,"rb");
    if(!file) return s->F;
    Sint64 size=SDL_RWsize(file);
    if(size<1 || size>MAX_SRT){SDL_RWclose(file);return s->F;}
    size_t len;
    char *raw=SDL_LoadFile_RW(file,&len,1);
    if(!raw) return s->F;
    char *in=raw,*out=raw;
    if(!strncmp(in,"\xef\xbb\xbf",3)) in+=3;
    while(*in){if(*in!='\r') *out++=*in;in++;}
    *out=0;
    int count=in==raw+len?parse_srt(s,raw,NULL):0;
    pointer cues=s->F;
    if(count>0){
        cues=s->vptr->mk_vector(s,count);
        parse_srt(s,raw,cues);
    }
    SDL_free(raw);
    return cues;
}
static void timestamp_srt(char *out,int ms){
    SDL_snprintf(out,13,"%02d:%02d:%02d,%03d",ms/3600000,ms/60000%60,ms/1000%60,ms%1000);
}
static char *encode_srt(scheme *s,pointer cues){
    struct scheme_interface *v=s->vptr;
    if(!v->is_vector(cues)) return NULL;
    long count=v->vector_length(cues);
    if(count<1 || count>MAX_CUES) return NULL;
    size_t cap=256,len=0;
    char *buf=SDL_malloc(cap);
    if(!buf) return NULL;
    for(int i=0;i<count;i++){
        pointer row=v->vector_elem(cues,i);
        if(!v->is_vector(row)||v->vector_length(row)!=3) goto bad;
        pointer a=v->vector_elem(row,0),b=v->vector_elem(row,1),text=v->vector_elem(row,2);
        if(!v->is_integer(a)||!v->is_integer(b)||!v->is_string(text)||
           v->ivalue(a)<0||v->ivalue(a)>=v->ivalue(b)||v->ivalue(b)>=360000000) goto bad;
        char start[13],end[13];
        timestamp_srt(start,v->ivalue(a));timestamp_srt(end,v->ivalue(b));
        const char *line=v->string_value(text);
        size_t n=strlen(line);
        if(!n || n>4096 || *line=='\n'||line[n-1]=='\n'||strstr(line,"\n\n")) goto bad;
        if(len+n+48>cap){
            cap=(len+n+48)*2;
            char *next=SDL_realloc(buf,cap);
            if(!next) goto bad;
            buf=next;
        }
        len+=SDL_snprintf(buf+len,cap-len,"%d\n%s --> %s\n%s\n\n",i+1,start,end,line);
        if(len>MAX_SRT) goto bad;
    }
    return buf;
bad:
    SDL_free(buf);return NULL;
}
// Exclusive creation protects both the original and earlier exports.
static pointer save_srt(scheme *s,const char *base,const char *data){
    for(int i=1;i<=999;i++){
        char *path=NULL;
        if(SDL_asprintf(&path,"%s.edited-%d.srt",base,i)<0) return s->F;
#ifdef _WIN32
        wchar_t *wide=(wchar_t*)SDL_iconv_string("UTF-16LE","UTF-8",path,strlen(path)+1);
        if(!wide){SDL_free(path);return s->F;}
        FILE *fp=_wfopen(wide,L"wbx");
        int err=errno;
        SDL_free(wide);
#else
        FILE *fp=fopen(path,"wbx");
        int err=errno;
#endif
        if(fp){
            int ok=fputs(data,fp)>=0;
            if(fclose(fp)) ok=0;
            pointer result=ok?mk_string(s,path):s->F;
            SDL_free(path);return result;
        }
        SDL_free(path);
        if(err!=EEXIST) break;
    }
    return s->F;
}
static int preview_srt(const char *data){
    if(!loaded || !player) return 0;
    char *url=NULL;
    if(SDL_asprintf(&url,"memory://%s",data)<0) return 0;
    const char *add[]={"sub-add",url,"select","quickplayer edit",NULL};
    int rc=mpv_command(player,add);
    SDL_free(url);
    if(rc<0) return 0;
    int64_t sid=0;
    if(mpv_get_property(player,"sid",MPV_FORMAT_INT64,&sid)<0) return 0;
    if(preview_sid && preview_sid!=sid){
        char id[24]; SDL_snprintf(id,sizeof(id),"%d",preview_sid);
        const char *remove[]={"sub-remove",id,NULL};
        mpv_command(player,remove);
    }
    preview_sid=(int)sid;
    mpv_set_property_string(player,"sub-visibility","yes");
    return 1;
}
// Snapshot mpv's real track IDs. Never expose memory:// subtitle contents.
static const mpv_node *track_field(const mpv_node *node,const char *key,mpv_format format){
    if(node->format!=MPV_FORMAT_NODE_MAP) return NULL;
    mpv_node_list *fields=node->u.list;
    for(int i=0;i<fields->num;i++)
        if(!strcmp(fields->keys[i],key) && fields->values[i].format==format)
            return &fields->values[i];
    return NULL;
}
static pointer subtitle_tracks(scheme *s){
    pointer result=s->NIL;
    mpv_node tracks={0};
    if(!player || !loaded || mpv_get_property(player,"track-list",MPV_FORMAT_NODE,&tracks)<0)
        return result;
    int visible=1;
    int64_t sid=-1;
    mpv_get_property(player,"sid",MPV_FORMAT_INT64,&sid);
    mpv_get_property(player,"sub-visibility",MPV_FORMAT_FLAG,&visible);
    if(tracks.format==MPV_FORMAT_NODE_ARRAY){
        for(int i=tracks.u.list->num-1;i>=0;i--){
            const mpv_node *n=&tracks.u.list->values[i];
            const mpv_node *type=track_field(n,"type",MPV_FORMAT_STRING);
            const mpv_node *id=track_field(n,"id",MPV_FORMAT_INT64);
            if(!type || strcmp(type->u.string,"sub") || !id) continue;
            const mpv_node *title=track_field(n,"title",MPV_FORMAT_STRING);
            const mpv_node *lang=track_field(n,"lang",MPV_FORMAT_STRING);
            const mpv_node *path=track_field(n,"external-filename",MPV_FORMAT_STRING);
            const mpv_node *ext=track_field(n,"external",MPV_FORMAT_FLAG);
            int preview=id->u.int64==preview_sid;
            if(path && !strncmp(path->u.string,"memory://",9)) path=NULL;
            pointer row=s->vptr->mk_vector(s,7);
            s->vptr->set_vector_elem(row,0,mk_integer(s,(long)id->u.int64));
            s->vptr->set_vector_elem(row,1,mk_string(s,preview?"quickplayer edit":title?title->u.string:""));
            s->vptr->set_vector_elem(row,2,path?mk_string(s,path->u.string):s->F);
            s->vptr->set_vector_elem(row,3,visible && id->u.int64==sid?s->T:s->F);
            s->vptr->set_vector_elem(row,4,ext && ext->u.flag?s->T:s->F);
            s->vptr->set_vector_elem(row,5,mk_string(s,lang?lang->u.string:""));
            s->vptr->set_vector_elem(row,6,preview?s->T:s->F);
            result=_cons(s,row,result,0);
        }
    }
    mpv_free_node_contents(&tracks);
    return result;
}
static pointer subtitles(scheme *s,pointer args){
    struct scheme_interface *v=s->vptr;
    if(v->list_length(s,args)!=2 || !v->is_string(v->pair_car(args))) return s->F;
    const char *op=v->string_value(v->pair_car(args));
    pointer arg=v->pair_car(v->pair_cdr(args));
    if(!strcmp(op,"tracks")) return subtitle_tracks(s);
    if(!strcmp(op,"confirm")){
        const SDL_MessageBoxButtonData buttons[]={
            {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT,1,"Save copy"},
            {0,2,"Discard"},
            {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Cancel"}
        };
        SDL_MessageBoxData box={SDL_MESSAGEBOX_WARNING,window,"quickplayer",
            "Save your subtitle edits before continuing?",3,buttons,NULL};
        int choice=0;
        if(!testing && SDL_ShowMessageBox(&box,&choice)<0) choice=0;
        return mk_integer(s,testing?2:choice);
    }
    if(!strcmp(op,"read") && v->is_string(arg)) return read_srt(s,v->string_value(arg));
    if(!strcmp(op,"sidecar") && source){
        const char *dot=strrchr(source,'.');
        if(!dot || strpbrk(dot,"/\\")) return s->F;
        char *path=NULL;
        if(SDL_asprintf(&path,"%.*s.srt",(int)(dot-source),source)<0) return s->F;
        pointer result=read_srt(s,path);
        SDL_free(path);return result;
    }
    char *data=encode_srt(s,arg);
    if(!data) return s->F;
    pointer result=s->F;
    if(!strcmp(op,"save") && source) result=save_srt(s,source,data);
    if(!strcmp(op,"preview") && preview_srt(data)) result=s->T;
    SDL_free(data);return result;
}
