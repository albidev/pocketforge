#define R5_TEST
#include "relay.c"
#include "mock_usb.h"

void simulated_frontend(unsigned);
void saturated(void);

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
