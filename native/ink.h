// SPDX-License-Identifier: GPL-3.0-only
// Window-resolution drawing primitives. The logical coordinates are for layout only.
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"
#include <math.h>
static stbtt_fontinfo face;
static unsigned char *font_file;
static SDL_Texture *layer;
static Uint32 *dots;
static int iw,ih,ipitch,low_y,high_y;
static float sx,sy,unit;

static int load_font(void){
    size_t len=0;
    font_file=SDL_LoadFile("assets/Lato-Regular.ttf",&len);
    return font_file && len>=12 && stbtt_InitFont(&face,font_file,0);
}
static int start_layer(void){
    int w,h;
    if(SDL_GetRendererOutputSize(renderer,&w,&h)||w<1||h<1) return 0;
    if(!layer || iw!=w || ih!=h){
        if(layer) SDL_DestroyTexture(layer);
        iw=w;ih=h;
        layer=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STREAMING,w,h);
        if(!layer) return 0;
        SDL_SetTextureBlendMode(layer,SDL_BLENDMODE_BLEND);
    }
    sx=(float)iw/width;sy=(float)ih/height;unit=fminf(sx,sy);
    low_y=ih;high_y=0;
    return 1;
}
static int prepare(void){
    if(dots) return 1;
    if(!start_layer()) return 0;
    void *buf;
    if(SDL_LockTexture(layer,NULL,&buf,&ipitch)) return 0;
    dots=buf;ipitch/=4;
    return 1;
}
// Initialize touched rows only, so transport redraws scale with bar height.
static void rows(int a,int b){
    a=SDL_clamp(a,0,ih);b=SDL_clamp(b,0,ih);
    if(a>=b) return;
    if(low_y>=high_y) low_y=high_y=a;
    if(a<low_y){ memset(dots+a*ipitch,0,(size_t)(low_y-a)*ipitch*4);low_y=a; }
    if(b>high_y){ memset(dots+high_y*ipitch,0,(size_t)(b-high_y)*ipitch*4);high_y=b; }
}
static void dot(int x,int y,Uint32 rgb,int a){
    if(a<=0||x<0||x>=iw||y<0||y>=ih) return;
    Uint32 *d=dots+y*ipitch+x;
    if(a>=255||!*d){ *d=((Uint32)SDL_min(255,a)<<24)|rgb;return; }
    int back=(*d>>24)*(255-a)/255,alpha=a+back;
    Uint32 result=(Uint32)alpha<<24;
    for(int shift=0;shift<=16;shift+=8)
        result|=(Uint32)((((rgb>>shift)&255)*a+((*d>>shift)&255)*back)/alpha)<<shift;
    *d=result;
}
static void stroke(float x,float y,float u,float v,float radius,Uint32 color){
    // Align straight rules to pixel boundaries. Leave round markers and
    // diagonals at their original coordinates.
    if(radius>0 && ((x==u)!=(y==v))){
        radius=.5f*fmaxf(1.f,roundf(2*radius));
        if(x==u) x=u=roundf(x-radius)+radius;
        else y=v=roundf(y-radius)+radius;
    }
    float dx=u-x,dy=v-y,len=dx*dx+dy*dy;
    int l=floorf(fminf(x,u)-radius-1),r=ceilf(fmaxf(x,u)+radius+1);
    int t=floorf(fminf(y,v)-radius-1),b=ceilf(fmaxf(y,v)+radius+1);
    rows(t,b);
    for(int j=t;j<b;j++) for(int i=l;i<r;i++){
        float a=i+.5f-x,c=j+.5f-y;
        float z=len?SDL_clamp((a*dx+c*dy)/len,0.f,1.f):0;
        a-=z*dx;c-=z*dy;
        dot(i,j,color,(int)(255*(radius+.5f-sqrtf(a*a+c*c))));
    }
}
// Increase edge contrast on small unhinted masks while retaining antialiasing.
// Apply once when caching, never to the video or the composited scene.
static void sharpen_mask(unsigned char *bits,int count){
    for(int i=0;i<count;i++){
        int a=bits[i];
        bits[i]=(unsigned char)SDL_clamp(a+(a-112)*a*(255-a)/49152,0,255);
    }
}
// Bounded cache for proportional text. Include the exact raster scale so
// resizing never stretches a glyph or changes its advance.
typedef struct {
    unsigned char *bits;
    float scale,advance;
    int ch,w,h,x,y;
} LabelGlyph;
static LabelGlyph labels[1024];
static LabelGlyph *label_glyph(int ch,float scale){
    unsigned key=((unsigned)(scale*1048576)*2654435761u)>>10;
    LabelGlyph *g=&labels[(key+ch)&1023];
    if(g->scale!=scale || g->ch!=ch){
        if(g->bits) stbtt_FreeBitmap(g->bits,NULL);
        int advance;
        stbtt_GetCodepointHMetrics(&face,ch,&advance,NULL);
        g->ch=ch;g->scale=scale;g->advance=advance*scale;
        g->bits=stbtt_GetCodepointBitmap(&face,scale,scale,ch,&g->w,&g->h,&g->x,&g->y);
        if(g->bits && g->h<=24) sharpen_mask(g->bits,g->w*g->h);
    }
    return g;
}
static void label(const char *str,float x,float y,float size,Uint32 color,int center){
    float sc=stbtt_ScaleForMappingEmToPixels(&face,size);
    if(center) for(const char *p=str;*p;p++) x-=label_glyph(*p,sc)->advance*.5f;
    int base=(int)roundf(y+size*.35f);
    for(const char *p=str;*p;p++){
        LabelGlyph *g=label_glyph(*p,sc);
        if(g->bits){
            int left=(int)roundf(x)+g->x;
            rows(base+g->y,base+g->y+g->h);
            for(int j=0;j<g->h;j++) for(int i=0;i<g->w;i++)
                dot(left+i,base+g->y+j,color,g->bits[j*g->w+i]);
        }
        x+=g->advance;
    }
}
// Cache a row of printable ASCII glyphs at the active pixel size.
typedef struct { unsigned char *bits; int w,h,y; } ConsoleGlyph;
static ConsoleGlyph glyphs[128];
static int code_size;
static void release_glyphs(void){
    for(int i=0;i<128;i++) if(glyphs[i].bits) stbtt_FreeBitmap(glyphs[i].bits,NULL);
    memset(glyphs,0,sizeof(glyphs));
}
static void code_line(const char *text,float x,float y,Uint32 color){
    int size=SDL_clamp((int)roundf(unit*4.65f),1,96);
    if(size!=code_size){release_glyphs();code_size=size;}
    float scale=stbtt_ScaleForMappingEmToPixels(&face,size);
    int base=(int)roundf(y+size*.34f);
    for(const unsigned char *p=(const unsigned char*)text;*p&&x<iw;p++,x+=3*sx){
        if(*p==' ') continue;
        int ch=*p>=32&&*p<127?*p:'?';
        ConsoleGlyph *g=&glyphs[ch];
        int offset;
        if(!g->bits){
            g->bits=stbtt_GetCodepointBitmap(&face,scale,scale,ch,&g->w,&g->h,&offset,&g->y);
            if(g->bits && g->h<=24) sharpen_mask(g->bits,g->w*g->h);
        }
        if(!g->bits) continue;
        int left=(int)roundf(x+(3*sx-g->w)/2);
        rows(base+g->y,base+g->y+g->h);
        for(int j=0;j<g->h;j++) for(int i=0;i<g->w;i++)
            dot(left+i,base+g->y+j,color,g->bits[j*g->w+i]);
    }
}
static void cue_text(const char *str,float x,float y,int cap,Uint32 color){
    // Fixed-width cells keep the caret aligned with UTF-8 characters.

    Uint32 *chars=(Uint32*)SDL_iconv_string("UCS-4-INTERNAL","UTF-8",str,strlen(str)+1);
    if(!chars) return;
    float scale=stbtt_ScaleForMappingEmToPixels(&face,unit*4.5f);
    int base=(int)roundf(y+unit*1.5f);
    for(int k=0;chars[k] && k<cap;k++){
        LabelGlyph *g=label_glyph(chars[k]=='\n'?'|':chars[k],scale);
        int left=(int)roundf(x+k*3*sx+(3*sx-g->w)/2);
        rows(base+g->y,base+g->y+g->h);
        if(g->bits) for(int j=0;j<g->h;j++) for(int i=0;i<g->w;i++)
            dot(left+i,base+g->y+j,color,g->bits[j*g->w+i]);
    }
    SDL_free(chars);
}
// Batch glyphs and rectangles in one pass. Use the same floor mapping as
// clip-x, including its inclusive rightmost timeline sample.
static int cue_strip(struct scheme_interface *v,pointer data,float *n,Uint32 color){
    if(!v->is_vector(data)||v->vector_length(data)!=5) return 0;
    pointer cues=v->vector_elem(data,0),start=v->vector_elem(data,1),
            span=v->vector_elem(data,2),selected=v->vector_elem(data,3);
    if(!v->is_vector(cues)||!v->is_integer(start)||!v->is_integer(span)||
       !v->is_integer(selected)||v->ivalue(span)<=0) return 0;
    double origin=v->ivalue(start),duration=v->ivalue(span);
    int width=(int)(n[3]-n[1])-1,top=(int)(n[2]*sy),bottom=(int)(n[4]*sy);
    if(width<=0 || top<0 || bottom>ih || top>=bottom) return 1;
    rows(top,bottom);
    int count=v->vector_length(cues);
    for(int i=0;i<=count;i++){
        if(i==v->ivalue(selected)) continue;
        int active=i==count;
        pointer row=active?v->vector_elem(data,4):v->vector_elem(cues,i);
        if(!v->is_vector(row)||v->vector_length(row)!=3) return 0;
        pointer a=v->vector_elem(row,0),b=v->vector_elem(row,1),text=v->vector_elem(row,2);
        if(!v->is_integer(a)||!v->is_integer(b)||!v->is_string(text)) return 0;
        double in=v->ivalue(a)-origin,out=v->ivalue(b)-origin;
        if(in>=duration || out<=0 || in>=out) continue;
        int l=n[1]+floor(width*fmax(0,in)/duration);
        int r=n[1]+floor(width*fmin(duration,out)/duration)+1;
        int left=SDL_clamp((int)(l*sx),0,iw),right=SDL_clamp((int)(r*sx),0,iw);
        Uint32 fill=active?0xff704a9d:0xff3e315e,tint=active?0xfff3dbff:0xffb9a4f1;
        int grip=r-l>=4?SDL_max(1,(int)sx):0;
        for(int y=top;y<bottom;y++){
            Uint32 *p=dots+y*ipitch;
            for(int x=left;x<right;x++)
                p[x]=(y<top+sy || (in>=0 && x<left+grip) ||
                      (out<=duration && x>=right-grip))?tint:fill;
        }
        if(r-l>=9 && n[4]-n[2]>=6)
            cue_text(v->string_value(text),(l+2)*sx,(top+bottom)*.5f,(r-l-4)/3,color);
    }
    return 1;
}
#include "icons.h"
static pointer ink(scheme *s,pointer args){
    struct scheme_interface *v=s->vptr;
    if(!v->is_pair(args)||!v->is_string(v->pair_car(args))) return s->F;
    const char *cmd=v->string_value(v->pair_car(args));
    args=v->pair_cdr(args);
    float n[10]={0};int count=0;
    while(v->is_pair(args)&&count<10&&v->is_number(v->pair_car(args))){
        double val=v->rvalue(v->pair_car(args));
        if(!isfinite(val)||fabs(val)>16777215) return s->F;
        n[count++]=(float)val;args=v->pair_cdr(args);
    }
    if(!prepare()) return s->F;
    for(int i=1;i<count;i++) if(fabsf(n[i])>16384) return s->F;
    Uint32 color=((Uint32)(int)n[0])&0xffffff;
    float x=n[1]*sx,y=n[2]*sy;
    if(!strcmp(cmd,"code") && count==3 && v->is_pair(args) && v->is_string(v->pair_car(args))){
        code_line(v->string_value(v->pair_car(args)),x,y,color);
    }else if(!strcmp(cmd,"cue") && count==5 && v->is_pair(args) && v->is_string(v->pair_car(args))){
        cue_text(v->string_value(v->pair_car(args)),x,y,(int)n[3],color);
    }else if(!strcmp(cmd,"cue-lane") && count==5 && v->is_pair(args)){
        if(!cue_strip(v,v->pair_car(args),n,color)) return s->F;
    }else if(!strcmp(cmd,"text") && count==5 && v->is_pair(args) && v->is_string(v->pair_car(args))){
        label(v->string_value(v->pair_car(args)),x,y,SDL_clamp(n[3]*unit,1,160),color,n[4]!=0);
    }else if(!strcmp(cmd,"line")&&count==8){
        stroke(x+n[3]*unit,y+n[4]*unit,x+n[5]*unit,y+n[6]*unit,n[7]*unit*.5f,color);
    }else if(!strcmp(cmd,"track")&&count==6){
        stroke(x,y,n[3]*sx,n[4]*sy,n[5]*unit*.5f,color);
    }else if(!strcmp(cmd,"icon") && count==4 && v->is_pair(args) && v->is_string(v->pair_car(args))){
        if(!draw_icon(v->string_value(v->pair_car(args)),x,y,n[3]*unit,color)){
            if(testing) failed=1;
            return s->F;
        }
    }else if(!strcmp(cmd,"corners")&&count==5){
        // Mask only the four corners, keeping the inter-pane gap clear.
        int radius=SDL_clamp((int)roundf(unit*2.5f),1,32);
        for(int side=0;side<4;side++){
            int cx=(side&1)?(int)(n[3]*sx)-radius:(int)x+radius;
            int cy=(side&2)?(int)(n[4]*sy)-radius:(int)y+radius;
            int l=(side&1)?cx:cx-radius,t=(side&2)?cy:cy-radius;
            rows(t,t+radius);
            for(int j=t;j<t+radius;j++) for(int i=l;i<l+radius;i++){
                float dx=i+.5f-cx,dy=j+.5f-cy;
                dot(i,j,color,(int)(255*(sqrtf(dx*dx+dy*dy)-radius+.5f)));
            }
        }
    }else if(!strcmp(cmd,"gradient")&&count==3){
        int t=SDL_clamp((int)y,0,ih);rows(t,ih);
        for(int j=t;j<ih;j++){
            float f=(float)(j-t)/(ih-t);
            Uint32 value=((Uint32)(220*f*f*(3-2*f))<<24)|color;
            for(int i=0;i<iw;i++) dots[j*ipitch+i]=value;
        }
    }else if(!strcmp(cmd,"fill") && count==5){
        int l=SDL_clamp((int)x,0,iw),r=SDL_clamp((int)(n[3]*sx),0,iw);
        int t=SDL_clamp((int)y,0,ih),b=SDL_clamp((int)(n[4]*sy),0,ih);
        rows(t,b);
        for(int j=t;j<b;j++) for(int i=l;i<r;i++) dots[j*ipitch+i]=0xff000000u|color;
    }else if(!strcmp(cmd,"clear")&&count==5){
        int l=SDL_clamp((int)x,0,iw),r=SDL_clamp((int)(n[3]*sx),0,iw);
        int t=SDL_max(low_y,(int)y),b=SDL_min(high_y,(int)(n[4]*sy));
        if(r>l) for(int j=t;j<b;j++) memset(dots+j*ipitch+l,0,4*(r-l));
    }else return s->F;
    return s->T;
}
static void finish_layer(int alpha){
    if(dots){
        SDL_UnlockTexture(layer);dots=NULL;
        SDL_Rect region={0,low_y,iw,high_y-low_y};
        SDL_SetTextureAlphaMod(layer,alpha);
        if(region.h>0) SDL_RenderCopy(renderer,layer,&region,&region);
    }
}
