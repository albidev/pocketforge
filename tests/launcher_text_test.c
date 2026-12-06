/* Unit tests for the launcher's static UTF-8 decoder (Q03 review). The decoder
 * only sees catalog strings that passed validation at open, so these inputs are
 * reachable only if the file changes after open; it must still fail visibly. */
#include <stdio.h>
#include "../sdk/src/launcher.c"

static int failures;
static void expect(const char *name,const char *in,const uint32_t *cps,size_t n){
    const char *p=in; size_t i=0;
    while(*p&&i<n){uint32_t cp=next_cp(&p); if(cp!=cps[i]){fprintf(stderr,"FAIL %s[%zu]: U+%04lX != U+%04lX\n",name,i,(unsigned long)cp,(unsigned long)cps[i]);failures++;} i++;}
    if(*p||i!=n){fprintf(stderr,"FAIL %s: decoded %zu of %zu code points\n",name,i,n);failures++;}
}
int main(void){
    const uint32_t ok[]={'A',0xe9,0x661f,0x1f600};
    expect("valid","A\xc3\xa9\xe6\x98\x9f\xf0\x9f\x98\x80",ok,4);
    const uint32_t overlong3[]={0xfffd,0xfffd,0xfffd};      /* E0 80 A0 = overlong U+0020 */
    expect("overlong3","\xe0\x80\xa0",overlong3,3);
    const uint32_t overlong4[]={0xfffd,0xfffd,0xfffd,0xfffd};/* F0 80 80 A0 */
    expect("overlong4","\xf0\x80\x80\xa0",overlong4,4);
    const uint32_t surrogate[]={0xfffd,0xfffd,0xfffd};      /* ED A0 80 = U+D800 */
    expect("surrogate","\xed\xa0\x80",surrogate,3);
    const uint32_t big[]={0xfffd,0xfffd,0xfffd,0xfffd};     /* F4 90 80 80 = U+110000 */
    expect("too_large","\xf4\x90\x80\x80",big,4);
    const uint32_t c0[]={0xfffd,0xfffd};                    /* C0 A0 */
    expect("c0_lead","\xc0\xa0",c0,2);
    const uint32_t trunc[]={'A',0xfffd};                    /* truncated before NUL */
    expect("truncated","A\xe6",trunc,2);
    const uint32_t lone[]={0xfffd,'B'};
    expect("lone_continuation","\x80""B",lone,2);
    /* U+FFFD and every non-font code point draw the visible fallback, never nothing. */
    if(glyph_for(0xfffd)!=fallback||glyph_for(0x20)!=NULL||glyph_for('?')==fallback){fprintf(stderr,"FAIL glyph mapping\n");failures++;}
    printf("launcher-text-test: %d failure(s)\n",failures);
    return failures?1:0;
}
