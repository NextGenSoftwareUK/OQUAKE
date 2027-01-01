/* Standalone layout test. Compile as C99, without SDL or a running game. */
#define NULL ((void *)0)
typedef unsigned char byte;
typedef struct {int w,h,x,y,right,bottom,rows,chars,failed;float scale;} cb_context_t;
#define OQ_UI_TEXT_SCALE cbx->scale
static void Draw_Fill(cb_context_t *c,int x,int y,int w,int h,int color,float alpha)
{
    (void)color; (void)alpha;
    c->x=x; c->y=y; c->right=x+w; c->bottom=y+h;
    if(x<6 || y<6 || c->right>c->w-6 || c->bottom>c->h-6) c->failed=1;
}
static void OQ_DrawStrScale(cb_context_t *c,float x,float y,float scale,const char *s,const byte *rgba)
{
    int n=0;
    while(s[n]) {
        if(rgba && rgba[0]==100 && s[n]!=' ') ++c->chars;
        ++n;
    }
    if(x<c->x || y<c->y || x+8*n*scale>c->right || y+8*scale>c->bottom) c->failed=1;
    ++c->rows;
}
#include "Quake/oasis_cup_panel.h"
int main(void)
{
    const int sizes[][2]={{320,200},{640,480},{1920,1080},{480,160},{720,1280}};
    int i,j,k;
    for(i=0;i<5;++i) for(j=1;j<=2;++j) for(k=0;k<=95;++k) {
        cb_context_t c={0};
        char line[96];
        int n, chars=0;
        c.w=sizes[i][0]; c.h=sizes[i][1]; c.scale=(float)j;
        for(n=0;n<k;++n) {
            line[n]=(n==26 || n==53)?' ':'A';
            if(line[n]!=' ') ++chars;
        }
        line[k]=0;
        OQ_DrawCupPanel(&c,c.w,c.h,line);
        if(c.failed || c.rows<7 || c.rows>9 || c.chars!=(k?chars:9)) return 1;
    }
    return 0;
}
