/* Storage contract tests (Q07): identity vectors, path validation vectors shared
 * with Python, join containment, and the atomic-write protocol including syscall
 * order and injected failures at every stage. Synthetic data, temp dirs only. */
#define _FILE_OFFSET_BITS 64
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#include "pf_storage.h"
#include "../sdk/src/storage_hooks.h"
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

static int failures, assertions;
#define CHECK(x) do { assertions++; if (!(x)) { fprintf(stderr,"%s:%d: CHECK failed: %s\n",__FILE__,__LINE__,#x); failures++; } } while (0)
#define PATHBUF 4096

static char base[PATHBUF], root[PATHBUF], outside[PATHBUF];

static void path_of(char *out,const char *dir,const char *name){
    if(snprintf(out,PATHBUF,"%s/%s",dir,name)>=PATHBUF){fprintf(stderr,"path too long\n");exit(2);}
}
static int read_text(const char *path,char *out,size_t cap){
    FILE *f=fopen(path,"rb"); size_t n;
    if(!f)return 0;
    n=fread(out,1,cap-1,f); out[n]=0;
    return fclose(f)==0;
}
static int write_text(const char *path,const char *text){
    FILE *f=fopen(path,"wb"); size_t n=strlen(text);
    if(!f)return 0;
    if(fwrite(text,1,n,f)!=n){fclose(f);return 0;}
    return fclose(f)==0;
}
static int content_is(const char *dir,const char *name,const char *want){
    char p[PATHBUF],buf[256]; path_of(p,dir,name);
    return read_text(p,buf,sizeof buf)&&!strcmp(buf,want);
}
/* Number of ".pf-tmp-*" entries in dir; removes them when remove is set. */
static int temps(const char *dir,int remove){
    DIR *d=opendir(dir); struct dirent *e; int n=0;
    if(!d)return -1;
    while((e=readdir(d))){
        if(strncmp(e->d_name,".pf-tmp-",8))continue;
        n++;
        if(remove){char p[PATHBUF]; path_of(p,dir,e->d_name); CHECK(unlink(p)==0);}
    }
    closedir(d);
    return n;
}
static int hexval(int c){ return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1; }

static void test_identity(const char *fixtures){
    char file[PATHBUF],line[4096],rid[64],path[1100],expected[1200],actual[1200],other[1200];
    unsigned system; int n,rows=0; FILE *f;
    path_of(file,fixtures,"identity.tsv");
    f=fopen(file,"r");
    CHECK(f!=NULL); if(!f)return;
    while(fgets(line,sizeof line,f)){
        if(line[0]=='#'||line[0]=='\n')continue;
        n=sscanf(line,"%63[^\t]\t%u\t%1099[^\t]\t%1199[^\n]",rid,&system,path,expected);
        CHECK(n==4);
        if(n!=4)continue;
        rows++;
        CHECK(pf_storage_game_id(rid,system,path,strlen(path),actual,sizeof actual)==PF_STORAGE_OK);
        CHECK(!strcmp(actual,expected));
    }
    fclose(f);
    CHECK(rows>=6);
    /* The same path under two ROM roots is two games. */
    CHECK(pf_storage_game_id("main",7,"FC/x.nes",8,actual,sizeof actual)==PF_STORAGE_OK);
    CHECK(pf_storage_game_id("sd2",7,"FC/x.nes",8,other,sizeof other)==PF_STORAGE_OK);
    CHECK(strcmp(actual,other)!=0);
    static const char *bad_roots[]={"","Main","-x",".x","_x","a:b","a/b","a b","abcdefghijklmnopqrstuvwxyz0123456"};
    for(size_t i=0;i<sizeof bad_roots/sizeof bad_roots[0];i++)
        CHECK(pf_storage_game_id(bad_roots[i],0,"x",1,actual,sizeof actual)==PF_STORAGE_INVALID);
    CHECK(pf_storage_game_id(NULL,0,"x",1,actual,sizeof actual)==PF_STORAGE_INVALID);
    CHECK(pf_storage_game_id("abcdefghijklmnopqrstuvwxyz012345",0,"x",1,actual,sizeof actual)==PF_STORAGE_OK);
    CHECK(pf_storage_game_id("main",PF_STORAGE_SYSTEM_COUNT,"x",1,actual,sizeof actual)==PF_STORAGE_INVALID);
    CHECK(pf_storage_game_id("main",PF_CATALOG_SYSTEM_COUNT-1,"x",1,actual,sizeof actual)==PF_STORAGE_OK);
    CHECK(pf_storage_game_id("main",0,"../x",4,actual,sizeof actual)==PF_STORAGE_INVALID);
    CHECK(pf_storage_game_id("main",0,"x",1,actual,8)==PF_STORAGE_INVALID&&actual[0]==0);
}

static void test_path_vectors(const char *fixtures,const char *empty_root){
    char file[PATHBUF],line[4096],hex[2100],want[16],raw[1100],out[PATHBUF];
    FILE *f; int rows=0;
    path_of(file,fixtures,"paths.tsv");
    f=fopen(file,"r");
    CHECK(f!=NULL); if(!f)return;
    while(fgets(line,sizeof line,f)){
        size_t len=0;
        if(line[0]=='#')continue;
        if(sscanf(line,"%2099[^\t]\t%15s",hex,want)!=2){CHECK(0);continue;}
        if(strcmp(hex,"-"))
            for(size_t i=0;hex[i]&&hex[i+1];i+=2) raw[len++]=(char)(hexval(hex[i])*16+hexval(hex[i+1]));
        raw[len]=0;
        rows++;
        pf_storage_status s=pf_storage_join(empty_root,raw,len,out,sizeof out);
        if((s==PF_STORAGE_OK)!=(strcmp(want,"valid")==0))
            fprintf(stderr,"path vector %s: got status %d, want %s\n",hex,(int)s,want);
        CHECK((s==PF_STORAGE_OK)==(strcmp(want,"valid")==0));
        CHECK(s==PF_STORAGE_OK||s==PF_STORAGE_INVALID);
    }
    fclose(f);
    CHECK(rows>=30);
}

static void test_join(void){
    char out[PATHBUF],p[PATHBUF],q[PATHBUF];
    CHECK(pf_storage_join(root,"safe/file",9,out,sizeof out)==PF_STORAGE_OK);
    path_of(p,root,"safe/file"); CHECK(!strcmp(out,p));          /* root is already canonical */
    CHECK(pf_storage_join(root,"safe/file",9,out,4)==PF_STORAGE_INVALID&&out[0]==0);
    /* Symlinked directory, final symlink, dangling symlink. */
    path_of(p,root,"escape"); CHECK(symlink(outside,p)==0);
    CHECK(pf_storage_join(root,"escape/secret",13,out,sizeof out)==PF_STORAGE_INVALID);
    CHECK(pf_storage_join(root,"escape",6,out,sizeof out)==PF_STORAGE_INVALID);
    CHECK(unlink(p)==0);
    path_of(p,root,"dangling"); CHECK(symlink("/pf-storage-test-missing-target",p)==0);
    CHECK(pf_storage_join(root,"dangling",8,out,sizeof out)==PF_STORAGE_INVALID);
    CHECK(pf_storage_join(root,"dangling/x",10,out,sizeof out)==PF_STORAGE_INVALID);
    CHECK(unlink(p)==0);
    /* Entry types: intermediate regular file, final FIFO, final directory. */
    path_of(p,root,"plain"); CHECK(write_text(p,"x"));
    CHECK(pf_storage_join(root,"plain",5,out,sizeof out)==PF_STORAGE_OK);
    CHECK(pf_storage_join(root,"plain/child",11,out,sizeof out)==PF_STORAGE_INVALID);
    CHECK(unlink(p)==0);
    path_of(p,root,"fifo"); CHECK(mkfifo(p,0600)==0);
    CHECK(pf_storage_join(root,"fifo",4,out,sizeof out)==PF_STORAGE_INVALID);
    CHECK(unlink(p)==0);
    /* Large files (ROM images over 4 GiB, sparse here) join on 32-bit targets too. */
    path_of(p,root,"large.iso");
    { int fd=open(p,O_WRONLY|O_CREAT|O_TRUNC,0600); CHECK(fd>=0);
      CHECK(ftruncate(fd,(off_t)1<<32|1)==0); CHECK(close(fd)==0); }
    CHECK(pf_storage_join(root,"large.iso",9,out,sizeof out)==PF_STORAGE_OK);
    CHECK(unlink(p)==0);
    path_of(p,root,"dir"); CHECK(mkdir(p,0700)==0);
    CHECK(pf_storage_join(root,"dir",3,out,sizeof out)==PF_STORAGE_OK);
    CHECK(pf_storage_join(root,"dir/missing/deeper",18,out,sizeof out)==PF_STORAGE_OK);
    CHECK(rmdir(p)==0);
    /* Roots: missing, empty, NULL, regular file, symlink loop, "/". */
    CHECK(pf_storage_join("/path/that/does/not/exist","x",1,out,sizeof out)==PF_STORAGE_IO);
    CHECK(pf_storage_join("","x",1,out,sizeof out)==PF_STORAGE_INVALID);
    CHECK(pf_storage_join(NULL,"x",1,out,sizeof out)==PF_STORAGE_INVALID);
    path_of(p,base,"root-file"); CHECK(write_text(p,"x"));
    CHECK(pf_storage_join(p,"x",1,out,sizeof out)==PF_STORAGE_IO);
    CHECK(unlink(p)==0);
    path_of(p,base,"loop"); CHECK(symlink(p,p)==0);
    CHECK(pf_storage_join(p,"x",1,out,sizeof out)==PF_STORAGE_IO);
    CHECK(unlink(p)==0);
    CHECK(pf_storage_join("/","pf-storage-test-missing",23,out,sizeof out)==PF_STORAGE_OK);
    CHECK(!strcmp(out,"/pf-storage-test-missing"));
    /* A symlinked root is canonicalized, not rejected. */
    path_of(q,base,"root-link"); CHECK(symlink(root,q)==0);
    CHECK(pf_storage_join(q,"x",1,out,sizeof out)==PF_STORAGE_OK);
    path_of(p,root,"x"); CHECK(!strcmp(out,p));
    CHECK(unlink(q)==0);
}

/* Syscall recorder and fault injector for the atomic-write path. */
static char trace[256];
static int fail_stage, fail_errno, short_writes;
enum { FAIL_NONE, FAIL_MKSTEMP, FAIL_WRITE, FAIL_FSYNC_FILE, FAIL_RENAME, FAIL_OPEN_DIR, FAIL_FSYNC_DIR };
static void note(char c){ size_t n=strlen(trace); if(n+1<sizeof trace){trace[n]=c;trace[n+1]=0;} }
static int t_mkstemp(char *p){ note('M'); if(fail_stage==FAIL_MKSTEMP){errno=fail_errno;return -1;} return mkstemp(p); }
static ssize_t t_write(int fd,const void *d,size_t n){
    size_t len=strlen(trace);
    if(!len||trace[len-1]!='W')note('W');
    if(fail_stage==FAIL_WRITE){errno=fail_errno;return -1;}
    return write(fd,d,short_writes&&n>3?3:n);
}
static int t_fsync(int fd){
    struct stat st; int dir=fstat(fd,&st)==0&&S_ISDIR(st.st_mode);
    note(dir?'D':'F');
    if(fail_stage==(dir?FAIL_FSYNC_DIR:FAIL_FSYNC_FILE)){errno=fail_errno;return -1;}
    return fsync(fd);
}
static int t_rename(const char *a,const char *b){ note('R'); if(fail_stage==FAIL_RENAME){errno=fail_errno;return -1;} return rename(a,b); }
static int t_open_dir(const char *p){ note('O'); if(fail_stage==FAIL_OPEN_DIR){errno=fail_errno;return -1;} return open(p,O_RDONLY); }
static const pf_storage_ops tracing={t_mkstemp,t_write,t_fsync,t_rename,t_open_dir};
static pf_storage_status traced(const char *data,int stage,int error,pf_storage_fault fault){
    trace[0]=0; fail_stage=stage; fail_errno=error;
    pf_storage_set_ops(&tracing);
    pf_storage_status s=pf_storage_atomic_write(root,"settings/state",14,data,strlen(data),fault);
    pf_storage_set_ops(NULL);
    return s;
}

static void test_atomic(void){
    char settings[PATHBUF],p[PATHBUF],q[PATHBUF],longname[300]; struct stat st;
    path_of(settings,root,"settings"); CHECK(mkdir(settings,0700)==0);
    path_of(p,settings,"state"); CHECK(write_text(p,"generation one"));

    /* Protocol order: temp, data, fsync file, rename, open dir, fsync dir. */
    CHECK(traced("generation two",FAIL_NONE,0,PF_STORAGE_FAULT_NONE)==PF_STORAGE_OK);
    CHECK(!strcmp(trace,"MWFROD"));
    CHECK(content_is(settings,"state","generation two")&&temps(settings,0)==0);
    CHECK(lstat(p,&st)==0&&S_ISREG(st.st_mode)&&(st.st_mode&0777)==0600);
    short_writes=1;
    CHECK(traced("written three bytes at a time",FAIL_NONE,0,PF_STORAGE_FAULT_NONE)==PF_STORAGE_OK);
    short_writes=0;
    CHECK(content_is(settings,"state","written three bytes at a time"));

    /* Fault points: target intact, the temp file stays like after a crash. */
    CHECK(traced("torn",FAIL_NONE,0,PF_STORAGE_FAULT_AFTER_TEMP_WRITE)==PF_STORAGE_INTERRUPTED);
    CHECK(!strcmp(trace,"MW"));
    CHECK(content_is(settings,"state","written three bytes at a time")&&temps(settings,1)==1);
    CHECK(traced("torn",FAIL_NONE,0,PF_STORAGE_FAULT_BEFORE_RENAME)==PF_STORAGE_INTERRUPTED);
    CHECK(!strcmp(trace,"MWF"));
    CHECK(content_is(settings,"state","written three bytes at a time")&&temps(settings,1)==1);

    /* Failures before the rename: old target intact, no temp left, errno mapped. */
    struct { int stage,error; pf_storage_status want; const char *trace; } before[]={
        {FAIL_MKSTEMP,EROFS,PF_STORAGE_READ_ONLY,"M"},{FAIL_MKSTEMP,EACCES,PF_STORAGE_READ_ONLY,"M"},
        {FAIL_MKSTEMP,ENOSPC,PF_STORAGE_IO,"M"},{FAIL_WRITE,ENOSPC,PF_STORAGE_IO,"MW"},
        {FAIL_FSYNC_FILE,EIO,PF_STORAGE_IO,"MWF"},{FAIL_RENAME,EROFS,PF_STORAGE_READ_ONLY,"MWFR"},
        {FAIL_RENAME,EXDEV,PF_STORAGE_IO,"MWFR"}};
    for(size_t i=0;i<sizeof before/sizeof before[0];i++){
        CHECK(traced("lost",before[i].stage,before[i].error,PF_STORAGE_FAULT_NONE)==before[i].want);
        CHECK(!strcmp(trace,before[i].trace));
        CHECK(content_is(settings,"state","written three bytes at a time"));
        CHECK(temps(settings,1)==0);
    }
    /* Failures after the rename: committed (new content visible), durability error. */
    CHECK(traced("committed one",FAIL_OPEN_DIR,EACCES,PF_STORAGE_FAULT_NONE)==PF_STORAGE_READ_ONLY);
    CHECK(!strcmp(trace,"MWFRO")&&content_is(settings,"state","committed one"));
    CHECK(traced("committed two",FAIL_FSYNC_DIR,EIO,PF_STORAGE_FAULT_NONE)==PF_STORAGE_IO);
    CHECK(!strcmp(trace,"MWFROD")&&content_is(settings,"state","committed two"));
    CHECK(temps(settings,0)==0);

    /* Long but valid basenames fit: the temp name does not embed the target. */
    memset(longname,'n',250); longname[250]=0;
    { char rel[PATHBUF]; path_of(rel,"settings",longname);
      CHECK(pf_storage_atomic_write(root,rel,strlen(rel),"long",4,PF_STORAGE_FAULT_NONE)==PF_STORAGE_OK);
      CHECK(content_is(settings,longname,"long"));
      path_of(q,settings,longname); CHECK(unlink(q)==0); }

    /* Targets that are not regular files, and symlinked parents, are refused. */
    path_of(q,settings,"link"); CHECK(symlink(p,q)==0);
    CHECK(pf_storage_atomic_write(root,"settings/link",13,"x",1,PF_STORAGE_FAULT_NONE)==PF_STORAGE_INVALID);
    CHECK(unlink(q)==0);
    path_of(q,settings,"fifo"); CHECK(mkfifo(q,0600)==0);
    CHECK(pf_storage_atomic_write(root,"settings/fifo",13,"x",1,PF_STORAGE_FAULT_NONE)==PF_STORAGE_INVALID);
    CHECK(unlink(q)==0);
    path_of(q,settings,"subdir"); CHECK(mkdir(q,0700)==0);
    CHECK(pf_storage_atomic_write(root,"settings/subdir",15,"x",1,PF_STORAGE_FAULT_NONE)==PF_STORAGE_INVALID);
    CHECK(rmdir(q)==0);
    path_of(q,root,"redirect"); CHECK(symlink(outside,q)==0);
    CHECK(pf_storage_atomic_write(root,"redirect/state",14,"x",1,PF_STORAGE_FAULT_NONE)==PF_STORAGE_INVALID);
    CHECK(unlink(q)==0);
    { char o[PATHBUF]; path_of(o,outside,"state"); CHECK(access(o,F_OK)!=0); }

    /* Missing parent / root, empty root, bad arguments. */
    CHECK(pf_storage_atomic_write(root,"absent/state",12,"x",1,PF_STORAGE_FAULT_NONE)==PF_STORAGE_IO);
    CHECK(pf_storage_atomic_write("/path/that/does/not/exist","state",5,"x",1,PF_STORAGE_FAULT_NONE)==PF_STORAGE_IO);
    CHECK(pf_storage_atomic_write("","state",5,"x",1,PF_STORAGE_FAULT_NONE)==PF_STORAGE_INVALID);
    CHECK(pf_storage_atomic_write(root,"settings/state",14,NULL,1,PF_STORAGE_FAULT_NONE)==PF_STORAGE_INVALID);
    CHECK(pf_storage_atomic_write(root,"settings/state",14,"x",1,(pf_storage_fault)9)==PF_STORAGE_INVALID);
    CHECK(pf_storage_atomic_write(root,"settings/empty",14,NULL,0,PF_STORAGE_FAULT_NONE)==PF_STORAGE_OK);
    CHECK(stat(settings,&st)==0);
    { char e[PATHBUF]; path_of(e,settings,"empty"); CHECK(stat(e,&st)==0&&st.st_size==0); CHECK(unlink(e)==0); }

    /* Read-only directory by mode bits: same answer as root (EACCES bypassed). */
    CHECK(chmod(settings,0555)==0);
    CHECK(pf_storage_atomic_write(root,"settings/state",14,"x",1,PF_STORAGE_FAULT_NONE)==PF_STORAGE_READ_ONLY);
    CHECK(chmod(settings,0700)==0);
    CHECK(content_is(settings,"state","committed two"));

    /* Save preservation: a write to one app's data leaves ROMs and other saves intact. */
    { char apps[PATHBUF],mine[PATHBUF],theirs[PATHBUF],rom[PATHBUF],save[PATHBUF];
      path_of(apps,root,"apps"); CHECK(mkdir(apps,0700)==0);
      path_of(mine,apps,"sample.app"); CHECK(mkdir(mine,0700)==0);
      path_of(theirs,apps,"other.app"); CHECK(mkdir(theirs,0700)==0);
      path_of(save,theirs,"save.dat"); CHECK(write_text(save,"unowned save"));
      path_of(rom,outside,"Synthetic.zip"); CHECK(write_text(rom,"immutable synthetic ROM"));
      CHECK(pf_storage_atomic_write(root,"apps/sample.app/state.dat",25,"owned save",10,PF_STORAGE_FAULT_NONE)==PF_STORAGE_OK);
      CHECK(content_is(theirs,"save.dat","unowned save")&&content_is(outside,"Synthetic.zip","immutable synthetic ROM"));
      CHECK(content_is(mine,"state.dat","owned save"));
      path_of(q,mine,"state.dat"); CHECK(unlink(q)==0);
      CHECK(unlink(save)==0); CHECK(unlink(rom)==0);
      CHECK(rmdir(mine)==0); CHECK(rmdir(theirs)==0); CHECK(rmdir(apps)==0); }
    CHECK(unlink(p)==0); CHECK(rmdir(settings)==0);
}

int main(int argc,char **argv){
    const char *tmp=getenv("TMPDIR"); char pattern[PATHBUF],empty_root[PATHBUF];
    if(argc!=2){fprintf(stderr,"usage: storage-test FIXTURE_DIR\n");return 2;}
    if(!tmp||!*tmp)tmp="/tmp";
    if(snprintf(pattern,sizeof pattern,"%s/pf-storage-XXXXXX",tmp)>=(int)sizeof pattern)return 2;
    { int fd=mkstemp(pattern);
      if(fd<0||close(fd)||unlink(pattern)||mkdir(pattern,0700)){perror("temporary directory");return 2;} }
    { char *canonical=realpath(pattern,NULL); if(!canonical)return 2;
      snprintf(base,sizeof base,"%s",canonical); free(canonical); }
    path_of(root,base,"user"); path_of(outside,base,"outside"); path_of(empty_root,base,"empty");
    CHECK(mkdir(root,0700)==0); CHECK(mkdir(outside,0700)==0); CHECK(mkdir(empty_root,0700)==0);
    test_identity(argv[1]);
    test_path_vectors(argv[1],empty_root);
    test_join();
    test_atomic();
    CHECK(rmdir(empty_root)==0); CHECK(rmdir(root)==0); CHECK(rmdir(outside)==0); CHECK(rmdir(base)==0);
    printf("storage-test: %d failure(s), %d assertion(s)\n",failures,assertions);
    return failures?1:0;
}
