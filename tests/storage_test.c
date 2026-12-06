#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#include "pf_storage.h"
#include <errno.h>
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

static int failures, assertions;
#define CHECK(x) do { assertions++; if (!(x)) { fprintf(stderr,"%s:%d: CHECK failed: %s\n",__FILE__,__LINE__,#x); failures++; } } while (0)

static int read_text(const char *path,char *out,size_t cap){
    FILE *f=fopen(path,"rb"); size_t n;
    if(!f)return 0;
    n=fread(out,1,cap-1,f); if(ferror(f)){fclose(f);return 0;}
    out[n]=0; return fclose(f)==0;
}
static int write_text(const char *path,const char *text){
    FILE *f=fopen(path,"wb"); size_t n=strlen(text);
    if(!f)return 0;
    if(fwrite(text,1,n,f)!=n){fclose(f);return 0;}
    return fclose(f)==0;
}
static int append_path(char *out,size_t capacity,const char *base,const char *suffix){
    size_t a=strlen(base),b=strlen(suffix);
    if(a+b+1>capacity)return 0;
    memcpy(out,base,a);memcpy(out+a,suffix,b+1);return 1;
}
static void check_and_remove_temp(const char *directory){
    char pattern[4096]; glob_t matches; int result;
    CHECK(append_path(pattern,sizeof pattern,directory,"/.state.pf-tmp-*"));
    memset(&matches,0,sizeof matches);
    result=glob(pattern,0,NULL,&matches);
    CHECK(result==0); CHECK(matches.gl_pathc==1);
    if(result==0)CHECK(unlink(matches.gl_pathv[0])==0);
    globfree(&matches);
}
static void test_identity(const char *vectors){
    FILE *f=fopen(vectors,"r"); char line[2048],path[1100],expected[1200],actual[1200];
    unsigned system; int n;
    CHECK(f!=NULL); if(!f)return;
    while(fgets(line,sizeof line,f)){
        if(line[0]=='#'||line[0]=='\n')continue;
        n=sscanf(line,"%u\t%1099[^\t]\t%1199[^\n]",&system,path,expected);
        CHECK(n==3);
        if(n==3){
            CHECK(pf_storage_game_id(system,path,strlen(path),actual,sizeof actual)==PF_STORAGE_OK);
            CHECK(!strcmp(actual,expected));
        }
    }
    fclose(f);
    CHECK(pf_storage_game_id(PF_STORAGE_SYSTEM_COUNT,"x",1,actual,sizeof actual)==PF_STORAGE_INVALID);
    CHECK(pf_storage_game_id(0,"../x",4,actual,sizeof actual)==PF_STORAGE_INVALID);
    CHECK(pf_storage_game_id(0,"",0,actual,sizeof actual)==PF_STORAGE_INVALID);
}
static void test_join(const char *root,const char *outside){
    char out[4096],escape[4096],secret[4096],final_link[4096];
    static const char *bad[]={"","/etc/passwd","../secret","a/../secret","a/./b","a//b","a/","a\\b","a:b"};
    for(size_t i=0;i<sizeof bad/sizeof bad[0];i++)
        CHECK(pf_storage_join(root,bad[i],strlen(bad[i]),out,sizeof out)==PF_STORAGE_INVALID);
    { const char nul_path[]={'a','\0','b'};
      CHECK(pf_storage_join(root,nul_path,sizeof nul_path,out,sizeof out)==PF_STORAGE_INVALID); }
    { char long_path[PF_STORAGE_MAX_RELATIVE+2]; memset(long_path,'x',sizeof long_path);
      CHECK(pf_storage_join(root,long_path,sizeof long_path,out,sizeof out)==PF_STORAGE_INVALID); }
    CHECK(pf_storage_join(root,"safe/file",9,out,sizeof out)==PF_STORAGE_OK);
    CHECK(strstr(out,"safe/file")!=NULL);
    CHECK(pf_storage_join(root,"safe/file",9,out,4)==PF_STORAGE_INVALID);
    CHECK(snprintf(escape,sizeof escape,"%s/escape",root)<(int)sizeof escape);
    CHECK(symlink(outside,escape)==0);
    CHECK(pf_storage_join(root,"escape/secret",13,out,sizeof out)==PF_STORAGE_INVALID);
    CHECK(unlink(escape)==0);
    CHECK(snprintf(secret,sizeof secret,"%s/secret",outside)<(int)sizeof secret);
    CHECK(snprintf(final_link,sizeof final_link,"%s/final-link",root)<(int)sizeof final_link);
    CHECK(write_text(secret,"outside")); CHECK(symlink(secret,final_link)==0);
    CHECK(pf_storage_join(root,"final-link",10,out,sizeof out)==PF_STORAGE_INVALID);
    CHECK(unlink(final_link)==0); CHECK(unlink(secret)==0);
    CHECK(pf_storage_join("/path/that/does/not/exist","x",1,out,sizeof out)==PF_STORAGE_IO);
}
static void test_atomic(const char *root,const char *rom,const char *other_save){
    char target[4096],buf[128],settings[4096]; struct stat st; const char newer[]="complete generation two";
    CHECK(pf_storage_join(root,"settings/state",14,target,sizeof target)==PF_STORAGE_OK);
    CHECK(snprintf(settings,sizeof settings,"%s/settings",root)<(int)sizeof settings);
    CHECK(mkdir(settings,0700)==0);
    CHECK(write_text(target,"generation one"));
    CHECK(pf_storage_atomic_write(target,newer,sizeof newer-1,PF_STORAGE_FAULT_AFTER_TEMP_WRITE)==PF_STORAGE_INTERRUPTED);
    CHECK(read_text(target,buf,sizeof buf)&&!strcmp(buf,"generation one"));
    check_and_remove_temp(settings);
    CHECK(pf_storage_atomic_write(target,newer,sizeof newer-1,PF_STORAGE_FAULT_BEFORE_RENAME)==PF_STORAGE_INTERRUPTED);
    CHECK(read_text(target,buf,sizeof buf)&&!strcmp(buf,"generation one"));
    check_and_remove_temp(settings);
    CHECK(pf_storage_atomic_write(target,newer,sizeof newer-1,PF_STORAGE_FAULT_NONE)==PF_STORAGE_OK);
    CHECK(read_text(target,buf,sizeof buf)&&!strcmp(buf,newer));
    CHECK(lstat(target,&st)==0&&!S_ISLNK(st.st_mode));
    CHECK(pf_storage_atomic_write("/path/that/does/not/exist/state",newer,sizeof newer-1,PF_STORAGE_FAULT_NONE)==PF_STORAGE_IO);
    /* An explicit read-only root is not writable even when tests run as root. */
    CHECK(chmod(settings,0555)==0);
    CHECK(pf_storage_atomic_write(target,newer,sizeof newer-1,PF_STORAGE_FAULT_NONE)==PF_STORAGE_READ_ONLY);
    CHECK(chmod(settings,0700)==0);
    /* Storage helpers only write the designated user-data target; ROM and
       another application's save remain byte-identical. */
    CHECK(write_text(rom,"synthetic immutable ROM"));
    CHECK(write_text(other_save,"another app save"));
    CHECK(pf_storage_atomic_write(target,"owned save",10,PF_STORAGE_FAULT_NONE)==PF_STORAGE_OK);
    CHECK(read_text(rom,buf,sizeof buf)&&!strcmp(buf,"synthetic immutable ROM"));
    CHECK(read_text(other_save,buf,sizeof buf)&&!strcmp(buf,"another app save"));
}
int main(int argc,char **argv){
    char base[4096],root[4096],outside[4096],rom[4096],other[4096];
    const char *tmp=getenv("TMPDIR"); char pattern[4096];
    if(argc!=2){fprintf(stderr,"usage: storage-test IDENTITY_VECTORS\n");return 2;}
    if(!tmp||!*tmp)tmp="/tmp";
    if(snprintf(pattern,sizeof pattern,"%s/pf-storage-XXXXXX",tmp)>=(int)sizeof pattern)return 2;
    { int temp_fd=mkstemp(pattern);
      if(temp_fd<0||close(temp_fd)||unlink(pattern)||mkdir(pattern,0700)){perror("temporary directory");return 2;} }
    snprintf(base,sizeof base,"%s",pattern);
    CHECK(append_path(root,sizeof root,base,"/user"));
    CHECK(append_path(outside,sizeof outside,base,"/outside"));
    CHECK(append_path(rom,sizeof rom,base,"/rom.bin"));
    CHECK(append_path(other,sizeof other,base,"/other-save"));
    CHECK(mkdir(root,0700)==0); CHECK(mkdir(outside,0700)==0);
    CHECK(write_text(rom,"placeholder")); CHECK(write_text(other,"placeholder"));
    test_identity(argv[1]); test_join(root,outside); test_atomic(root,rom,other);
    /* Clean up every test-created entry in-process. */
    { char p[4096],settings[4096];
      CHECK(append_path(p,sizeof p,root,"/settings/state")); CHECK(unlink(p)==0);
      CHECK(append_path(settings,sizeof settings,root,"/settings")); CHECK(rmdir(settings)==0);
      CHECK(rmdir(root)==0); CHECK(rmdir(outside)==0); CHECK(unlink(rom)==0); CHECK(unlink(other)==0); CHECK(rmdir(base)==0); }
    printf("storage-test: %d failure(s), %d assertion(s)\n",failures,assertions);
    return failures?1:0;
}
