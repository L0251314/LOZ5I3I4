// SPDX-License-Identifier: GPL-2.0-or-later
// Fixed-size scene and LVGL 8 draw adapter. Coordinates are native MK3 pixels.
using Color=uint32_t;
constexpr Color ink=0x080b10,panel=0x151a22,raised=0x272d36,soft=0x30333a,edge=0x333840,
  white=0xf5f7fa,muted=0xa7b0bd,dull=0x8993a3,green=0x5bdfb3,red=0xff736a,
  amber=0xffc23d,blue=0x73bcff,nearBlack=0x101115,clearColor=0xffffffff;
static Color radioColor=accents[0];
static Color mix(Color a,Color b,int amt){
  unsigned t=unsigned(amt),s=255u-t;
  return ((((a&0xff00ff)*s+(b&0xff00ff)*t)>>8)&0xff00ff)|
    ((((a&0x00ff00)*s+(b&0x00ff00)*t)>>8)&0x00ff00);
}
uint32_t accent(){return radioColor;}
uint32_t shade(){return radioColor==accents[0]?0x40291f:mix(panel,radioColor,29);}
static lv_img_dsc_t artImage(const char* bytes,int w,int h,lv_img_cf_t type){
  lv_img_dsc_t d{};d.header.cf=type;d.header.w=w;d.header.h=h;
  d.data_size=w*h*(type==LV_IMG_CF_ALPHA_8BIT?1:3);
  d.data=reinterpret_cast<const uint8_t*>(bytes);return d;
}
#include "art.inc"
#define IC(name) Icon::i_##name
struct Glyph{
  uint16_t code;uint32_t offset;
  uint8_t w,h;int8_t x,y;uint8_t advance;
};
struct FontData{
  int size;const Glyph* glyph;int n;
  const char* bytes;lv_font_t f;
};
#include "glyphs.inc"
static const Glyph* findGlyph(const FontData* f,uint32_t code){
  if(code<32||code>65535)return nullptr;
  if(code<=126)return f->glyph+code-32;
  int a=95,b=f->n;
  while(a<b){
    int j=(a+b)/2;auto& k=f->glyph[j];
    if(k.code==code)return &k;
    if(k.code<code)a=j+1;else b=j;
  }
  return nullptr;
}
static const lv_font_t* face(int pixels){
  auto* style=&typefaces[2];
  for(auto& f:typefaces)if(f.size==pixels){style=&f;break;}
  auto& f=style->f;
  if(!f.dsc){
    f.dsc=style;
    f.line_height=pixels+6;
    f.base_line=(pixels+6)/2-pixels*35/100;
    f.fallback=getFont(pixels<21?FONT(XS):pixels<30?FONT(STD):FONT(L));
    f.get_glyph_dsc=[](const lv_font_t* f,lv_font_glyph_dsc_t* d,uint32_t code,uint32_t){
      auto g=findGlyph(static_cast<const FontData*>(f->dsc),code);
      if(!g)return false;
      d->adv_w=g->advance;d->box_w=g->w;d->box_h=g->h;
      d->ofs_x=g->x;d->ofs_y=g->y;d->bpp=4;d->is_placeholder=0;return true;
    };
    f.get_glyph_bitmap=[](const lv_font_t* f,uint32_t code)->const uint8_t*{
      const auto* a=static_cast<const FontData*>(f->dsc);
      auto g=findGlyph(a,code);return g?reinterpret_cast<const uint8_t*>(a->bytes)+g->offset:nullptr;
    };
  }
  return &f;
}
static int tw(const char* s,int size){
  if(!s||!*s)return 0;
  return lv_txt_get_width(s,strlen(s),face(size),0,LV_TEXT_FLAG_NONE);
}
static int bound(int n,int a,int b){return n<a?a:n>b?b:n;}
static void trimTo(char* s,int w,int px){
  if(!*s||w<=0)return;
  int n=strlen(s);
  if(tw(s,px)<=w)return;
  int mark=tw("...",px);
  while(n>0&&tw(s,px)>w-mark){
    do{--n;}while(n>0&&(s[n]&0xc0)==0x80);
    s[n]=0;
  }
  if(n<92&&w>=mark)strcat(s,"...");
}
struct Area {
  int16_t x=0,y=0,w=0,h=0;
  Area()=default;
  Area(int a,int b,int c,int d):x(a),y(b),w(c),h(d){}
  lv_area_t rect(int dx=0,int dy=0)const{
    return {lv_coord_t(x+dx),lv_coord_t(y+dy),lv_coord_t(x+dx+w-1),lv_coord_t(y+dy+h-1)};
  }
};
enum Align:uint8_t {Left,Center,Right};
struct Op {
  enum Kind:uint8_t {Box,Pic,Label,Line};
  Area r;
  Color c;
  const lv_img_dsc_t* image;
  Kind kind;
  uint8_t size,opa,align;
  int16_t points[4];
  char value[96];
  bool same(const Op& d)const{
    return kind==d.kind&&r.x==d.r.x&&r.y==d.r.y&&r.w==d.r.w&&r.h==d.r.h&&
      c==d.c&&size==d.size&&opa==d.opa&&align==d.align&&
      (kind!=Label||!strcmp(value,d.value))&&
      (kind!=Pic||image==d.image)&&(kind!=Line||!memcmp(points,d.points,sizeof(points)));
  }
  void render(lv_draw_ctx_t* ctx,int dx,int dy)const{
    auto coords=r.rect(dx,dy);
    lv_area_t clip;
    if(!_lv_area_intersect(&clip,&coords,ctx->clip_area))return;
    switch(kind){
      case Box:{
        lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);
        d.bg_color=lv_color_hex(c);d.bg_opa=opa;d.radius=size;
        if(align){d.bg_opa=0;d.border_width=align;d.border_opa=opa;d.border_color=lv_color_hex(c);}
        lv_draw_rect(ctx,&d,&coords);break;
      }
      case Pic:{
        lv_draw_img_dsc_t d;lv_draw_img_dsc_init(&d);
        d.opa=opa;
        if(c!=clearColor){d.recolor_opa=255;d.recolor=lv_color_hex(c);}
        lv_draw_img(ctx,&d,&coords,image);break;
      }
      case Line:{
        lv_draw_line_dsc_t d;lv_draw_line_dsc_init(&d);
        d.width=size;d.opa=opa;d.color=lv_color_hex(c);d.round_start=d.round_end=1;
        lv_point_t a{lv_coord_t(points[0]+dx),lv_coord_t(points[1]+dy)};
        lv_point_t b{lv_coord_t(points[2]+dx),lv_coord_t(points[3]+dy)};
        lv_draw_line(ctx,&d,&a,&b);break;
      }
      case Label:{
        auto orig=ctx->clip_area;ctx->clip_area=&clip;
        lv_draw_label_dsc_t d;lv_draw_label_dsc_init(&d);
        d.font=face(size);d.color=lv_color_hex(c);d.opa=opa;
        d.align=align==Right?LV_TEXT_ALIGN_RIGHT:align==Center?LV_TEXT_ALIGN_CENTER:LV_TEXT_ALIGN_LEFT;
        d.flag=LV_TEXT_FLAG_EXPAND;
        lv_draw_label(ctx,&d,&coords,value,nullptr);
        ctx->clip_area=orig;break;
      }
    }
  }
};

struct Scene {
  static constexpr int maxOps=426;
  Op ops[maxOps];
  int count=0;
  bool overflow=false;
  void reset(){count=0;overflow=false;}
  void render(lv_event_t* e)const{
    auto ctx=lv_event_get_draw_ctx(e);if(!ctx)return;
    lv_area_t r;lv_obj_get_coords(lv_event_get_target(e),&r);
    for(int i=0;i<count;i++)ops[i].render(ctx,r.x1,r.y1);
  }
  void refresh(lv_obj_t* obj,const Scene* other)const{
    if(!other||count!=other->count){lv_obj_invalidate(obj);return;}
    int changed=0;
    for(int i=0;i<count;i++){
      if(ops[i].same(other->ops[i]))continue;
      if(++changed>12){lv_obj_invalidate(obj);return;}
      auto a=ops[i].r.rect(),b=other->ops[i].r.rect();
      lv_area_t dirty;_lv_area_join(&dirty,&a,&b);lv_obj_invalidate_area(obj,&dirty);
    }
  }
};
struct Painter {
  // The flight deck and classic Betaflight surfaces have independent palettes.
  // A page draw must never mutate EdgeTX's global styles or a pending toast.
  Color primary=accent();
  bool classicBf=false;
  Color brand()const{return primary==accents[0]?0xff642c:primary;}
  Color solid()const{return primary==accents[0]?0xed5319:primary;}
  Color onSolid()const{return primary==accents[0]?white:nearBlack;}
  Color shade()const{return classicBf?0x42351b:loz::shade();}
  Color surface(Color c)const{
    if(!classicBf)return c;
    switch(c){
      case ink:return 0x151515;
      case panel:return 0x232323;
      case raised:return 0x313131;
      case soft:return 0x383838;
      case edge:return 0x343434;
      case muted:return 0xbdbdbd;
      case dull:return 0x999999;
      case nearBlack:return 0x101010;
      default:return c;
    }
  }
  Scene* sc=nullptr;
  Op* add(Op::Kind k,Area rect,Color col,int s=0,int opacity=255,int align=0){
    if(rect.w<1||rect.h<1||opacity<1)return nullptr;
    if(sc->count>=Scene::maxOps){sc->overflow=true;return nullptr;}
    Op* o=&sc->ops[sc->count++];
    o->r=rect;o->kind=k;o->size=s;o->c=surface(col);o->opa=opacity;o->align=align;
    return o;
  }
  void box(int x,int y,int w,int h,Color c,int radius=0,int alpha=255){
    add(Op::Box,{x,y,w,h},c,radius,alpha);
  }
  void rim(int x,int y,int w,int h,Color c,int radius=0,int stroke=1,int alpha=255){
    add(Op::Box,{x,y,w,h},c,radius,alpha,stroke);
  }
  void line(int x1,int y1,int x2,int y2,Color c,int width=1,int alpha=255){
    int p=width+1;
    Op* op=add(Op::Line,{(x1<x2?x1:x2)-p,(y1<y2?y1:y2)-p,
      abs(x2-x1)+p*2+1,abs(y2-y1)+p*2+1},c,width,alpha);
    if(!op)return;
    op->points[0]=x1;op->points[1]=y1;op->points[2]=x2;op->points[3]=y2;
  }
  void img(int x,int y,const lv_img_dsc_t* im,Color c=clearColor,int alpha=255){
    if(!im)return;
    Op* o=add(Op::Pic,{x,y,int(im->header.w),int(im->header.h)},c,0,alpha);
    if(o)o->image=im;
  }
  void icon(Icon code,int cx,int cy,int size,Color col,int alpha=255){
    auto a=(size==18?symbols18:size==24?symbols24:symbols30)[int(code)];
    img(cx-int(a->header.w)/2,cy-int(a->header.h)/2,a,col,alpha);
  }
  void text(int x,int cy,int w,const char* s,int size,Color col=white,Align align=Left){
    if(!s||!*s||w<1)return;
    Op* o=add(Op::Label,{x,cy-(size+6)/2,w,size+6},col,size,255,align);
    if(o){
      size_t n=strlen(s);if(n>91){n=91;while(n&&(s[n]&0xc0)==0x80)n--;}
      memcpy(o->value,s,n);o->value[n]=0;
      if(n*unsigned(size+2)>unsigned(w))trimTo(o->value,w,size);
    }
  }
  void meter(int x,int y,int w,int h,int value,int maxValue,Color col,Color rail=edge){
    box(x,y,w,h,rail,h/2);
    if(value>0&&maxValue>0){
      int l=bound(int(int64_t(value)*w/maxValue),1,w);box(x,y,l,h,col,h/2);
    }
  }
  void tag(int x,int y,int w,const char* label,Color color,int h=25){
    box(x,y,w,h,mix(panel,color,29),7);
    text(x,y+h/2,w,label,15,color,Center);
  }
};
