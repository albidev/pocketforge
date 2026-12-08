#include "pf_widgets.h"
#include "pf_text.h"
#include <stdint.h>
#include <stdio.h>

static const char *const action_names[PF_ACTION_COUNT]={
    "up","down","left","right","accept","back","search","page-prev","page-next"
};
const char *pf_action_name(pf_action action){
    return (unsigned)action<PF_ACTION_COUNT?action_names[action]:"unknown";
}
uint32_t pf_mode_accent(unsigned mode){
    static const uint32_t accents[PF_MODE_COUNT]={PF_COLOR_GAMING,PF_COLOR_APPLICATIONS,
                                                   PF_COLOR_DEVELOPER,PF_COLOR_CONNECTED};
    return mode<PF_MODE_COUNT?accents[mode]:PF_COLOR_GAMING;
}

void pf_round_rect(pf_surface *s,int x,int y,int w,int h,int radius,uint32_t rgb){
    if(!s||w<=0||h<=0||s->height<=0)return;
    if(radius<0)radius=0;
    if(radius>w/2)radius=w/2;
    if(radius>h/2)radius=h/2;
    /* Only rows on the surface; 64-bit so that extreme positions stay defined. */
    int64_t first=y<0?-(int64_t)y:0, last=(int64_t)s->height-y;
    if(last>h)last=h;
    for(int64_t row=first;row<last;row++){
        int64_t dy=row<radius?radius-1-row:row>=h-radius?row-(h-radius):0, inset=0;
        while(inset<radius && (radius-inset)*(radius-inset)+dy*dy>(int64_t)radius*radius) inset++;
        int64_t x0=(int64_t)x+inset, x1=(int64_t)x+w-inset;
        if(x0<0)x0=0;
        if(x1>s->width)x1=s->width;
        if(x0<x1)pf_rect(s,(int)x0,(int)(y+row),(int)(x1-x0),1,rgb);
    }
}
void pf_header(pf_surface *s,const char *status){
    pf_round_rect(s,PF_MARGIN,PF_HEADER_Y,36,36,8,PF_COLOR_GAMING);
    pf_text_draw(s,34,27,"F",3,PF_COLOR_BG);
    pf_text_draw(s,72,PF_HEADER_Y,"POCKETFORGE",3,PF_COLOR_TEXT);
    pf_text_draw(s,72,47,"PLAY BUILD HACK",2,PF_COLOR_GAMING);
    pf_round_rect(s,520,24,96,26,12,PF_COLOR_ICON);
    if(status)pf_text_draw_fit(s,530,31,status,2,PF_COLOR_MUTED,7);
}
void pf_footer(pf_surface *s,const char *a_label,int a_enabled,uint32_t accent,const char *reason){
    pf_footer_actions(s,a_label,a_enabled,accent,"BACK",reason);
}
void pf_footer_actions(pf_surface *s,const char *a_label,int a_enabled,uint32_t accent,
                       const char *b_label,const char *reason){
    int bx=56+(int)pf_text_cells(a_label)*PF_TEXT_ADVANCE*2+17;
    pf_rect(s,PF_MARGIN,PF_FOOTER_RULE_Y,PF_CONTENT_W,1,PF_COLOR_BORDER);
    pf_round_rect(s,PF_MARGIN,PF_FOOTER_Y,24,24,12,a_enabled?accent:PF_COLOR_BORDER);
    pf_text_draw(s,31,446,"A",2,a_enabled?PF_COLOR_BG:PF_COLOR_MUTED);
    pf_text_draw(s,56,446,a_label,2,PF_COLOR_MUTED);
    pf_round_rect(s,bx,PF_FOOTER_Y,24,24,12,PF_COLOR_BORDER);
    pf_text_draw(s,bx+7,446,"B",2,PF_COLOR_TEXT);
    pf_text_draw(s,bx+32,446,b_label,2,PF_COLOR_MUTED);
    if(reason)pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN,450,reason,1,PF_COLOR_MUTED);
}

int pf_list_row_y(unsigned slot){
    return PF_LIST_Y+(int)(slot%PF_LIST_PAGE_ROWS)*PF_LIST_PITCH;
}
int pf_list_row(pf_surface *s,unsigned slot,int focused){
    int y=pf_list_row_y(slot);
    pf_round_rect(s,PF_MARGIN,y,PF_CONTENT_W,PF_LIST_ROW_H,5,focused?PF_COLOR_FOCUS:PF_COLOR_SURFACE);
    return y;
}
void pf_list_hint(pf_surface *s,uint32_t index,uint32_t count,const char *empty_label){
    pf_list_hint_text(s, index, count, empty_label, "L1 R1 PAGE  Y SEARCH  B BACK");
}
void pf_list_hint_text(pf_surface *s, uint32_t index, uint32_t count, const char *empty_label,
                       const char *hint){
    char page[48];
    pf_text_draw(s,PF_MARGIN,PF_LIST_HINT_Y,
                 hint,1,PF_COLOR_MUTED);
    if(!count){
        if(empty_label){
            pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN,PF_LIST_HINT_Y,empty_label,1,
                               PF_COLOR_MUTED);
        }
        return;
    }
    snprintf(page,sizeof page,"PAGE %lu OF %lu",(unsigned long)(index/PF_LIST_PAGE_ROWS+1),
             (unsigned long)(count/PF_LIST_PAGE_ROWS+(count%PF_LIST_PAGE_ROWS!=0)));
    pf_text_draw_right(s,PF_SCREEN_W-PF_MARGIN,PF_LIST_HINT_Y,page,1,PF_COLOR_MUTED);
}
void pf_list_page_indicator(pf_surface *s,uint32_t index,uint32_t count){
    pf_list_indicator_accent(s, index, count, PF_COLOR_GAMING);
}
void pf_list_indicator_accent(pf_surface *s, uint32_t index, uint32_t count, uint32_t accent){
    if(!count){
        return;
    }
    uint32_t pages=count/PF_LIST_PAGE_ROWS+(count%PF_LIST_PAGE_ROWS!=0);
    if(pages<2){
        return;
    }
    const int top=PF_LIST_Y;
    const int height=PF_LIST_PITCH*PF_LIST_PAGE_ROWS-PF_LIST_PITCH+PF_LIST_ROW_H;
    int thumb=height/(int)pages;
    if(thumb<12){
        thumb=12;
    }
    int travel=height-thumb;
    uint32_t page=index/PF_LIST_PAGE_ROWS;
    int y=top+(int)((uint64_t)travel*page/(pages-1));
    pf_round_rect(s,608,top,4,height,2,PF_COLOR_BORDER);
    pf_round_rect(s,606,y,8,thumb,4,accent);
}
uint32_t pf_list_page_start(uint32_t index){
    return index/PF_LIST_PAGE_ROWS*PF_LIST_PAGE_ROWS;
}
int pf_list_move(uint32_t *index,uint32_t count,pf_action action){
    if(!index||!count)return 0;
    if(*index>=count)*index=count-1;
    switch(action){
    case PF_UP: if(*index)(*index)--; return 1;
    case PF_DOWN: if(*index<count-1)(*index)++; return 1;
    case PF_LEFT: *index=*index>=PF_LIST_PAGE_ROWS?*index-PF_LIST_PAGE_ROWS:0; return 1;
    case PF_RIGHT: *index=count-1-*index>PF_LIST_PAGE_ROWS?*index+PF_LIST_PAGE_ROWS:count-1; return 1;
    default: return 0;
    }
}

uint32_t pf_list_page_move(uint32_t index,uint32_t count,int direction){
    if(!count){
        return 0;
    }
    uint32_t start=pf_list_page_start(index);
    uint32_t slot=index-start;
    uint32_t pages=count/PF_LIST_PAGE_ROWS+(count%PF_LIST_PAGE_ROWS!=0);
    uint32_t page=start/PF_LIST_PAGE_ROWS;
    if(direction<0&&page){
        page--;
    }else if(direction>0&&page+1<pages){
        page++;
    }
    uint32_t result=page*PF_LIST_PAGE_ROWS+slot;
    return result<count?result:count-1;
}
