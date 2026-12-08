#define _FILE_OFFSET_BITS 64
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "../apps/graphics-demo/gaming_store.h"
#include "../apps/graphics-demo/desktop_apps.h"

#define CHECK(cond) do{ if(!(cond)){ \
    fprintf(stderr,"FAIL %s:%d: %s\n",__FILE__,__LINE__,#cond); failures++; \
} }while(0)

static int failures;

static void test_options(void){
    char *full[]={"desk","--rom-root-id","xtra","--gaming-root","g","cat.pfc",NULL};
    char *apps[] = {"desk", "--apps-index", "sample.pfa"};
    char *plain[]={"desk","cat.pfc",NULL};
    char *unknown[]={"desk","--bogus",NULL};
    char *extra[]={"desk","a.pfc","b.pfc",NULL};
    pf_desktop_options options;
    CHECK(pf_desktop_parse_args(3, apps, &options, NULL) == 0);
    CHECK(pf_desktop_parse_args(6,full,&options,NULL)==0);
    CHECK(options.rom_root_id&&!strcmp(options.rom_root_id,"xtra"));
    CHECK(options.gaming_root&&!strcmp(options.gaming_root,"g"));
    CHECK(options.catalog_path&&!strcmp(options.catalog_path,"cat.pfc"));
    CHECK(pf_desktop_parse_args(2,plain,&options,NULL)==0);
    CHECK(options.rom_root_id&&!strcmp(options.rom_root_id,"main"));
    CHECK(options.gaming_root==NULL);
    CHECK(pf_desktop_parse_args(2,unknown,&options,NULL)==2);
    CHECK(pf_desktop_parse_args(3,extra,&options,NULL)==2);
    char *play[] = {"desk", "--emulators=map", "--emulator-root=emu", "--rom-root=rom"};
    for (unsigned mask = 0; mask < 8; mask++) {
        char *args[5] = {"desk"};
        int count = 1;
        for (unsigned bit = 0; bit < 3; bit++) {
            if (mask & (1u << bit)) {
                args[count++] = play[bit + 1];
            }
        }
        CHECK(pf_desktop_parse_args(count,args,&options,NULL) == (mask == 0 || mask == 7 ? 0 : 2));
    }
    /* A value may be the last argument. */
    char *last[]={"desk","cat.pfc","--rom-root-id","xtra",NULL};
    CHECK(pf_desktop_parse_args(4,last,&options,NULL)==0);
    CHECK(options.rom_root_id&&!strcmp(options.rom_root_id,"xtra"));
    CHECK(options.catalog_path&&!strcmp(options.catalog_path,"cat.pfc"));
    /* An option is never taken as the value of the previous one. */
    char *swallow[]={"desk","--gaming-root","--rom-root-id","xtra",NULL};
    CHECK(pf_desktop_parse_args(4,swallow,&options,NULL)==2);
    char *missing[]={"desk","--rom-root-id",NULL};
    CHECK(pf_desktop_parse_args(2,missing,&options,NULL)==2);
    /* --option=VALUE spells any value, including one that starts with a dash. */
    char *joined[]={"desk","--gaming-root=--odd","--rom-root-id=xtra",NULL};
    CHECK(pf_desktop_parse_args(3,joined,&options,NULL)==0);
    CHECK(options.gaming_root&&!strcmp(options.gaming_root,"--odd"));
    CHECK(options.rom_root_id&&!strcmp(options.rom_root_id,"xtra"));
    char *empty[]={"desk","--gaming-root=",NULL};
    CHECK(pf_desktop_parse_args(2,empty,&options,NULL)==2);
    char *blank[]={"desk","--rom-root-id","",NULL};
    CHECK(pf_desktop_parse_args(3,blank,&options,NULL)==2);
    /* Only the exact option name matches; a longer word is an unknown option. */
    char *longer[]={"desk","--gaming-rootdir","g",NULL};
    CHECK(pf_desktop_parse_args(3,longer,&options,NULL)==2);
}

/* Parsed options reach the launcher: Details favorites the xtra-root ID of the game it
 * shows, the desktop saves it and a restart reads it back. */
static void remove_store_dir(const char *dir){
    char slot[300];
    snprintf(slot,sizeof slot,"%s/gaming-state.a",dir);
    (void)remove(slot);
    snprintf(slot,sizeof slot,"%s/gaming-state.b",dir);
    (void)remove(slot);
    CHECK(rmdir(dir)==0);
}
static void test_options_reach_launcher(const char *root,const char *fixtures){
    char catalog_path[512];
    snprintf(catalog_path,sizeof catalog_path,"%s/catalog/browser.pfc",fixtures);
    char dir[256];
    snprintf(dir,sizeof dir,"%s/launch",root);
    CHECK(mkdir(dir,0755)==0);
    char root_arg[300];
    snprintf(root_arg,sizeof root_arg,"--gaming-root=%s",dir);
    char *argv[]={"desk",catalog_path,"--rom-root-id","xtra",root_arg,NULL};
    pf_desktop_options options;
    CHECK(pf_desktop_parse_args(5,argv,&options,NULL)==0);
    pf_catalog catalog;
    CHECK(pf_catalog_open(&catalog,options.catalog_path));
    uint32_t *matches=calloc(catalog.count,sizeof *matches);
    pf_launcher launcher={0};
    pf_gaming_state *gaming=pf_desktop_open_gaming(&launcher,&options,NULL);
    CHECK(matches!=NULL&&gaming!=NULL);
    if(!matches||!gaming){
        free(matches);
        free(gaming);
        pf_catalog_close(&catalog);
        remove_store_dir(dir);
        return;
    }
    launcher.catalog=&catalog;
    launcher.matches=matches;
    launcher.match_capacity=catalog.count;
    pf_launcher_input(&launcher,PF_ACCEPT);
    pf_launcher_input(&launcher,PF_ACCEPT);
    pf_launcher_input(&launcher,PF_ACCEPT);
    CHECK(pf_launcher_screen(&launcher)==PF_SCREEN_DETAILS);
    pf_launcher_input(&launcher,PF_ACCEPT);
    pf_desktop_save_gaming_if_dirty(&launcher,options.gaming_root);
    CHECK(launcher.gaming_save_status==PF_GS_OK&&launcher.gaming_dirty==0);
    pf_game game;
    char path[PF_CATALOG_MAX_STRING+1u];
    char id[PF_GS_MAX_GAME_ID+1u];
    char main_id[PF_GS_MAX_GAME_ID+1u];
    CHECK(pf_catalog_get(&catalog,launcher.details_record,&game));
    CHECK(pf_catalog_string(&catalog,game.path,path,sizeof path));
    CHECK(pf_storage_game_id("xtra",game.system,path,strlen(path),id,sizeof id)
          ==PF_STORAGE_OK);
    CHECK(pf_storage_game_id("main",game.system,path,strlen(path),main_id,sizeof main_id)
          ==PF_STORAGE_OK);
    pf_launcher restarted={0};
    pf_gaming_state *reloaded=pf_desktop_open_gaming(&restarted,&options,NULL);
    CHECK(reloaded!=NULL&&reloaded->favorite_count==1u);
    CHECK(reloaded&&pf_gs_is_favorite(reloaded,id)&&!pf_gs_is_favorite(reloaded,main_id));
    restarted.catalog=&catalog;
    pf_launcher_input(&restarted,PF_ACCEPT);
    pf_launcher_input(&restarted,PF_UP);
    pf_launcher_input(&restarted,PF_UP);
    pf_launcher_input(&restarted,PF_ACCEPT);
    CHECK(pf_launcher_screen(&restarted)==PF_SCREEN_FAVORITES);
    pf_launcher_input(&restarted,PF_ACCEPT);
    CHECK(restarted.opened==6&&!strcmp(restarted.details_id,id));
    free(reloaded);
    free(gaming);
    free(matches);
    pf_catalog_close(&catalog);
    remove_store_dir(dir);
}

/* Without a gaming root the save helper writes nothing, not even beside a directory named
 * like the ROM root ID, and keeps the change pending. */
static void test_save_without_gaming_root(const char *root){
    char work[256];
    char dir[300];
    char cwd[1024];
    snprintf(work,sizeof work,"%s/nosave",root);
    snprintf(dir,sizeof dir,"%s/xtra",work);
    CHECK(mkdir(work,0755)==0&&mkdir(dir,0755)==0);
    CHECK(getcwd(cwd,sizeof cwd)!=NULL);
    CHECK(chdir(work)==0);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(gaming!=NULL);
    if(gaming){
        pf_gs_init(gaming);
        CHECK(pf_gs_set_favorite(gaming,"game:v1:xtra:0:FC/kept.nes",1)==PF_GS_OK);
        pf_launcher launcher={0};
        launcher.gaming=gaming;
        launcher.rom_root_id="xtra";
        launcher.gaming_dirty=1;
        pf_desktop_save_gaming_if_dirty(&launcher,NULL);
        CHECK(launcher.gaming_dirty==1&&launcher.gaming_save_status==PF_GS_OK);
    }
    free(gaming);
    CHECK(access("xtra/gaming-state.a",F_OK)!=0&&access("gaming-state.a",F_OK)!=0);
    CHECK(chdir(cwd)==0);
    CHECK(rmdir(dir)==0);
    remove_store_dir(work);
}

/* A store whose newer slot is damaged loads from the older one (FALLBACK) and keeps
 * favorites enabled. */
static void test_open_fallback_store(const char *root){
    char dir[256];
    snprintf(dir,sizeof dir,"%s/fallback",root);
    CHECK(mkdir(dir,0755)==0);
    pf_gaming_state *gaming=malloc(sizeof *gaming);
    CHECK(gaming!=NULL);
    if(!gaming){
        remove_store_dir(dir);
        return;
    }
    pf_gs_init(gaming);
    CHECK(pf_gs_set_favorite(gaming,"game:v1:main:0:FC/old.nes",1)==PF_GS_OK);
    CHECK(pf_gs_save(gaming,dir)==PF_GS_OK);
    CHECK(pf_gs_set_favorite(gaming,"game:v1:main:0:FC/new.nes",1)==PF_GS_OK);
    CHECK(pf_gs_save(gaming,dir)==PF_GS_OK);
    char slot_b[300];
    snprintf(slot_b,sizeof slot_b,"%s/gaming-state.b",dir);
    FILE *file=fopen(slot_b,"r+b");
    CHECK(file!=NULL);
    if(file){
        CHECK(fseek(file,24,SEEK_SET)==0);
        int ch=fgetc(file);
        CHECK(fseek(file,24,SEEK_SET)==0);
        CHECK(fputc(ch^0x55,file)!=EOF);
        CHECK(fclose(file)==0);
    }
    CHECK(pf_gs_load(gaming,dir)==PF_GS_FALLBACK);
    pf_desktop_options options={.gaming_root=dir,.rom_root_id="main"};
    pf_launcher launcher={0};
    pf_gaming_state *opened=pf_desktop_open_gaming(&launcher,&options,NULL);
    CHECK(opened!=NULL&&launcher.gaming==opened);
    CHECK(opened&&pf_gs_is_favorite(opened,"game:v1:main:0:FC/old.nes"));
    free(opened);
    free(gaming);
    remove_store_dir(dir);
}

/* Without --gaming-root nothing is loaded or written, even beside a directory named
 * like the ROM root ID. */
static void test_no_gaming_root(const char *root){
    char dir[256];
    char cwd[1024];
    snprintf(dir,sizeof dir,"%s/xtra",root);
    CHECK(mkdir(dir,0755)==0);
    CHECK(getcwd(cwd,sizeof cwd)!=NULL);
    CHECK(chdir(root)==0);
    pf_desktop_options options={.gaming_root=NULL,.rom_root_id="xtra"};
    pf_launcher launcher={0};
    pf_gaming_state *gaming=pf_desktop_open_gaming(&launcher,&options,NULL);
    CHECK(gaming==NULL&&launcher.gaming==NULL);
    CHECK(launcher.rom_root_id&&!strcmp(launcher.rom_root_id,"xtra"));
    free(gaming);
    CHECK(chdir(cwd)==0);
    char slot[300];
    snprintf(slot,sizeof slot,"%s/gaming-state.a",dir);
    CHECK(access(slot,F_OK)!=0);
    CHECK(rmdir(dir)==0);
}

/* A non-default ROM root ID is kept and its favorites persist across a restart. */
static void test_other_rom_root(const char *root){
    pf_desktop_options options={.gaming_root=root,.rom_root_id="xtra"};
    pf_launcher launcher={0};
    pf_gaming_state *gaming=pf_desktop_open_gaming(&launcher,&options,NULL);
    CHECK(gaming!=NULL&&launcher.gaming==gaming);
    CHECK(launcher.rom_root_id&&!strcmp(launcher.rom_root_id,"xtra"));
    if(!gaming){
        return;
    }
    const char *id="game:v1:xtra:0:FC/other.nes";
    CHECK(pf_gs_set_favorite(gaming,id,1)==PF_GS_OK);
    launcher.gaming_dirty=1;
    pf_desktop_save_gaming_if_dirty(&launcher,options.gaming_root);
    CHECK(launcher.gaming_save_status==PF_GS_OK);
    pf_launcher restarted={0};
    pf_gaming_state *reloaded=pf_desktop_open_gaming(&restarted,&options,NULL);
    CHECK(reloaded!=NULL&&pf_gs_is_favorite(reloaded,id));
    free(reloaded);
    free(gaming);
}

static const struct read_scenario {
    const char *name;
    size_t chunk;
    ssize_t second_result;
    int second_errno;
    pf_apps_status expected;
    unsigned min_calls;
    int grow;
} *scenario;
static unsigned read_calls;
static int failed_read_fd;
static FILE *append_stream;

ssize_t pf_test_apps_read(int fd, void *buffer, size_t count)
{
    if (!scenario) {
        return read(fd, buffer, count);
    }
    ++read_calls;
    if (read_calls == 2 && scenario->second_errno) {
        failed_read_fd = fd;
        errno = scenario->second_errno;
        return scenario->second_result;
    }
    if (scenario->chunk && count > scenario->chunk) {
        count = scenario->chunk;
    }
    ssize_t n = read(fd, buffer, count);
    if (append_stream && read_calls == 1) {
        CHECK(fputc('x', append_stream) != EOF);
        CHECK(fflush(append_stream) == 0);
    }
    return n;
}

static void test_apps_reads(const char *dir, pf_launcher *launcher, unsigned char *bytes)
{
    static const struct read_scenario cases[] = {
        {"short reads", 3, 0, 0, PF_APPS_READY, 4, 0},
        {"interrupted read", 3, -1, EINTR, PF_APPS_READY, 5, 0},
        {"failed read after valid prefix", 0, -1, EIO, PF_APPS_UNAVAILABLE, 2, 0},
        {"out-of-range read error", 0, -2, EIO, PF_APPS_UNAVAILABLE, 2, 0},
        {"growth after fstat", 0, 0, 0, PF_APPS_INVALID, 2, 1}
    };
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        scenario = &cases[i];
        read_calls = 0;
        failed_read_fd = -1;
        char path[512];
        snprintf(path, sizeof path, "%s/%s", dir, scenario->grow ? "growing" : "empty");
        if (scenario->grow) {
            append_stream = fopen(path, "ab");
            CHECK(append_stream);
        }
        pf_desktop_attach_apps(launcher, path, bytes);
        if (scenario->second_errno == EIO) {
            CHECK(failed_read_fd >= 0);
            CHECK(fcntl(failed_read_fd, F_GETFD) == -1 && errno == EBADF);
        }
        if (launcher->apps_status != scenario->expected || read_calls < scenario->min_calls) {
            fprintf(stderr, "read scenario: %s (status %d, calls %u)\n",
                    scenario->name, launcher->apps_status, read_calls);
        }
        CHECK(launcher->apps_status == scenario->expected);
        CHECK(read_calls >= scenario->min_calls);
        if (append_stream) {
            CHECK(fclose(append_stream) == 0);
            append_stream = NULL;
        }
    }
    scenario = NULL;
}

static int test_apps_files(const char *dir)
{
    static unsigned char bytes[PF_REGISTRY_MAX_BYTES + 1];
    static pf_launcher launcher;
    static const struct {
        const char *leaf;
        pf_apps_status status;
    } cases[] = {
        {"index", PF_APPS_READY}, {"overflow", PF_APPS_INVALID}, {"future", PF_APPS_VERSION},
        {"garbage", PF_APPS_INVALID}, {"empty", PF_APPS_READY}, {"linked", PF_APPS_UNAVAILABLE},
        {"alias/index", PF_APPS_READY}, {"fifo", PF_APPS_UNAVAILABLE},
        {"packages", PF_APPS_UNAVAILABLE}, {"missing", PF_APPS_UNAVAILABLE}
    };
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; ++i) {
        char path[512];
        snprintf(path, sizeof path, "%s/%s", dir, cases[i].leaf);
        char *args[] = {"desk", "--apps-index", path};
        pf_desktop_options options;
        CHECK(pf_desktop_parse_args(3, args, &options, NULL) == 0);
        launcher = (pf_launcher){0};
        pf_desktop_attach_apps(&launcher, options.apps_index, bytes);
        CHECK(launcher.apps_status == cases[i].status);
        pf_launcher_input(&launcher, PF_RIGHT);
        pf_launcher_input(&launcher, PF_ACCEPT);
        pf_screen screen = cases[i].status == PF_APPS_READY ? PF_SCREEN_APPS : PF_SCREEN_APPS_ERROR;
        CHECK(pf_launcher_screen(&launcher) == screen);
        if (!i) {
            CHECK(launcher.registry.count == 128);
            pf_launcher_input(&launcher, PF_ACCEPT);
            CHECK(pf_launcher_screen(&launcher) == PF_SCREEN_APP_DETAILS);
            CHECK(!strcmp(launcher.app_directory, "sample.a000"));
        }
    }
    test_apps_reads(dir, &launcher, bytes);
    printf("desktop apps-index: %zu file cases, 5 read scenarios, %d failures\n",
           sizeof cases / sizeof *cases, failures);
    return failures != 0;
}

int main(int argc,char **argv){
    if (argc == 3 && !strcmp(argv[1], "--apps")) {
        return test_apps_files(argv[2]);
    }
    if(argc>2){
        return 2;
    }
    const char *fixtures=argc==2?argv[1]:"tests/fixtures";
    test_options();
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
    test_no_gaming_root(root);
    test_other_rom_root(root);
    test_options_reach_launcher(root,fixtures);
    test_save_without_gaming_root(root);
    test_open_fallback_store(root);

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
