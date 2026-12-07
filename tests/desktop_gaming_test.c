#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../apps/graphics-demo/gaming_store.h"

#define CHECK(cond) do{ if(!(cond)){ \
    fprintf(stderr,"FAIL %s:%d: %s\n",__FILE__,__LINE__,#cond); failures++; \
} }while(0)

static int failures;

int main(void){
    char root[]="build/desktop-gaming-XXXXXX";
    char *created=mkdtemp(root);
    CHECK(created!=NULL);
    if(!created){
        return 2;
    }
    pf_gaming_state *state=malloc(sizeof *state);
    pf_gaming_state *loaded=malloc(sizeof *loaded);
    CHECK(state!=NULL&&loaded!=NULL);
    if(!state||!loaded){
        free(state);
        free(loaded);
        return 2;
    }
    pf_gs_init(state);
    pf_launcher launcher={0};
    launcher.gaming=state;
    launcher.rom_root_id="main";
    launcher.gaming_dirty=1;
    const char *id="game:v1:main:0:FC/synthetic.nes";
    CHECK(pf_gs_set_favorite(state,id,1)==PF_GS_OK);
    pf_desktop_save_gaming_if_dirty(&launcher,root);
    CHECK(launcher.gaming_dirty==0);
    CHECK(launcher.gaming_save_status==PF_GS_OK);
    CHECK(pf_gs_load(loaded,root)==PF_GS_OK);
    CHECK(pf_gs_is_favorite(loaded,id));
    /* One dirty action saves exactly once: one generation, slot B not yet written. */
    CHECK(loaded->generation==1u);
    {
        char first_b[256];
        snprintf(first_b,sizeof first_b,"%s/gaming-state.b",root);
        CHECK(access(first_b,F_OK)!=0);
    }
    pf_launcher disabled={0};
    disabled.gaming_dirty=1;
    pf_desktop_save_gaming_if_dirty(&disabled,root);
    CHECK(disabled.gaming_dirty==1);
    CHECK(disabled.gaming_save_status==PF_GS_OK);

    char slot[256];
    char slot_b[256];
    snprintf(slot,sizeof slot,"%s/gaming-state.a",root);
    snprintf(slot_b,sizeof slot_b,"%s/gaming-state.b",root);
    struct stat before;
    struct stat after;
    struct stat before_b;
    struct stat after_b;
    CHECK(stat(slot,&before)==0);
    int had_b=stat(slot_b,&before_b)==0;
    CHECK(pf_gs_set_favorite(state,"game:v1:main:0:FC/clean.nes",1)==PF_GS_OK);
    launcher.gaming_dirty=0;
    pf_desktop_save_gaming_if_dirty(&launcher,root);
    CHECK(stat(slot,&after)==0);
    CHECK(after.st_ino==before.st_ino&&after.st_size==before.st_size);
    CHECK((stat(slot_b,&after_b)==0)==had_b);
    CHECK(!had_b||(after_b.st_ino==before_b.st_ino&&after_b.st_size==before_b.st_size));
    CHECK(launcher.gaming_save_status==PF_GS_OK);
    CHECK(pf_gs_set_favorite(state,"game:v1:main:0:FC/clean.nes",0)==PF_GS_OK);

    if(geteuid()==0){
        printf("desktop-gaming-test: read-only root case skipped (running as root)\n");
    }else{
        CHECK(chmod(root,0555)==0);
        launcher.gaming_dirty=1;
        pf_desktop_save_gaming_if_dirty(&launcher,root);
        CHECK(launcher.gaming_dirty==0);
        CHECK(launcher.gaming_save_status==PF_GS_READ_ONLY);
        /* A clean action must not hide the previous save failure. */
        pf_desktop_save_gaming_if_dirty(&launcher,root);
        CHECK(launcher.gaming_save_status==PF_GS_READ_ONLY);
        CHECK(chmod(root,0755)==0);
    }

    pf_gs_free(state);
    pf_gs_free(loaded);
    free(state);
    free(loaded);
    CHECK(remove(slot)==0);
    snprintf(slot,sizeof slot,"%s/gaming-state.b",root);
    if(remove(slot)!=0){
        CHECK(access(slot,F_OK)!=0);
    }
    CHECK(rmdir(root)==0);
    printf("desktop-gaming-test: %d failure(s)\n",failures);
    return failures?1:0;
}
