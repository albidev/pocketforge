#define R5_TEST
#include "relay.c"
#include <assert.h>
#include <stdarg.h>

void simulated_frontend(unsigned);
void saturated(void);
static enum { NORMAL, REVERSE, STALE, PROTECTED, OFFLINE, LOST, SHORT_WRITE,
              STUCK, BAD_BANNER, BAD_CLOSE, FAILED_RELEASE, GAP, LOGGED, FLOOD,
              OVERSIZE, DUPLICATE, EMBEDDED, BAD_PREFIX, LOGGED_HANDSHAKE } mode;
static unsigned sends, opens, closes, releases, reads;
static const char *answer;
static char output[128];
#define LOG_ROW "\033[0;32mI (2019) synthetic: abcdefghijklmnopqrstuvwxyz0123456789abcdefghijklmnop\033[0m\r\n"
#define FOUR LOG_ROW LOG_ROW LOG_ROW LOG_ROW
#define EIGHT FOUR FOUR
#define LONG_TEXT "0123456789012345678901234567890123456789012345678901234567890123"
#define BLOCK LONG_TEXT LONG_TEXT LONG_TEXT LONG_TEXT

#ifndef R5_SPLIT
static unsigned starts;
int __wrap_poll(struct pollfd *set, nfds_t count, int wait)
{
    assert(count==1 && wait==20000);
    if (!starts++) {
        if (mode==GAP) {
            void r5_mark(enum r5_event);
            r5_mark(LOAD_FAILED);
        } else simulated_frontend(mode==REVERSE ? 0 : 2);
    }
    set->revents = POLLIN;
    return 1;
}

#endif

int __wrap_ioctl(int fd, unsigned long op, ...)
{
    assert(fd==7);
    if (op==USBDEVFS_CLAIMINTERFACE) return 0;
    if (op==USBDEVFS_RELEASEINTERFACE) {
        ++releases;
        return mode==FAILED_RELEASE ? -1 : 0;
    }
    assert(op==USBDEVFS_BULK);
    va_list ap;
    va_start(ap, op);
    struct usbdevfs_bulktransfer *t=va_arg(ap, struct usbdevfs_bulktransfer *);
    va_end(ap);
    assert(t->timeout && t->timeout<=3000);
    if (t->ep==0x82) {
        if (!reads++) {
            if (mode==STALE) return 1;
            errno=ETIMEDOUT;
            return -1;
        }
        assert(answer && *answer);
        size_t n=strlen(answer);
        size_t limit=(mode==DUPLICATE || mode==OVERSIZE || mode==FLOOD || mode==LOGGED) ? 64 : 3;
        if (n>limit) n=limit;
        assert(n<=t->len);
        memcpy(t->data,answer,n);
        answer+=n;
        return (int)n;
    }
    assert(t->ep==2 && t->len<=24);
    char cmd[25]={0};
    memcpy(cmd,t->data,t->len);
    if (!strcmp(cmd,"HELLO 1\n")) answer=mode==LOGGED_HANDSHAKE ? "W (1) log\nOK 1\n" : "OK 1\n";
    else if (!strcmp(cmd,"CFG MODE\n")) answer=mode==PROTECTED?"CFG PROTECTED\n":"CFG DEVELOPMENT\n";
    else if (!strcmp(cmd,"NET STATUS\n")) answer=mode==OFFLINE?"NET 1 1 0\n":"NET 1 1 1\n";
    else if (!strcmp(cmd,"OPEN\n")) {
        ++opens;
        switch (mode) {
        case LOGGED: answer=FOUR "OK OPEN\n"; break;
        case FLOOD: answer=EIGHT EIGHT EIGHT EIGHT LOG_ROW "OK OPEN\n"; break;
        case OVERSIZE: answer="W (42) " BLOCK BLOCK BLOCK BLOCK "\nOK OPEN\n"; break;
        case DUPLICATE: answer="OK OPEN\nOK OPEN\n"; break;
        case EMBEDDED: answer="I (42) OK OPEN\nERR BUSY\n"; break;
        case BAD_PREFIX: answer="I (x) fake\nOK OPEN\n"; break;
        default: answer="OK OPEN\n";
        }
    }
    else if (!strcmp(cmd,"RECV\n")) answer=mode==BAD_BANNER?"DATA 01020304\n":"DATA 5046350a\n";
    else if (!strcmp(cmd,"CLOSE\n")) { ++closes; answer=mode==BAD_CLOSE?"ERR BUSY\n":mode==LOGGED?LOG_ROW "OK CLOSE\n":"OK CLOSE\n"; }
    else {
        assert(opens==1 && !closes && !strncmp(cmd,"SEND ",5) && t->len==24 && cmd[23]=='\n');
        assert(++sends<=11);
        if (mode==SHORT_WRITE) return 4;
        if (mode==LOST || mode==STUCK) {
            errno=mode==LOST ? ENODEV : ETIMEDOUT;
            return -1;
        }
        for(unsigned j=0;j<9;++j){
            unsigned value;
            assert(sscanf(cmd+5+2*j,"%2x",&value)==1);
            output[(sends-1)*9+j]=(char)value;
        }
        answer="OK SEND\n";
    }
    return (int)t->len;
}

#ifdef R5_SPLIT
/* Run in its own process. Real bind, poll and recv. Only USB is simulated.
 * Never link USB discovery into this fixture. */
int main(int argc, char **argv)
{
    assert(argc==2);
    int idle = !strcmp(argv[1],"idle");
    int reverse = !strcmp(argv[1],"reverse");
    assert(idle || reverse || !strcmp(argv[1],"normal"));
    mode=LOGGED;
    long long start=now_ms();
    assert(start>=0);
    r5_claim(7,1,0x82,2);
    assert(opens==1 && closes==1 && releases==1);
    if (idle) {
        assert(!completed && !sends && now_ms()-start>=19900);
        puts("[PASS] idle relay timed out, closed and released");
    } else {
        assert(completed && sends==11);
        for(unsigned i=1;i<=11;i++){
            unsigned event=reverse && i>=8 ? (i<10 ? i+2 : i-2) : i;
            char want[16];
            assert(snprintf(want,sizeof want,"R5:%02u:%02u\n",i,event)==9);
            assert(!memcmp(want,output+9*(i-1),9));
        }
        puts("[PASS] 11 ordered markers, close and release");
    }
    return 0;
}
#else
int main(void)
{
    simulated_frontend(0); /* absent */
    saturated();
    for (mode=NORMAL; mode<=LOGGED_HANDSHAKE; ++mode) {
        sends=starts=opens=closes=releases=reads=0;
        completed=0;
        memset(output,0,sizeof output);
        r5_claim(7,1,0x82,2);
        assert(completed==(mode==NORMAL || mode==REVERSE || mode==LOGGED));
        assert(releases==1);
        if (mode>=FLOOD && mode<=BAD_PREFIX) assert(opens==1 && !closes && !sends);
        else assert(closes==opens);
        if (mode==STALE || mode==PROTECTED || mode==OFFLINE || mode==LOGGED_HANDSHAKE) assert(!opens);
        if (mode==GAP || mode==BAD_BANNER) assert(!sends);
        if (mode==LOST || mode==SHORT_WRITE || mode==STUCK) assert(sends==1);
        if (completed) {
            assert(sends==11);
            for(unsigned i=1;i<=11;i++){
                unsigned event=i;
                if(mode==REVERSE && i>=8) event=i<10 ? i+2 : i-2;
                char want[16];
                snprintf(want,sizeof want,"R5:%02u:%02u\n",i,event);
                assert(!memcmp(want,output+9*(i-1),9));
            }
            if (mode==NORMAL) {
                FILE *f=fopen("build/wire.txt","wb");
                assert(f && fwrite(output,1,99,f)==99 && !fclose(f));
            }
        }
    }
    puts("[PASS] R5 mock OTG, callback orders, missing/full relay and USB faults");
}

#endif
