/* Compile the same logic with a synthetic root, never the host PID 1 root. */
#define R6_TEST
#include "observe.c"
#include "core.c"
#include <assert.h>

static void vector(unsigned len, const char *sha)
{
    digest d;
    unsigned char a[37];
    memset(a,'a',sizeof a);
    begin_digest(&d);
    while (len) {
        unsigned n=len<sizeof a?len:sizeof a;
        feed(&d,a,n);
        len-=n;
    }
    assert(matches(&d,sha));
}

static unsigned frames;
static bool rgb(unsigned command,void *arg)
{
    assert(command==10 && *(enum retro_pixel_format *)arg==RETRO_PIXEL_FORMAT_RGB565);
    return true;
}
static void refresh(const void *p,unsigned w,unsigned h,size_t pitch)
{
    assert(w==640 && h==480 && pitch==1280);
    assert(*(const uint16_t *)p==(frames<2 ? 0x10a2 : 0x0842));
    ++frames;
}

int main(void)
{
    vector(0,"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    vector(55,"9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318");
    vector(56,"b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a");
    vector(64,"ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb");
    vector(LIMIT,"b44ffb72fcc259676bd80495fef1b44b808ca8f1ffe1b1706a4d7911b0e31f11");
    assert(parse_id("pos:\t0\nmnt_id:\t1024\nino:\t7\n")==1024);
    assert(!parse_id("mnt_id:\t4\nmnt_id:\t4\n"));
    assert(!parse_id("mnt_id:\t4294967296\n"));
    assert(!parse_id("mnt_id:\t3x\n") && !parse_id("mnt_id:\t3"));
    assert(relation(5,0)==UNKNOWN && relation(0,0)==UNKNOWN);
    assert(relation(5,5)==ROOT && relation(5,6)==OTHER);
    puts("[PASS] SHA-256 vectors and mount ID parsing");
    static const char expected[3][65]={
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
        "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",""
    };
    snapshot s;
    collect(&s,expected);
    printf("fixture root %s / inittab %s result %d mount %d\n",
           s.root_fs,s.files[0].fs,s.files[0].result,s.files[0].mount);
    fflush(stdout);
    assert(s.files[0].result==MATCH && s.files[1].result==DIFFERENT);
    assert(s.files[2].result==MISSING && s.files[2].mount==UNKNOWN);
    assert(s.files[0].mount==ROOT && s.files[1].mount==ROOT);
    assert(strcmp(s.root_fs,"UNKNOWN") && !strcmp(s.files[0].fs,s.root_fs));
    const char *dirs[]={"special","links","absent"};
    for (unsigned i=0;i<3;i++) {
        assert(!chdir(dirs[i]));
        collect(&s,expected);
        for (int j=0;j<3;j++) assert(s.files[j].result==UNREADABLE);
        assert(!chdir(".."));
    }
    puts("[PASS] fixed paths, missing file, unavailable root, links, FIFO and oversize");
    struct retro_game_info game={.path="ignored.nes"};
    retro_init();
    assert(!retro_load_game(&game));
    retro_set_video_refresh(refresh);
    retro_set_environment(rgb);
    assert(!retro_load_game(NULL) && !snapshots);
    for (int i=0;i<32;i++) {
        if (i) retro_set_environment(NULL);
        assert(retro_load_game(&game));
        retro_run(); retro_reset(); retro_run();
        if (i%2) retro_deinit();
        retro_unload_game(); retro_deinit(); retro_run();
        retro_init();
    }
    assert(frames==64 && snapshots==32);
    puts("[PASS] single snapshot per load / 32 cycles / two pixel formats / both exit orders");
    snapshot example={"RAMFS",{{MATCH,ROOT,"RAMFS"},{DIFFERENT,OTHER,"TMPFS"},
                                {UNREADABLE,UNKNOWN,"UNKNOWN"}}};
    format=RETRO_PIXEL_FORMAT_RGB565;
    draw(&example);
    FILE *f=fopen("preview.rgb565","wb");
    assert(f && fwrite(frame,1,sizeof frame,f)==sizeof frame && !fclose(f));
    return 0;
}
