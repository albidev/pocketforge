/* Host and QEMU use the same synthetic proc and sysfs inputs. */
#define R12_TEST
#include "observe.c"
#include "core.c"
#include <assert.h>

static void scenario(const char *dir, const char *process, unsigned depth, const char *usb)
{
    snapshot s;
    assert(!chdir(dir));
    observe(&s);
    assert(!strcmp(s.ancestry,process) && s.depth==depth);
    if (strcmp(s.usb,usb)) fprintf(stderr,"%s: %s vs %s\n",dir,s.usb,usb);
    assert(!strcmp(s.usb,usb) && s.count==0);
    if (depth) assert(!strcmp(s.chain[0].label,"OTHER"));
    assert(!chdir(".."));
}

static void parsers(void)
{
    task t={0};
    char stat[]="15 (x ) \ny) R 1 0 1 2 -1 0 1 2 3 4 5 6 7 8 9 10 11 12 345 1";
    assert(parse_stat(stat,15,&t) && t.parent==1 && !strcmp(t.label,"OTHER"));
    assert(!strcmp(t.start,"345"));
    task changed=t;
    changed.start[0]='9';
    assert(!consistent(&t,&changed));
    changed=t; changed.parent=42;
    assert(!consistent(&t,&changed));
    char bad[][64]={"15 ()", "15 (a) S 15", "15 (x) R 1 2", "15 (x) S 99999999999 0", "16 (a) R 1"};
    for (unsigned i=0;i<sizeof bad/sizeof *bad;i++) assert(!parse_stat(bad[i],15,&t));
    assert(device_name("1-2.3.4") && !device_name("1-2:1.0"));
    assert(!device_name("1-2/..") && !device_name("1-0") && !device_name("usb1"));
    puts("[PASS] proc stat, PID reuse, redaction and USB topology");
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
    parsers();
    snapshot s;
    observe(&s);
    assert(s.depth==4 && !strcmp(s.ancestry,"TO PID 1"));
    assert(!strcmp(s.chain[0].label,"rkgame") && s.chain[0].parent==120);
    assert(!strcmp(s.chain[2].label,"hcprojector") && s.chain[3].pid==1);
    assert(!strcmp(s.usb,"ONE MATCH") && s.count==2);
    assert(s.ports[0].number==0 && s.ports[0].cls==2 && !strcmp(s.ports[0].driver,"CDC ACM"));
    assert(s.ports[1].number==1 && s.ports[1].cls==10 && !strcmp(s.ports[1].driver,"NO LINK"));
    scenario("cycle","UNSTABLE",0,"UNKNOWN");
    scenario("partial","PARTIAL",1,"UNKNOWN");
    scenario("deep","LIMIT",4,"UNKNOWN");
    scenario("absent","UNKNOWN",0,"UNKNOWN");
    scenario("empty","UNKNOWN",0,"NO MATCH");
    scenario("multiple","UNKNOWN",0,"MULTIPLE");
    scenario("bad","UNKNOWN",0,"UNKNOWN");
    scenario("wide","UNKNOWN",0,"UNKNOWN");
    scenario("alias","UNKNOWN",0,"UNKNOWN");
    scenario("overflow","UNKNOWN",0,"UNKNOWN");
    puts("[PASS] ancestry and USB fixtures, ambiguity and limits");
    unsigned before=snapshots;
    struct retro_game_info game={.path="ignored.nes"};
    retro_init();
    assert(!retro_load_game(&game));
    retro_set_video_refresh(refresh);
    retro_set_environment(rgb);
    assert(!retro_load_game(NULL) && snapshots==before);
    for (int i=0;i<32;i++) {
        if (i) retro_set_environment(NULL);
        assert(retro_load_game(&game));
        retro_run(); retro_reset(); retro_run();
        if (i%2) retro_deinit();
        retro_unload_game(); retro_deinit(); retro_run();
        retro_init();
    }
    assert(frames==64 && snapshots==before+32);
    puts("[PASS] one snapshot per load / 32 cycles / two formats / both exit orders");
    format=RETRO_PIXEL_FORMAT_RGB565;
    draw(&s);
    FILE *f=fopen("preview.rgb565","wb");
    assert(f && fwrite(frame,1,sizeof frame,f)==sizeof frame && !fclose(f));
    return 0;
}
