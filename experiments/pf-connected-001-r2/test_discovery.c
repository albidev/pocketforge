#define _POSIX_C_SOURCE 200809L
#define _LARGEFILE64_SOURCE 1
#include "usb_discovery.h"
#include "../../firmware/esp32/gateway/wifi_detail_wire.h"
#include <string.h>
#include "stock_stat.h"
#include <fcntl.h>
#include <unistd.h>
#include <assert.h>
#include <errno.h>
#include <stdio.h>
static void check(const char *root,const char *name,pf_usb_state inv,pf_usb_state candidate,
                  pf_usb_state binding,pf_usb_state node,pf_usb_state cls,
                  pf_usb_state driver,pf_usb_state module){
    char usb[512],dev[512],drivers[512],modules[512];
    int a=snprintf(usb,sizeof usb,"%s/%s/usb",root,name);
    int b=snprintf(dev,sizeof dev,"%s/%s/dev",root,name);
    int c=snprintf(drivers,sizeof drivers,"%s/%s/drivers",root,name);
    int d=snprintf(modules,sizeof modules,"%s/%s/modules",root,name);
    assert(a>0&&a<(int)sizeof usb&&b>0&&b<(int)sizeof dev);
    assert(c>0&&c<(int)sizeof drivers&&d>0&&d<(int)sizeof modules);
    pf_usb_snapshot r=pf_usb_discover(usb,dev,drivers,modules);
    printf("fixture %s: actual=%d/%d/%d/%d/%d/%d/%d expected=%d/%d/%d/%d/%d/%d/%d\n",
           name,(int)r.inventory,(int)r.candidate,(int)r.cdc_binding,(int)r.acm_path,
           (int)r.cdc_interface,(int)r.cdc_driver,(int)r.cdc_module,
           (int)inv,(int)candidate,(int)binding,(int)node,(int)cls,(int)driver,(int)module);
    fflush(stdout);
    assert(r.inventory==inv&&r.candidate==candidate&&r.cdc_binding==binding&&r.acm_path==node);
    assert(r.cdc_interface==cls&&r.cdc_driver==driver&&r.cdc_module==module);
}
#define P PF_USB_PRESENT
#define A PF_USB_ABSENT
#define U PF_USB_UNKNOWN
#define X PF_USB_UNAVAILABLE
static void check_usbfs(const char *root,const char *name,pf_usb_state tree,pf_usb_state address,
                        pf_usb_state path,pf_usb_state rd,pf_usb_state wr,pf_usb_state descriptor){
    char usb[512],dev[512];
    int a=snprintf(usb,sizeof usb,"%s/%s/usb",root,name);
    int b=snprintf(dev,sizeof dev,"%s/%s/dev",root,name);
    assert(a>0&&a<(int)sizeof usb&&b>0&&b<(int)sizeof dev);
    pf_usb_snapshot r=pf_usb_discover(usb,dev,NULL,NULL);
    printf("usbfs fixture %s: %d/%d/%d/%d/%d/%d\n",name,(int)r.usbfs_root,
        (int)r.usbfs_address,(int)r.usbfs_path,(int)r.usbfs_read,(int)r.usbfs_write,(int)r.usbfs_descriptor);
    fflush(stdout);
    assert(r.usbfs_root==tree&&r.usbfs_address==address&&r.usbfs_path==path);
    assert(r.usbfs_read==rd&&r.usbfs_write==wr&&r.usbfs_descriptor==descriptor);
}
static void check_probe(const char *root,const char *name,pf_usb_state node){
    char usb[512],dev[512];
    int a=snprintf(usb,sizeof usb,"%s/%s/usb",root,name);
    int b=snprintf(dev,sizeof dev,"%s/%s/dev",root,name);
    assert(a>0&&a<(int)sizeof usb&&b>0&&b<(int)sizeof dev);
    pf_usb_snapshot r=pf_usb_discover(usb,dev,NULL,NULL);
    assert(r.usbfs_node_match==PF_USB_UNTESTED&&r.usbfs_open==PF_USB_UNTESTED);
    r=pf_usb_probe(usb,dev,NULL,NULL);
    assert(r.usbfs_node_match==node);
    assert(r.usbfs_open==PF_USB_UNTESTED&&r.usbfs_header_match==PF_USB_UNTESTED&&r.usbfs_closed==PF_USB_UNTESTED);
    assert(r.usbfs_live_descriptor==PF_USB_UNTESTED);
    r=pf_usb_live_descriptor(usb,dev,NULL,NULL);
    assert(r.usbfs_node_match==node&&r.usbfs_open==PF_USB_UNTESTED);
    assert(r.usbfs_live_descriptor==PF_USB_UNTESTED&&r.usbfs_closed==PF_USB_UNTESTED);
}
#if defined(__linux__)
static void check_stat_abi(const char *root){
    char path[512];
    int n=snprintf(path,sizeof path,"%s/match/dev/bus/usb/001/007",root);
    assert(n>0&&n<(int)sizeof path);
    struct stat64 a,b;
    assert(pf_lstat64(path,&a)==0&&S_ISREG(a.st_mode));
    int fd=open(path,O_RDONLY);
    assert(fd>=0);
    assert(pf_fstat64(fd,&b)==0&&S_ISREG(b.st_mode));
    assert(a.st_ino==b.st_ino&&a.st_dev==b.st_dev&&a.st_mode==b.st_mode);
    assert(close(fd)==0);
    n=snprintf(path,sizeof path,"%s/usbfs-symlink/dev/bus/usb/001/007",root);
    assert(n>0&&n<(int)sizeof path);
    assert(pf_lstat64(path,&a)==0&&S_ISLNK(a.st_mode));
    puts("PASS stat ABI wrappers on synthetic regular file and symlink");
}
#endif
static void check_led_metadata(const char *root,const char *name,pf_usb_state iface,pf_usb_state node){
    char usb[512],dev[512];
    int a=snprintf(usb,sizeof usb,"%s/%s/usb",root,name);
    int b=snprintf(dev,sizeof dev,"%s/%s/dev",root,name);
    assert(a>0&&a<(int)sizeof usb&&b>0&&b<(int)sizeof dev);
    pf_usb_snapshot r=pf_usb_led_test(usb,dev,NULL,NULL);
    assert(r.led_interface==iface&&r.usbfs_node_match==node);
    assert(r.usbfs_open==PF_USB_UNTESTED&&r.led_claim==PF_USB_UNTESTED);
    assert(r.led_request==PF_USB_UNTESTED&&r.led_ack==PF_USB_UNTESTED&&r.led_release==PF_USB_UNTESTED);
}
static void check_led_preflight_detail(void){
    assert(pf_usb_led_preflight_detail(-1,ETIMEDOUT)==PF_LED_DETAIL_PREFLIGHT_EMPTY);
    assert(pf_usb_led_preflight_detail(0,0)==PF_LED_DETAIL_PREFLIGHT_ZERO);
    assert(pf_usb_led_preflight_detail(0,ETIMEDOUT)==PF_LED_DETAIL_PREFLIGHT_ZERO);
    assert(pf_usb_led_preflight_detail(1,0)==PF_LED_DETAIL_PREFLIGHT_DATA);
    assert(pf_usb_led_preflight_detail(64,ETIMEDOUT)==PF_LED_DETAIL_PREFLIGHT_DATA);
    assert(pf_usb_led_preflight_detail(-1,EIO)==PF_LED_DETAIL_PREFLIGHT_ERROR);
    assert(pf_usb_led_preflight_detail(-1,ENODEV)==PF_LED_DETAIL_PREFLIGHT_ERROR);
    puts("PASS LED preflight classification (7/7)");
}
static void check_led_zero_policy(void){
    static const unsigned char ack[]="OK LED SCHEDULED\n";
    static const unsigned char other[]="unrelated";
    assert(pf_usb_led_recheck_zero(PF_LED_DETAIL_PREFLIGHT_ZERO,1));
    assert(!pf_usb_led_recheck_zero(PF_LED_DETAIL_PREFLIGHT_ZERO,2));
    assert(!pf_usb_led_recheck_zero(PF_LED_DETAIL_PREFLIGHT_EMPTY,1));
    assert(!pf_usb_led_recheck_zero(PF_LED_DETAIL_PREFLIGHT_DATA,1));
    assert(!pf_usb_led_recheck_zero(PF_LED_DETAIL_PREFLIGHT_ERROR,1));
    assert(!pf_usb_led_recheck_zero(PF_LED_DETAIL_PREFLIGHT_PRIOR_ACK,1));
    assert(pf_usb_led_residual_detail(ack,sizeof ack-1)==PF_LED_DETAIL_PREFLIGHT_PRIOR_ACK);
    assert(pf_usb_led_residual_detail(ack,sizeof ack-2)==PF_LED_DETAIL_PREFLIGHT_DATA);
    assert(pf_usb_led_residual_detail(other,sizeof other-1)==PF_LED_DETAIL_PREFLIGHT_DATA);
    assert(pf_usb_led_residual_detail(NULL,0)==PF_LED_DETAIL_PREFLIGHT_DATA);
    puts("PASS LED zero-length recheck and residual classification (10/10)");
}
static void check_led_session_policy(void){
    /* Synthetic classifications only: no USB transfers. */
    const pf_led_detail data=PF_LED_DETAIL_PREFLIGHT_DATA;
    const pf_led_detail zero=PF_LED_DETAIL_PREFLIGHT_ZERO;
    const pf_led_detail empty=PF_LED_DETAIL_PREFLIGHT_EMPTY;
    const pf_led_detail error=PF_LED_DETAIL_PREFLIGHT_ERROR;
    const pf_led_detail old=PF_LED_DETAIL_PREFLIGHT_PRIOR_ACK;
    assert(pf_usb_led_preflight_action(empty,1,0)==PF_LED_PREFLIGHT_SEND);
    assert(pf_usb_led_preflight_action(zero,1,0)==PF_LED_PREFLIGHT_READ);
    assert(pf_usb_led_preflight_action(empty,2,0)==PF_LED_PREFLIGHT_SEND);
    assert(pf_usb_led_preflight_action(zero,2,0)==PF_LED_PREFLIGHT_STOP);
    assert(pf_usb_led_preflight_action(data,1,1)==PF_LED_PREFLIGHT_READ);
    assert(pf_usb_led_preflight_action(data,2,1)==PF_LED_PREFLIGHT_READ);
    assert(pf_usb_led_preflight_action(zero,3,1)==PF_LED_PREFLIGHT_READ);
    assert(pf_usb_led_preflight_action(empty,4,1)==PF_LED_PREFLIGHT_PREPARED);
    assert(pf_usb_led_preflight_action(empty,5,1)==PF_LED_PREFLIGHT_PREPARED);
    assert(pf_usb_led_preflight_action(data,5,1)==PF_LED_PREFLIGHT_STOP);
    assert(pf_usb_led_preflight_action(zero,5,1)==PF_LED_PREFLIGHT_STOP);
    assert(pf_usb_led_preflight_action(error,2,1)==PF_LED_PREFLIGHT_STOP);
    assert(pf_usb_led_preflight_action(error,1,0)==PF_LED_PREFLIGHT_STOP);
    assert(pf_usb_led_preflight_action(old,1,1)==PF_LED_PREFLIGHT_READ);
    assert(pf_usb_led_preflight_action(empty,2,1)==PF_LED_PREFLIGHT_PREPARED);
    assert(pf_usb_led_preflight_action(empty,0,0)==PF_LED_PREFLIGHT_STOP);
    assert(pf_usb_led_preflight_action(empty,6,0)==PF_LED_PREFLIGHT_STOP);
    puts("PASS LED session preparation policy (17/17)");
}
static void check_net_report(void){
    static const char *valid[]={"NET 0 0 0\n","NET 1 0 0\n","NET 1 1 0\n","NET 1 1 1\n"};
    static const char *invalid[]={"NET 0 1 0\n","NET 0 0 1\n","NET 1 0 1\n",
        "NET 0 1 1\n","NET 2 1 1\n","NET 1 1 1","NET 1 1 1\r\n",
        "NET 1 1 1\nX","NET 1  1 1\n","OK LED SCHEDULED\n",""};
    pf_net_report r;
    for(unsigned i=0;i<4;i++){
        assert(pf_net_report_parse((const unsigned char*)valid[i],10,&r));
        assert(r.associated==(i>=1?PF_CONN_UP:PF_CONN_DOWN));
        assert(r.ip==(i>=2?PF_CONN_UP:PF_CONN_DOWN));
        assert(r.tailnet==(i>=3?PF_CONN_UP:PF_CONN_DOWN));
    }
    for(unsigned i=0;i<sizeof invalid/sizeof invalid[0];i++){
        r=(pf_net_report){PF_CONN_UP,PF_CONN_UP,PF_CONN_UP};
        size_t n=0;while(invalid[i][n])++n;
        assert(!pf_net_report_parse((const unsigned char*)invalid[i],n,&r));
        assert(r.associated==PF_CONN_UNKNOWN&&r.ip==PF_CONN_UNKNOWN&&r.tailnet==PF_CONN_UNKNOWN);
    }
    assert(!pf_net_report_parse(NULL,10,&r));
    assert(!pf_net_report_parse((const unsigned char*)valid[0],10,NULL));
    puts("PASS fixed NET report parser (4 valid, 13 invalid)");
}
static void check_wifi_detail(void){
    char frame[64];
    pf_net_report r;pf_wifi_detail d;
    assert(pf_wifi_detail_encode(frame,sizeof frame,1,1,1,42,1,0xc0a80169,0xc0a80101,0xffffff00,0xc0a80101));
    assert(strlen(frame)==PF_WIFI_DETAIL_WIRE_LEN);
    assert(pf_wifi_detail_parse((const unsigned char*)frame,strlen(frame),&r,&d));
    assert(r.associated==PF_CONN_UP&&r.ip==PF_CONN_UP&&r.tailnet==PF_CONN_UP);
    assert(d.ip==0xc0a80169&&d.gateway==0xc0a80101&&d.mask==0xffffff00&&d.dns==0xc0a80101&&d.rssi==42&&d.auth==1);
    assert(!pf_wifi_detail_parse((const unsigned char*)frame,53,&r,&d));
    assert(r.ip==PF_CONN_UNKNOWN&&d.ip==0);
    frame[18]='z';assert(!pf_wifi_detail_parse((const unsigned char*)frame,54,&r,&d));
    assert(pf_wifi_detail_encode(frame,sizeof frame,0,0,0,255,255,0,0,0,0));
    assert(pf_wifi_detail_parse((const unsigned char*)frame,54,&r,&d));
    assert(r.ip==PF_CONN_DOWN&&d.ip==0&&d.rssi==255&&d.auth==255);
    frame[18]='1';assert(!pf_wifi_detail_parse((const unsigned char*)frame,54,&r,&d));
    assert(!pf_wifi_detail_encode(frame,sizeof frame,0,1,0,255,255,0,0,0,0));
    assert(!pf_wifi_detail_encode(frame,sizeof frame,1,0,0,42,1,1,0,0,0));
    assert(!pf_wifi_detail_encode(frame,54,1,0,0,42,1,0,0,0,0));
    assert(!pf_wifi_detail_parse(NULL,54,&r,&d));
    assert(!pf_wifi_detail_parse((const unsigned char*)"ERR COMMAND\n",12,&r,&d));
    puts("PASS fixed Wi-Fi detail wire roundtrip and rejection");
}
typedef struct {
    const unsigned char *parts[4];int sizes[4];unsigned calls;
} status_reply_fixture;
static int status_reply_read(void *context,unsigned char *out,size_t cap,unsigned timeout){
    status_reply_fixture *f=context;
    assert(f->calls<4&&cap==64&&timeout==(f->calls?50u:400u));
    unsigned i=f->calls++;
    if(f->sizes[i]>0&&(size_t)f->sizes[i]<=cap)memcpy(out,f->parts[i],(size_t)f->sizes[i]);
    return f->sizes[i];
}
static void check_continuous_drain(void){
    assert(pf_status_continuous_preflight_action(PF_LED_DETAIL_PREFLIGHT_EMPTY,1,0)==PF_LED_PREFLIGHT_SEND);
    assert(pf_status_continuous_preflight_action(PF_LED_DETAIL_PREFLIGHT_ZERO,1,0)==PF_LED_PREFLIGHT_READ);
    assert(pf_status_continuous_preflight_action(PF_LED_DETAIL_PREFLIGHT_ZERO,2,0)==PF_LED_PREFLIGHT_STOP);
    for(unsigned i=1;i<PF_STATUS_CONTINUOUS_DRAIN_READS;i++){
        assert(pf_status_continuous_preflight_action(PF_LED_DETAIL_PREFLIGHT_DATA,i,1)==PF_LED_PREFLIGHT_READ);
        assert(pf_status_continuous_preflight_action(PF_LED_DETAIL_PREFLIGHT_ERROR,i,1)==PF_LED_PREFLIGHT_STOP);
    }
    assert(pf_status_continuous_preflight_action(PF_LED_DETAIL_PREFLIGHT_EMPTY,12,1)==PF_LED_PREFLIGHT_PREPARED);
    assert(pf_status_continuous_preflight_action(PF_LED_DETAIL_PREFLIGHT_DATA,12,1)==PF_LED_PREFLIGHT_STOP);
    assert(pf_status_continuous_preflight_action(PF_LED_DETAIL_PREFLIGHT_EMPTY,13,1)==PF_LED_PREFLIGHT_STOP);
    assert(pf_usb_led_preflight_action(PF_LED_DETAIL_PREFLIGHT_DATA,5,1)==PF_LED_PREFLIGHT_STOP);
    puts("PASS continuous status drain budget: bounded quiet, dirty and error paths");
}
static void check_status_reply_stream(void){
    char frame[64];
    pf_net_report n;pf_wifi_detail d;
    assert(pf_wifi_detail_encode(frame,sizeof frame,1,1,1,77,1,0xc0a80169,0xc0a80101,0xffffff00,0xc0a80101));
    const unsigned char *p=(const unsigned char *)frame;
    for(unsigned cut=1;cut<54;cut++){
        status_reply_fixture f={.parts={p,p+cut},.sizes={(int)cut,54-(int)cut}};
        assert(pf_status_reply_collect(status_reply_read,&f,1,&n,&d)==PF_NET_VALID);
        assert(f.calls==2&&d.rssi==77&&n.ip==PF_CONN_UP);
    }
    status_reply_fixture four={.parts={p,p+12,p+25,p+39},.sizes={12,13,14,15}};
    assert(pf_status_reply_collect(status_reply_read,&four,1,&n,&d)==PF_NET_VALID&&four.calls==4);
    status_reply_fixture zero={.parts={p,0,p+27},.sizes={27,0,27}};
    assert(pf_status_reply_collect(status_reply_read,&zero,1,&n,&d)==PF_NET_VALID&&zero.calls==3);
    status_reply_fixture short_read={.parts={p},.sizes={27,-1}};
    assert(pf_status_reply_collect(status_reply_read,&short_read,1,&n,&d)==PF_NET_INVALID_REPLY&&d.ip==0);
    status_reply_fixture exhausted={.parts={p,p+1,p+2,p+3},.sizes={1,1,1,1}};
    assert(pf_status_reply_collect(status_reply_read,&exhausted,1,&n,&d)==PF_NET_INVALID_REPLY&&exhausted.calls==4);
    status_reply_fixture io={.sizes={-1}};
    assert(pf_status_reply_collect(status_reply_read,&io,1,&n,&d)==PF_NET_IO_ERROR);
    frame[54]='X';
    status_reply_fixture trailing={.parts={p},.sizes={55}};
    assert(pf_status_reply_collect(status_reply_read,&trailing,1,&n,&d)==PF_NET_INVALID_REPLY&&d.ip==0);
    frame[18]='z';
    status_reply_fixture invalid={.parts={p,p+20},.sizes={20,34}};
    assert(pf_status_reply_collect(status_reply_read,&invalid,1,&n,&d)==PF_NET_INVALID_REPLY&&d.ip==0);
    status_reply_fixture net={.parts={(const unsigned char*)"NET 1",(const unsigned char*)" 1 1\n"},.sizes={5,5}};
    assert(pf_status_reply_collect(status_reply_read,&net,0,&n,&d)==PF_NET_VALID&&n.tailnet==PF_CONN_UP);
    status_reply_fixture unsupported={.parts={(const unsigned char*)"ERR ",(const unsigned char*)"COMMAND\n"},.sizes={4,8}};
    assert(pf_status_reply_collect(status_reply_read,&unsupported,1,&n,&d)==PF_NET_UNSUPPORTED);
    puts("PASS fixed status stream: all 53 split points, bounded fragments, strict rejection");
}
static void check_net_rejection(const char *root,const char *name){
    char usb[512],dev[512];
    int a=snprintf(usb,sizeof usb,"%s/%s/usb",root,name);
    int b=snprintf(dev,sizeof dev,"%s/%s/dev",root,name);
    assert(a>0&&a<(int)sizeof usb&&b>0&&b<(int)sizeof dev);
    pf_usb_snapshot r=pf_usb_net_status(usb,dev,NULL,NULL);
    assert(r.net_result==PF_NET_UNAVAILABLE);
    assert(r.net.associated==PF_CONN_UNKNOWN&&r.net.ip==PF_CONN_UNKNOWN&&r.net.tailnet==PF_CONN_UNKNOWN);
    assert(r.usbfs_open==PF_USB_UNTESTED);
    r=pf_usb_wifi_detail(usb,dev,NULL,NULL);
    assert(r.net_result==PF_NET_UNAVAILABLE&&r.wifi_detail.ip==0);
    assert(r.usbfs_open==PF_USB_UNTESTED);
}
static void check_led_ack(void){
    static const unsigned char ack[]="OK LED SCHEDULED\n";
    static const unsigned char busy[]="ERR LED_BUSY\n";
    assert(pf_usb_led_ack_matches(ack,sizeof ack-1));
    assert(!pf_usb_led_ack_matches(ack,sizeof ack-2));
    assert(!pf_usb_led_ack_matches(ack,sizeof ack));
    assert(!pf_usb_led_ack_matches(busy,sizeof busy-1));
    assert(!pf_usb_led_ack_matches(NULL,0));
}
static void check_headers(void){
    const unsigned char expected[18]={18,1,0,2,0,0,0,64,0x3a,0x30,1,0x10,0,1,1,2,3,1};
    unsigned char other[18]={18,1,0,2,0,0,0,64,0x3a,0x30,1,0x10,0,1,1,2,3,2};
    assert(pf_usb_header_matches(expected,expected,18));
    assert(!pf_usb_header_matches(expected,expected,17));
    assert(!pf_usb_header_matches(expected,other,18));
    assert(!pf_usb_header_matches(expected,NULL,18));
}
int main(int argc,char **argv){
    assert(argc==2);
    check(argv[1],"missing",X,U,U,X,U,X,X);
    check(argv[1],"empty",P,A,U,A,U,A,A);
    check(argv[1],"unrelated",P,A,U,A,U,A,A);
    check(argv[1],"partial",U,U,U,A,U,A,A);
    check(argv[1],"match",P,P,P,P,P,P,P);
    check(argv[1],"node-only",P,A,U,P,U,A,A);
    check(argv[1],"other-driver",P,P,A,A,A,A,A);
    check(argv[1],"unbound",P,P,U,A,P,P,A);
    check(argv[1],"malformed-class",P,P,U,A,U,A,A);
    check(argv[1],"driver-only",P,A,U,A,U,P,A);
    check(argv[1],"module-only",P,A,U,A,U,A,P);
    check_usbfs(argv[1],"missing",X,U,U,U,U,U);
    check_usbfs(argv[1],"empty",A,U,U,U,U,U);
    check_usbfs(argv[1],"match",P,P,P,P,P,P);
    check_usbfs(argv[1],"usbfs-missing-node",P,P,A,U,U,P);
    check_usbfs(argv[1],"usbfs-invalid-address",P,U,U,U,U,P);
    check_usbfs(argv[1],"usbfs-bad-descriptor",P,P,P,P,P,U);
    check_usbfs(argv[1],"usbfs-ambiguous",P,U,U,U,U,U);
    check_usbfs(argv[1],"usbfs-partial",P,U,U,U,U,U);
#if defined(__linux__)
    check_stat_abi(argv[1]);
    check_probe(argv[1],"match",A);
    check_probe(argv[1],"usbfs-symlink",A);
#else
    check_probe(argv[1],"match",X);
    check_probe(argv[1],"usbfs-symlink",X);
#endif
    check_probe(argv[1],"usbfs-missing-node",U);
    check_probe(argv[1],"usbfs-ambiguous",U);
    check_probe(argv[1],"usbfs-bad-descriptor",U);
    check_headers();check_led_ack();check_led_preflight_detail();check_led_zero_policy();check_led_session_policy();check_net_report();check_wifi_detail();check_status_reply_stream();check_continuous_drain();
    check_net_rejection(argv[1],"led-cdc");
    check_net_rejection(argv[1],"led-vendor");
    check_net_rejection(argv[1],"usbfs-ambiguous");
    check_net_rejection(argv[1],"missing");
    puts("PASS fixed NET status synthetic rejection (4/4)");
#if defined(__linux__)
    check_led_metadata(argv[1],"led-cdc",P,A);
    check_led_metadata(argv[1],"led-vendor",U,U);
    check_led_metadata(argv[1],"led-truncated",U,U);
#else
    check_led_metadata(argv[1],"led-cdc",X,U);
    check_led_metadata(argv[1],"led-vendor",X,U);
    check_led_metadata(argv[1],"led-truncated",X,U);
#endif
    puts("PASS LED metadata rejection and fixed ACK tests");
    puts("PASS eleven CDC, eight USBFS, five node probe and five live probe rejection cases, header matching");return 0;
}
