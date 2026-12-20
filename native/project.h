// SPDX-License-Identifier: GPL-3.0-only
// Local project files. Scheme owns the format and layout. The host handles
// UTF-8 paths, exclusive asset copies, atomic metadata replacement and dialogs.
#include <ctype.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <commdlg.h>
#include <shellapi.h>
static wchar_t *wide_path(const char *s){
    return (wchar_t*)SDL_iconv_string("UTF-16LE","UTF-8",s,strlen(s)+1);
}
static char *utf8_path(const wchar_t *s){
    return SDL_iconv_string("UTF-8","UTF-16LE",(const char*)s,(wcslen(s)+1)*sizeof(*s));
}
#endif
static char *startup_file;
static void startup_path(int argc,char **argv){
    if(testing || argc!=2) return;
#ifdef _WIN32
    int count=0;
    wchar_t **args=CommandLineToArgvW(GetCommandLineW(),&count),full[32768];
    if(args && count==2){
        DWORD len=GetFullPathNameW(args[1],32768,full,NULL);
        if(len && len<32768) startup_file=utf8_path(full);
    }
    if(args) LocalFree(args);
#else
    startup_file=realpath(argv[1],NULL);
#endif
}
static pointer choose_file(scheme *s,int save,int subs){
    if(testing) return s->F;
#ifdef _WIN32
    wchar_t name[32768]={0};
    OPENFILENAMEW dialog={0};
    dialog.lStructSize=sizeof(dialog);
    dialog.lpstrFilter=subs?L"Subtitle files\0*.srt;*.ass;*.ssa;*.vtt;*.sub;*.idx;*.sup\0\0":
                              L"quickplayer projects (*.qp.scm)\0*.qp.scm\0\0";
    dialog.lpstrFile=name;dialog.nMaxFile=32768;
    dialog.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|
        (save?0:OFN_FILEMUSTEXIST);
    if(!(save?GetSaveFileNameW(&dialog):GetOpenFileNameW(&dialog))) return s->F;
    char *chosen=utf8_path(name);
#else
    FILE *picker=popen(subs?"zenity --file-selection --file-filter='*.srt *.ass *.ssa *.vtt *.sub *.idx *.sup'":
                             save?"zenity --file-selection --save --confirm-overwrite --filename=Project.qp.scm":
                             "zenity --file-selection --file-filter='*.qp.scm'","r");
    if(!picker) return s->F;
    char line[4096]={0};
    char *result=fgets(line,sizeof(line),picker);
    int status=pclose(picker);
    if(status!=0 || !result) return s->F;
    line[strcspn(line,"\r\n")]=0;
    char *chosen=SDL_strdup(line);
#endif
    if(!chosen) return s->F;
    pointer value=mk_string(s,chosen);
    SDL_free(chosen);return value;
}
static FILE *project_create(const char *path){
#ifdef _WIN32
    wchar_t *name=wide_path(path);
    if(!name) return NULL;
    FILE *fp=_wfopen(name,L"wbx");
    int err=errno;SDL_free(name);errno=err;
    return fp;
#else
    return fopen(path,"wbx");
#endif
}
static void discard_partial(const char *path){
#ifdef _WIN32
    wchar_t *name=wide_path(path);
    if(name) DeleteFileW(name);
    SDL_free(name);
#else
    unlink(path);
#endif
}
static int project_directory(const char *dir){
#ifdef _WIN32
    wchar_t *name=wide_path(dir);
    if(!name) return 0;
    int ok=CreateDirectoryW(name,NULL) || GetLastError()==ERROR_ALREADY_EXISTS;
    SDL_free(name);return ok;
#else
    return !mkdir(dir,0755) || errno==EEXIST;
#endif
}
static int store_metadata(const char *path,const char *text){
    char *tmp=NULL;
    if(SDL_asprintf(&tmp,"%s.tmp-%u",path,SDL_GetTicks())<0) return 0;
    FILE *fp=project_create(tmp);
    if(!fp){SDL_free(tmp);return 0;}
    int ok=fputs(text,fp)>=0;
    if(fclose(fp)) ok=0;
#ifdef _WIN32
    wchar_t *a=wide_path(tmp),*b=wide_path(path);
    ok=ok && a && b && MoveFileExW(a,b,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
    SDL_free(a);SDL_free(b);
#else
    ok=ok && !rename(tmp,path);
#endif
    if(!ok) discard_partial(tmp);
    SDL_free(tmp);return ok;
}
static int copy_video(FILE *out,const char *path){
    SDL_RWops *in=SDL_RWFromFile(path,"rb");
    if(!in) return 0;
    Sint64 size=SDL_RWsize(in),copied=0;
    char *buf=SDL_malloc(1024*1024);
    int last=-1;
    while(buf && copied<size){
        size_t n=SDL_RWread(in,buf,1,1024*1024);
        if(!n || fwrite(buf,1,n,out)!=n) break;
        copied+=n;
        int pct=(int)(100.0*copied/size);
        if(pct!=last){
            char title[96];SDL_snprintf(title,sizeof(title),"quickplayer  |  Copying video  %d%%",pct);
            SDL_SetWindowTitle(window,title);SDL_PumpEvents();last=pct;
        }
    }
    SDL_free(buf);SDL_RWclose(in);
    if(player) update_title();
    return size>0 && copied==size;
}
static pointer store_asset(scheme *s,const char *dir,const char *video_path,const char *captions){
    if(!project_directory(dir)) return s->F;
    const char *ext=video_path?strrchr(video_path,'.'):".srt";
    if(!ext || strlen(ext)>12 || !ext[1] ||
       strspn(ext+1,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789")!=strlen(ext+1))
        ext=".media";
    for(int i=1;i<100000;i++){
        char name[64],*path=NULL;
        SDL_snprintf(name,sizeof(name),"%s-%d%s",video_path?"video":"captions",i,ext);
        if(SDL_asprintf(&path,"%s/%s",dir,name)<0) break;
        FILE *fp=project_create(path);
        if(!fp){
            int err=errno;SDL_free(path);
            if(err!=EEXIST) break;
            continue;
        }
        int ok=video_path?copy_video(fp,video_path):fputs(captions,fp)>=0;
        if(fclose(fp)) ok=0;
        if(!ok) discard_partial(path);
        SDL_free(path);return ok?mk_string(s,name):s->F;
    }
    return s->F;
}
// Restrict the input to the data subset emitted by the project writer.
static int metadata_text(const char *p,size_t len){
    if(len>1048576 || strlen(p)!=len || strncmp(p,"(quickplayer-project-v1 ",24)) return 0;
    int depth=0,quoted=0,token=0;
    for(;*p;p++){
        if(*p=='"'){quoted=!quoted;token=0;continue;}
        if(quoted){
            if(!isalnum((unsigned char)*p) && *p!='-' && *p!='.') return 0;
        }else if(*p=='('){if(++depth>128) return 0;token=0;continue;}
        else if(*p==')'){if(--depth<0) return 0;token=0;continue;}
        else if(isspace((unsigned char)*p)){token=0;continue;}
        else if(*p=='#'){if(p[1]!='(' && p[1]!='t' && p[1]!='f') return 0;}
        else if(!isalnum((unsigned char)*p) && *p!='-') return 0;
        if(++token>96) return 0;
    }
    return !quoted && !depth;
}
// Store paths only, oldest first. Never evaluate preference data.
static pointer recent_paths(scheme *s,pointer args){
    struct scheme_interface *v=s->vptr;
    int save=v->is_pair(args);
    pointer paths=save?v->pair_car(args):s->NIL;
    if(testing) return paths;
    char *dir=SDL_GetPrefPath("Quickplayer","Quickplayer"),*name=NULL;
    if(!dir) return s->NIL;
    int len=SDL_asprintf(&name,"%srecent-projects.txt",dir);
    SDL_free(dir);
    if(len<0) return s->NIL;
    SDL_RWops *fp=SDL_RWFromFile(name,save?"wb":"rb");
    SDL_free(name);
    if(!fp) return s->NIL;
    if(save){
        for(int i=0;i<6 && v->is_pair(paths);i++,paths=v->pair_cdr(paths)){
            pointer p=v->pair_car(paths);
            if(!v->is_string(p)) break;
            const char *path=v->string_value(p);
            if(strpbrk(path,"\r\n")) continue;
            SDL_RWwrite(fp,path,1,strlen(path));
            SDL_RWwrite(fp,"\n",1,1);
        }
    }else{
        Sint64 size=SDL_RWsize(fp);
        if(size>0 && size<=6*32001){
            char *buf=SDL_LoadFile_RW(fp,NULL,0);
            if(buf){
                char *start=buf,*end;
                for(int i=0;i<6 && (end=strchr(start,'\n'));i++,start=end+1){
                    *end=0;
                    if(end-start>7 && end-start<=32000 && !SDL_strcasecmp(end-7,".qp.scm"))
                        paths=_cons(s,mk_string(s,start),paths,0);
                }
                SDL_free(buf);
            }
        }
    }
    SDL_RWclose(fp);
    return paths;
}
static pointer project_io(scheme *s,pointer args){
    struct scheme_interface *v=s->vptr;
    if(!v->is_pair(args)||!v->is_string(v->pair_car(args))) return s->F;
    const char *op=v->string_value(v->pair_car(args));
    if(!strcmp(op,"recents")) return recent_paths(s,v->pair_cdr(args));
    if(!strcmp(op,"startup")) return startup_file?mk_string(s,startup_file):s->F;
    if(!strcmp(op,"confirm")){
        const SDL_MessageBoxButtonData buttons[]={
            {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT,1,"Save"},
            {0,2,"Discard edits"},
            {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Cancel"}};
        SDL_MessageBoxData box={SDL_MESSAGEBOX_WARNING,window,"quickplayer",
            "Save changes to this project?",3,buttons,NULL};
        int choice=0;
        if(!testing && SDL_ShowMessageBox(&box,&choice)<0) choice=0;
        return mk_integer(s,testing?1:choice);
    }
    if(!strcmp(op,"choose-save") || !strcmp(op,"choose-open"))
        return choose_file(s,!strcmp(op,"choose-save"),0);
    if(!strcmp(op,"choose-subtitle")) return choose_file(s,0,1);
    args=v->pair_cdr(args);
    if(!v->is_pair(args)||!v->is_string(v->pair_car(args))) return s->F;
    const char *path=v->string_value(v->pair_car(args));
    if(!strcmp(op,"error")){
        if(testing) fprintf(stderr,"%s\n",path);
        else SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR,"quickplayer",path,window);
        return s->F;
    }
    size_t n=strlen(path);
    if(n<=7 || n>32000 || SDL_strcasecmp(path+n-7,".qp.scm")) return s->F;
    if(!strcmp(op,"replace")){
        SDL_RWops *fp=SDL_RWFromFile(path,"rb");
        if(!fp) return s->T;
        SDL_RWclose(fp);
        const SDL_MessageBoxButtonData buttons[]={{0,1,"Replace"},{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT,0,"Cancel"}};
        SDL_MessageBoxData box={SDL_MESSAGEBOX_WARNING,window,"Replace existing project?",path,2,buttons,NULL};
        int choice=0;
        return !testing && !SDL_ShowMessageBox(&box,&choice) && choice==1?s->T:s->F;
    }
    args=v->pair_cdr(args);
    pointer arg=v->is_pair(args)?v->pair_car(args):s->F;
    const char *str=v->is_string(arg)?v->string_value(arg):NULL;
    char *dir=NULL;
    if(SDL_asprintf(&dir,"%.*s.files",(int)n-7,path)<0) return s->F;
    pointer result=s->F;
    if(!strcmp(op,"write") && str && metadata_text(str,strlen(str))){
        if(project_directory(dir) && store_metadata(path,str)) result=s->T;
    }else if(!strcmp(op,"read")){
        SDL_RWops *fp=SDL_RWFromFile(path,"rb");
        if(fp){
            Sint64 size=SDL_RWsize(fp);
            if(size>0 && size<=1048576){
                size_t len=0;
                char *raw=SDL_LoadFile_RW(fp,&len,1);
                if(raw && metadata_text(raw,len)) result=mk_string(s,raw);
                SDL_free(raw);
            }else SDL_RWclose(fp);
        }
    }else if(!strcmp(op,"asset") && str && *str && strlen(str)<64 && !strstr(str,"..") &&
             (!strncmp(str,"video-",6)||!strncmp(str,"captions-",9)) && !strpbrk(str,"/\\:")){
        char *full=NULL;
        if(SDL_asprintf(&full,"%s/%s",dir,str)>=0){
            SDL_RWops *fp=SDL_RWFromFile(full,"rb");
            if(fp){SDL_RWclose(fp);result=mk_string(s,full);}
            SDL_free(full);
        }
    }else if(!strcmp(op,"video") && str) result=store_asset(s,dir,str,NULL);
    else if(!strcmp(op,"captions")){
        char *data=encode_srt(s,arg);
        if(data){result=store_asset(s,dir,NULL,data);SDL_free(data);}
    }
    SDL_free(dir);return result;
}
