#define _POSIX_C_SOURCE 200809L
#define _LARGEFILE64_SOURCE 1
#include "usb_discovery.h"
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include "stock_stat.h"
#include <stdint.h>
#if defined(__linux__)
#include <sys/ioctl.h>
#include <linux/usbdevice_fs.h>
#include <linux/usb/ch9.h>
#endif

#define ENTRY_CAP 128u
#define CANDIDATE_CAP 16u
#define NAME_CAP 64u
#define PATH_CAP 512u

/* Linux O32 readdir can fail with EOVERFLOW for large directory inode
 * numbers (including QEMU's host-backed fixtures). Use the large-inode
 * interface on Linux; the stock libc import must still pass deployment audit.
 * Other hosts retain the native POSIX directory interface. */
#if defined(__linux__)
typedef struct dirent64 pf_dirent;
#define pf_readdir readdir64
#else
typedef struct dirent pf_dirent;
#define pf_readdir readdir
#endif

static int path_join(char out[PATH_CAP],const char *root,const char *name,const char *tail){
    int n=snprintf(out,PATH_CAP,"%s/%s%s",root,name,tail);
    return n>=0&&(size_t)n<PATH_CAP;
}
static int read_hex(const char *root,const char *name,const char *tail,unsigned width,char out[5]){
    char path[PATH_CAP],buf[16];
    if(!path_join(path,root,name,tail))return 0;
    FILE *f=fopen(path,"rb");
    if(!f)return 0;
    int ok=fgets(buf,sizeof buf,f)!=NULL;
    fclose(f);
    if(!ok||strlen(buf)<width)return 0;
    if(buf[width]!='\0'&&!(buf[width]=='\n'&&buf[width+1]=='\0'))return 0;
    for(unsigned i=0;i<width;i++){
        unsigned char c=(unsigned char)buf[i];
        if(c>='A'&&c<='F')c=(unsigned char)(c-'A'+'a');
        if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return 0;
        out[i]=(char)c;
    }
    out[width]='\0';return 1;
}
static int port_name(const char *name){
    return name[0]>='0'&&name[0]<='9';
}
static pf_usb_state acm_paths(const char *dev){
    DIR *d=opendir(dev);
    if(!d)return PF_USB_UNAVAILABLE;
    closedir(d);
    int partial=0;
    for(unsigned i=0;i<8;i++){
        char name[16],path[PATH_CAP];
        snprintf(name,sizeof name,"ttyACM%u",i);
        if(!path_join(path,dev,name,""))return PF_USB_UNKNOWN;
        if(access(path,F_OK)==0)return PF_USB_PRESENT;
        if(errno!=ENOENT&&errno!=ENOTDIR)partial=1;
    }
    return partial?PF_USB_UNKNOWN:PF_USB_ABSENT;
}
/* Report a visible sysfs entry, not proof of kernel build configuration. */
static pf_usb_state registered_entry(const char *root,const char *name){
    if(!root)return PF_USB_UNAVAILABLE;
    DIR *d=opendir(root);
    if(!d)return PF_USB_UNAVAILABLE;
    closedir(d);
    char path[PATH_CAP];
    if(!path_join(path,root,name,""))return PF_USB_UNKNOWN;
    if(access(path,F_OK)==0)return PF_USB_PRESENT;
    return errno==ENOENT?PF_USB_ABSENT:PF_USB_UNKNOWN;
}
/* Metadata only: access() is advisory for the real UID, not proof that
 * opening the USB character device or performing transfers will succeed. */
static pf_usb_state path_access(const char *path,int mode){
    if(access(path,mode)==0)return PF_USB_PRESENT;
    if(errno==ENOENT||errno==ENOTDIR)return PF_USB_ABSENT;
    if(errno==EACCES||errno==EPERM)return mode==F_OK?PF_USB_UNKNOWN:PF_USB_ABSENT;
    return PF_USB_UNKNOWN;
}
static int read_address(const char *root,const char *name,const char *attr,unsigned max,unsigned *out){
    char path[PATH_CAP],buf[16];
    if(!path_join(path,root,name,attr))return 0;
    FILE *f=fopen(path,"rb");
    if(!f)return 0;
    int ok=fgets(buf,sizeof buf,f)!=NULL;
    fclose(f);
    if(!ok)return 0;
    unsigned value=0,i=0;
    for(;buf[i]>='0'&&buf[i]<='9';i++){
        if(i==3)return 0;
        value=value*10u+(unsigned)(buf[i]-'0');
    }
    if(!i||!value||value>max||
       (buf[i]!='\0'&&!(buf[i]=='\n'&&buf[i+1]=='\0')))return 0;
    *out=value;return 1;
}
static pf_usb_state descriptor_header(const char *root,const char *name,unsigned char b[18]){
    char path[PATH_CAP];
    if(!path_join(path,root,name,"/descriptors"))return PF_USB_UNKNOWN;
    FILE *f=fopen(path,"rb");
    if(!f)return errno==ENOENT?PF_USB_ABSENT:PF_USB_UNKNOWN;
    size_t n=fread(b,1,18,f);
    fclose(f);
    if(n!=18||b[0]!=18||b[1]!=1||
       b[8]!=0x3a||b[9]!=0x30||b[10]!=1||b[11]!=0x10)return PF_USB_UNKNOWN;
    return PF_USB_PRESENT;
}
int pf_usb_header_matches(const unsigned char expected[18],const unsigned char *actual,size_t n){
    return expected&&actual&&n==18&&expected[0]==18&&expected[1]==1&&
        expected[8]==0x3a&&expected[9]==0x30&&expected[10]==1&&expected[11]==0x10&&
        memcmp(expected,actual,18)==0;
}
pf_led_detail pf_usb_led_preflight_detail(int result,int error){
    if(result==0)return PF_LED_DETAIL_PREFLIGHT_ZERO;
    if(result>0)return PF_LED_DETAIL_PREFLIGHT_DATA;
    return error==ETIMEDOUT?PF_LED_DETAIL_PREFLIGHT_EMPTY:PF_LED_DETAIL_PREFLIGHT_ERROR;
}
int pf_usb_led_ack_matches(const unsigned char *data,size_t n){
    static const char ack[]="OK LED SCHEDULED\n";
    return data&&n==sizeof ack-1&&memcmp(data,ack,sizeof ack-1)==0;
}
int pf_usb_led_recheck_zero(pf_led_detail detail,unsigned reads){
    return detail==PF_LED_DETAIL_PREFLIGHT_ZERO&&reads==1;
}
pf_led_detail pf_usb_led_residual_detail(const unsigned char *data,size_t n){
    return pf_usb_led_ack_matches(data,n)?PF_LED_DETAIL_PREFLIGHT_PRIOR_ACK:PF_LED_DETAIL_PREFLIGHT_DATA;
}
pf_led_preflight_action pf_usb_led_preflight_action(pf_led_detail detail,unsigned reads,int saw_data){
    if(!reads||reads>PF_LED_PREFLIGHT_MAX_READS)return PF_LED_PREFLIGHT_STOP;
    if(detail==PF_LED_DETAIL_PREFLIGHT_EMPTY)
        return saw_data?PF_LED_PREFLIGHT_PREPARED:PF_LED_PREFLIGHT_SEND;
    if(saw_data){
        if(reads<PF_LED_PREFLIGHT_MAX_READS&&
           (detail==PF_LED_DETAIL_PREFLIGHT_ZERO||detail==PF_LED_DETAIL_PREFLIGHT_DATA||
            detail==PF_LED_DETAIL_PREFLIGHT_PRIOR_ACK))return PF_LED_PREFLIGHT_READ;
        return PF_LED_PREFLIGHT_STOP;
    }
    return pf_usb_led_recheck_zero(detail,reads)?PF_LED_PREFLIGHT_READ:PF_LED_PREFLIGHT_STOP;
}
pf_led_preflight_action pf_status_continuous_preflight_action(pf_led_detail detail,unsigned reads,int saw_data){
    if(!reads||reads>PF_STATUS_CONTINUOUS_DRAIN_READS)return PF_LED_PREFLIGHT_STOP;
    if(detail==PF_LED_DETAIL_PREFLIGHT_EMPTY)
        return saw_data?PF_LED_PREFLIGHT_PREPARED:PF_LED_PREFLIGHT_SEND;
    if(saw_data){
        if(reads<PF_STATUS_CONTINUOUS_DRAIN_READS&&
           (detail==PF_LED_DETAIL_PREFLIGHT_ZERO||detail==PF_LED_DETAIL_PREFLIGHT_DATA||
            detail==PF_LED_DETAIL_PREFLIGHT_PRIOR_ACK))return PF_LED_PREFLIGHT_READ;
        return PF_LED_PREFLIGHT_STOP;
    }
    return pf_usb_led_recheck_zero(detail,reads)?PF_LED_PREFLIGHT_READ:PF_LED_PREFLIGHT_STOP;
}
/* Accept only the complete firmware status line and consistent flags.
 * No identifiers, addresses, credentials or arbitrary text leave this parser. */
int pf_net_report_parse(const unsigned char *data,size_t n,pf_net_report *report){
    if(!report)return 0;
    *report=(pf_net_report){0};
    if(!data||n!=10||memcmp(data,"NET ",4)||data[5]!=' '||
       data[7]!=' '||data[9]!='\n')return 0;
    unsigned a=data[4],i=data[6],t=data[8];
    if((a!='0'&&a!='1')||(i!='0'&&i!='1')||(t!='0'&&t!='1')||
       (i=='1'&&a!='1')||(t=='1'&&i!='1'))return 0;
    report->associated=a=='1'?PF_CONN_UP:PF_CONN_DOWN;
    report->ip=i=='1'?PF_CONN_UP:PF_CONN_DOWN;
    report->tailnet=t=='1'?PF_CONN_UP:PF_CONN_DOWN;
    return 1;
}
static int detail_hex(const unsigned char *s,unsigned n,uint32_t *value){
    uint32_t v=0;
    for(unsigned i=0;i<n;i++){
        unsigned ch=s[i],d;
        if(ch>='0'&&ch<='9')d=ch-'0';
        else if(ch>='a'&&ch<='f')d=ch-'a'+10;
        else return 0;
        v=(v<<4)|d;
    }
    *value=v;return 1;
}
int pf_wifi_detail_parse(const unsigned char *data,size_t n,pf_net_report *net,pf_wifi_detail *detail){
    if(net)*net=(pf_net_report){0};
    if(detail)*detail=(pf_wifi_detail){0};
    if(!net||!detail||!data||n!=54||memcmp(data,"WFD1 ",5)||
       data[6]!=' '||data[8]!=' '||data[10]!=' '||data[14]!=' '||
       data[17]!=' '||data[26]!=' '||data[35]!=' '||data[44]!=' '||data[53]!='\n')return 0;
    unsigned char status[10]={'N','E','T',' ',data[5],' ',data[7],' ',data[9],'\n'};
    pf_net_report r;
    if(!pf_net_report_parse(status,sizeof status,&r))return 0;
    pf_wifi_detail d={0};
    for(unsigned i=11;i<14;i++){
        if(data[i]<'0'||data[i]>'9')return 0;
        d.rssi=d.rssi*10u+(unsigned)(data[i]-'0');
    }
    uint32_t auth;
    if(!detail_hex(data+15,2,&auth)||(auth>4&&auth!=255)||
       (d.rssi>127&&d.rssi!=255)||
       !detail_hex(data+18,8,&d.ip)||!detail_hex(data+27,8,&d.gateway)||
       !detail_hex(data+36,8,&d.mask)||!detail_hex(data+45,8,&d.dns))return 0;
    d.auth=(unsigned)auth;
    if((r.associated!=PF_CONN_UP&&(d.rssi!=255||d.auth!=255))||
       (r.ip!=PF_CONN_UP&&(d.ip||d.gateway||d.mask||d.dns))||
       (r.ip==PF_CONN_UP&&!d.ip))return 0;
    *net=r;*detail=d;return 1;
}
/* USB serial is a byte stream, not a record transport. Assemble only one
 * bounded line after the existing quiet preflight and fixed request. Never
 * search for a valid substring, accept trailing bytes, or resend a request. */
pf_net_result pf_status_reply_collect(pf_status_reply_read read_chunk,void *context,
                                      int wifi_detail,pf_net_report *net,pf_wifi_detail *detail){
    if(net)*net=(pf_net_report){0};
    if(detail)*detail=(pf_wifi_detail){0};
    if(!read_chunk||!net||!detail)return PF_NET_INVALID_REPLY;
    unsigned char line[64],chunk[64];size_t used=0;
    for(unsigned attempt=0;attempt<4;attempt++){
        int n=read_chunk(context,chunk,sizeof chunk,attempt?50u:400u);
        if(n<0)return used?PF_NET_INVALID_REPLY:PF_NET_IO_ERROR;
        if((size_t)n>sizeof chunk||(size_t)n>sizeof line-used)return PF_NET_INVALID_REPLY;
        if(!n)continue;
        const unsigned char *nl=memchr(chunk,'\n',(size_t)n);
        if(nl&&nl!=chunk+n-1)return PF_NET_INVALID_REPLY;
        memcpy(line+used,chunk,(size_t)n);used+=(size_t)n;
        if(nl){
            if(wifi_detail&&used==12&&!memcmp(line,"ERR COMMAND\n",12))return PF_NET_UNSUPPORTED;
            int valid=wifi_detail?pf_wifi_detail_parse(line,used,net,detail):pf_net_report_parse(line,used,net);
            return valid?PF_NET_VALID:PF_NET_INVALID_REPLY;
        }
        if(used>=(wifi_detail?54u:10u))return PF_NET_INVALID_REPLY;
    }
    return PF_NET_INVALID_REPLY;
}
#if defined(__linux__)
/* Only the board's CDC data interface is eligible. A different interface
 * (including JTAG) is never selected. Read bounded cached configuration data. */
static int led_interface(const char *root,const char *name,unsigned *iface,unsigned *in,unsigned *out){
    char path[PATH_CAP];
    unsigned config;
    if(!read_address(root,name,"/bConfigurationValue",255,&config)||
       !path_join(path,root,name,"/descriptors"))return 0;
    FILE *f=fopen(path,"rb");
    if(!f)return 0;
    unsigned char b[512];
    size_t n=fread(b,1,sizeof b,f);
    int complete=feof(f)&&!ferror(f);
    fclose(f);
    if(!complete||n<27||b[0]!=18||b[1]!=1||b[17]!=1)return 0;
    size_t pos=18;
    if(b[pos]!=9||b[pos+1]!=2||b[pos+5]!=config)return 0;
    size_t end=pos+(size_t)b[pos+2]+((size_t)b[pos+3]<<8);
    if(end!=n)return 0;
    pos+=9;
    unsigned count=0,active=0,number=0,ei=0,eo=0,epcount=0;
    for(;pos<end;){
        if(end-pos<2)return 0;
        unsigned len=b[pos],type=b[pos+1];
        if(len<2||len>end-pos)return 0;
        if(type==4){
            if(len<9)return 0;
            active=b[pos+5]==0x0a;
            if(active){
                if(b[pos+3]!=0||b[pos+4]!=2||++count!=1)return 0;
                number=b[pos+2];
            }
        }else if(type==5&&active){
            if(len<7||++epcount>2||(b[pos+3]&3u)!=2u)return 0;
            unsigned ep=b[pos+2];
            if(!(ep&15u)||(ep&0x70u)||b[pos+4]!=64||b[pos+5]!=0)return 0;
            if(ep&0x80u){if(ei)return 0;ei=ep;}
            else {if(eo)return 0;eo=ep;}
        }
        pos+=len;
    }
    if(count!=1||epcount!=2||!ei||!eo)return 0;
    *iface=number;*in=ei;*out=eo;return 1;
}
static void led_once(pf_usb_snapshot *r,int fd,unsigned iface,unsigned in,unsigned out){
    /* This diagnostic cannot accept a payload or select a different device.
     * Do not detach drivers, change control-line state or retry a command. */
    if(ioctl(fd,USBDEVFS_CLAIMINTERFACE,&iface)<0){r->led_claim=PF_USB_UNKNOWN;return;}
    r->led_claim=PF_USB_PRESENT;
    unsigned char reply[64]={0};
    struct usbdevfs_bulktransfer rx={.ep=in,.len=sizeof reply,.timeout=50,.data=reply};
    unsigned reads=0;
    int saw_data=0;
    pf_led_preflight_action action;
    /* Explicit local LED action only. A dirty receive phase is preparation,
     * not a command: discard bounded residual bytes without logging them,
     * and require a separate A press with a fresh preflight to blink. */
    do{
        int got=ioctl(fd,USBDEVFS_BULK,&rx);
        ++reads;
        r->led_detail=pf_usb_led_preflight_detail(got,errno);
        if(got>0){
            saw_data=1;
            if((size_t)got<=sizeof reply)
                r->led_detail=pf_usb_led_residual_detail(reply,(size_t)got);
            else r->led_detail=PF_LED_DETAIL_PREFLIGHT_ERROR;
        }
        action=pf_usb_led_preflight_action(r->led_detail,reads,saw_data);
    }while(action==PF_LED_PREFLIGHT_READ);
    if(action==PF_LED_PREFLIGHT_SEND){
        char fixed[]="LED TEST\n";
        struct usbdevfs_bulktransfer tx={.ep=out,.len=sizeof fixed-1,.timeout=200,.data=fixed};
        int sent=ioctl(fd,USBDEVFS_BULK,&tx);
        r->led_request=sent==(int)(sizeof fixed-1)?PF_USB_PRESENT:sent<0?PF_USB_UNKNOWN:PF_USB_ABSENT;
        if(sent<0)r->led_detail=PF_LED_DETAIL_SEND_ERROR;
        else if(r->led_request!=PF_USB_PRESENT)r->led_detail=PF_LED_DETAIL_SEND_SHORT;
        if(r->led_request==PF_USB_PRESENT){
            rx.timeout=400;
            int got=ioctl(fd,USBDEVFS_BULK,&rx);
            r->led_ack=got<0?PF_USB_UNKNOWN:pf_usb_led_ack_matches(reply,(size_t)got)?PF_USB_PRESENT:PF_USB_ABSENT;
        }
    }else if(action==PF_LED_PREFLIGHT_PREPARED){
        r->led_detail=PF_LED_DETAIL_PREPARED;
        /* No OUT transfer: request and ACK remain UNTESTED. */
    }else{
        if(saw_data&&reads==PF_LED_PREFLIGHT_MAX_READS&&
           r->led_detail!=PF_LED_DETAIL_PREFLIGHT_ERROR)
            r->led_detail=PF_LED_DETAIL_PREP_LIMIT;
        r->led_request=PF_USB_UNKNOWN;
    }
    r->led_release=ioctl(fd,USBDEVFS_RELEASEINTERFACE,&iface)==0?PF_USB_PRESENT:PF_USB_UNKNOWN;
}
/* Separate, fixed read-only board telemetry. No caller-supplied command,
 * automatic retry, network connection or configuration operation. */
#ifdef PF_R2_WALK_TEST
typedef struct {int fd;unsigned ep;} status_rx;
static int status_read_chunk(void *context,unsigned char *data,size_t cap,unsigned timeout){
    status_rx *r=context;
    struct usbdevfs_bulktransfer rx={.ep=r->ep,.len=(unsigned)cap,.timeout=timeout,.data=data};
    return ioctl(r->fd,USBDEVFS_BULK,&rx);
}
#endif
static void net_status_once(pf_usb_snapshot *r,int fd,unsigned iface,unsigned in,unsigned out,int wifi_detail){
    r->net_result=PF_NET_IO_ERROR;
    if(ioctl(fd,USBDEVFS_CLAIMINTERFACE,&iface)<0)return;
    unsigned char reply[64]={0};
    struct usbdevfs_bulktransfer rx={.ep=in,.len=sizeof reply,.timeout=50,.data=reply};
    unsigned reads=0;
    int saw_data=0;
    pf_led_preflight_action action;
    pf_led_detail detail;
    do{
        int got=ioctl(fd,USBDEVFS_BULK,&rx);
        ++reads;
        detail=pf_usb_led_preflight_detail(got,errno);
        if(got>0)saw_data=1;
        if(got>(int)sizeof reply)detail=PF_LED_DETAIL_PREFLIGHT_ERROR;
#ifdef PF_R2_CONTINUOUS_POLL
        action=pf_status_continuous_preflight_action(detail,reads,saw_data);
#else
        action=pf_usb_led_preflight_action(detail,reads,saw_data);
#endif
    }while(action==PF_LED_PREFLIGHT_READ);
    if(action==PF_LED_PREFLIGHT_PREPARED){
        r->net_result=PF_NET_PREPARED;
    }else if(action==PF_LED_PREFLIGHT_SEND){
        char status_request[]="NET STATUS\n";
        char detail_request[]="WIFI DETAIL\n";
        unsigned len=wifi_detail?sizeof detail_request-1:sizeof status_request-1;
        struct usbdevfs_bulktransfer tx={.ep=out,.len=len,.timeout=200,
            .data=wifi_detail?(void*)detail_request:(void*)status_request};
        if(ioctl(fd,USBDEVFS_BULK,&tx)==(int)len){
#ifdef PF_R2_WALK_TEST
            status_rx stream={fd,in};
            r->net_result=pf_status_reply_collect(status_read_chunk,&stream,wifi_detail,&r->net,&r->wifi_detail);
#else
            rx.timeout=400;
            int got=ioctl(fd,USBDEVFS_BULK,&rx);
            if(got>=0){
                if(wifi_detail&&got==12&&!memcmp(reply,"ERR COMMAND\n",12))
                    r->net_result=PF_NET_UNSUPPORTED;
                else{
                    int valid=wifi_detail?pf_wifi_detail_parse(reply,(size_t)got,&r->net,&r->wifi_detail):
                        pf_net_report_parse(reply,(size_t)got,&r->net);
                    r->net_result=valid?PF_NET_VALID:PF_NET_INVALID_REPLY;
                }
            }
#endif
        }
    }else if(saw_data&&
#ifdef PF_R2_CONTINUOUS_POLL
             reads==PF_STATUS_CONTINUOUS_DRAIN_READS&&
#else
             reads==PF_LED_PREFLIGHT_MAX_READS&&
#endif
             detail!=PF_LED_DETAIL_PREFLIGHT_ERROR){
        r->net_result=PF_NET_PREP_LIMIT;
    }
    if(ioctl(fd,USBDEVFS_RELEASEINTERFACE,&iface)!=0){
        r->net=(pf_net_report){0};r->wifi_detail=(pf_wifi_detail){0};
        r->net_result=PF_NET_CLEANUP_UNKNOWN;
    }
}
/* Linux USB device nodes use major 189 and 128 minors per bus.
 * Linux's dev_t encoding for this bounded range, without extra libc helpers. */
static int usb_node_matches(const struct stat64 *st,unsigned bus,unsigned address){
    unsigned minor_number=(bus-1u)*128u+(address-1u);
    uint64_t encoded=(189u<<8)|(minor_number&255u)|((uint64_t)(minor_number&~255u)<<12);
    return S_ISCHR(st->st_mode)&&(uint64_t)st->st_rdev==encoded;
}
#endif
static void probe_header(pf_usb_snapshot *r,const char *path,unsigned bus,unsigned address,
                         const unsigned char expected[18],int live,unsigned iface,unsigned in,unsigned out){
#if defined(__linux__)
    struct stat64 st;
    if(pf_lstat64(path,&st)!=0){r->usbfs_node_match=PF_USB_UNKNOWN;return;}
    if(!usb_node_matches(&st,bus,address)){r->usbfs_node_match=PF_USB_ABSENT;return;}
    r->usbfs_node_match=PF_USB_PRESENT;
    int fd=open(path,(live?O_RDWR:O_RDONLY)|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0){r->usbfs_open=PF_USB_ABSENT;return;}
    r->usbfs_open=PF_USB_PRESENT;
    /* Recheck the opened node; never read a substituted non-USB file. */
    if(pf_fstat64(fd,&st)!=0)r->usbfs_node_match=PF_USB_UNKNOWN;
    else if(!usb_node_matches(&st,bus,address))r->usbfs_node_match=PF_USB_ABSENT;
    else{
        unsigned char actual[18];
        ssize_t n=read(fd,actual,sizeof actual);
        if(n<0)r->usbfs_header_match=PF_USB_UNKNOWN;
        else r->usbfs_header_match=pf_usb_header_matches(expected,actual,(size_t)n)?PF_USB_PRESENT:PF_USB_ABSENT;
        /* One fixed standard IN descriptor request; never issue arbitrary
         * requests, claim interfaces, change settings, or send app payloads. */
        if(live&&r->usbfs_header_match==PF_USB_PRESENT){
            unsigned char response[18]={0};
            struct usbdevfs_ctrltransfer req={
                .bRequestType=USB_DIR_IN|USB_TYPE_STANDARD|USB_RECIP_DEVICE,
                .bRequest=USB_REQ_GET_DESCRIPTOR,
                .wValue=(USB_DT_DEVICE<<8),.wIndex=0,.wLength=sizeof response,
                .timeout=200,.data=response
            };
            int got=ioctl(fd,USBDEVFS_CONTROL,&req);
            if(got<0)r->usbfs_live_descriptor=PF_USB_UNKNOWN;
            else r->usbfs_live_descriptor=pf_usb_header_matches(expected,response,(size_t)got)?PF_USB_PRESENT:PF_USB_ABSENT;
        }
#ifdef PF_B10_R5_RELAY
        if(live==5&&r->usbfs_live_descriptor==PF_USB_PRESENT){
            extern void r5_claim(int,unsigned,unsigned,unsigned);
            r5_claim(fd,iface,in,out);
        }
#endif
        if(live==2&&r->usbfs_live_descriptor==PF_USB_PRESENT)led_once(r,fd,iface,in,out);
        if((live==3||live==4)&&r->usbfs_live_descriptor==PF_USB_PRESENT)
            net_status_once(r,fd,iface,in,out,live==4);
    }
    r->usbfs_closed=close(fd)==0?PF_USB_PRESENT:PF_USB_UNKNOWN;
    if((live==3||live==4)&&r->usbfs_closed!=PF_USB_PRESENT){
        r->net=(pf_net_report){0};r->wifi_detail=(pf_wifi_detail){0};r->net_result=PF_NET_CLEANUP_UNKNOWN;
    }
#else
    (void)path;(void)bus;(void)address;(void)expected;(void)live;(void)iface;(void)in;(void)out;
    r->usbfs_node_match=PF_USB_UNAVAILABLE;
#endif
}
static void usbfs_metadata(pf_usb_snapshot *r,const char *root,const char *candidate,
                           const char *dev,int probe){
    unsigned bus,address;
    unsigned char expected[18];
    r->usbfs_descriptor=descriptor_header(root,candidate,expected);
    if(!read_address(root,candidate,"/busnum",255,&bus)||
       !read_address(root,candidate,"/devnum",127,&address))return;
    r->usbfs_address=PF_USB_PRESENT;
    if(!dev||r->usbfs_root!=PF_USB_PRESENT)return;
    char path[PATH_CAP],suffix[32];
    int n=snprintf(suffix,sizeof suffix,"bus/usb/%03u/%03u",bus,address);
    if(n<0||(size_t)n>=sizeof suffix||!path_join(path,dev,suffix,""))return;
    r->usbfs_path=path_access(path,F_OK);
    if(r->usbfs_path!=PF_USB_PRESENT)return;
    r->usbfs_read=path_access(path,R_OK);
    r->usbfs_write=path_access(path,W_OK);
    if(probe&&r->usbfs_descriptor==PF_USB_PRESENT){
        unsigned iface=0,in=0,out=0;
        if(probe==3||probe==4||probe==5
#ifdef PF_B10_R5_RELAY
           ||probe==6
#endif
        ){
#if defined(__linux__)
            if(!led_interface(root,candidate,&iface,&in,&out)){
                r->led_interface=PF_USB_UNKNOWN;return;
            }
            r->led_interface=PF_USB_PRESENT;
#else
            r->led_interface=PF_USB_UNAVAILABLE;return;
#endif
        }
        probe_header(r,path,bus,address,expected,probe-1,iface,in,out);
    }
}
static pf_usb_snapshot discover(const char *sys_usb,const char *dev,
                                const char *sys_drivers,const char *sys_modules,int probe){
    pf_usb_snapshot r={
        .inventory=PF_USB_UNAVAILABLE,.candidate=PF_USB_UNKNOWN,
        .cdc_binding=PF_USB_UNKNOWN,.acm_path=PF_USB_UNKNOWN,
        .cdc_interface=PF_USB_UNKNOWN,
        .cdc_driver=registered_entry(sys_drivers,"cdc_acm"),
        .cdc_module=registered_entry(sys_modules,"cdc_acm"),
        .usbfs_root=registered_entry(dev,"bus/usb"),
        .usbfs_address=PF_USB_UNKNOWN,.usbfs_path=PF_USB_UNKNOWN,
        .usbfs_read=PF_USB_UNKNOWN,.usbfs_write=PF_USB_UNKNOWN,
        .usbfs_descriptor=PF_USB_UNKNOWN,
        .usbfs_node_match=probe?PF_USB_UNKNOWN:PF_USB_UNTESTED,
        .usbfs_open=PF_USB_UNTESTED,.usbfs_header_match=PF_USB_UNTESTED,.usbfs_closed=PF_USB_UNTESTED,
        .usbfs_live_descriptor=PF_USB_UNTESTED,
        .led_interface=PF_USB_UNTESTED,.led_claim=PF_USB_UNTESTED,
        .led_request=PF_USB_UNTESTED,.led_ack=PF_USB_UNTESTED,.led_release=PF_USB_UNTESTED,
        .net_result=probe>=4?PF_NET_UNAVAILABLE:PF_NET_NOT_TESTED
    };
    if(dev)r.acm_path=acm_paths(dev);
    if(!sys_usb)return r;
    DIR *d=opendir(sys_usb);
    if(!d)return r;
    char candidates[CANDIDATE_CAP][NAME_CAP];
    unsigned count=0,seen=0;
    int partial=0;
    for(;;){
        errno=0;
        pf_dirent *e=pf_readdir(d);
        if(!e){if(errno)partial=1;break;}
        if(++seen>ENTRY_CAP){partial=1;break;}
        const char *name=e->d_name;
        if(!port_name(name)||strchr(name,':'))continue;
        char vid[5],pid[5];
        if(!read_hex(sys_usb,name,"/idVendor",4,vid)||!read_hex(sys_usb,name,"/idProduct",4,pid)){
            partial=1;continue;
        }
        /* Shared Espressif USB Serial/JTAG VID/PID, not proof of chip identity. */
        if(strcmp(vid,"303a")||strcmp(pid,"1001"))continue;
        if(count==CANDIDATE_CAP||strlen(name)>=NAME_CAP){partial=1;continue;}
        memcpy(candidates[count++],name,strlen(name)+1);
    }
    r.inventory=partial?PF_USB_UNKNOWN:PF_USB_PRESENT;
    r.candidate=count?PF_USB_PRESENT:partial?PF_USB_UNKNOWN:PF_USB_ABSENT;
    if(!count){closedir(d);return r;}
    /* Do not select an arbitrary device when inventory is incomplete or ambiguous. */
    if(count==1&&!partial)usbfs_metadata(&r,sys_usb,candidates[0],dev,probe);
    rewinddir(d);seen=0;
    int bound=0,interfaces=0,uncertain=partial;
    int cdc_control=0,class_uncertain=partial;
    for(;;){
        errno=0;
        pf_dirent *e=pf_readdir(d);
        if(!e){if(errno){uncertain=1;class_uncertain=1;}break;}
        if(++seen>ENTRY_CAP){uncertain=1;class_uncertain=1;break;}
        for(unsigned i=0;i<count;i++){
            size_t n=strlen(candidates[i]);
            if(strncmp(e->d_name,candidates[i],n)||e->d_name[n]!=':')continue;
            interfaces=1;
            char cls[5],sub[5];
            if(!read_hex(sys_usb,e->d_name,"/bInterfaceClass",2,cls)){
                class_uncertain=1;
            }else if(!strcmp(cls,"02")){
                if(!read_hex(sys_usb,e->d_name,"/bInterfaceSubClass",2,sub))
                    class_uncertain=1;
                else if(!strcmp(sub,"02"))cdc_control=1;
            }
            char path[PATH_CAP],target[PATH_CAP];
            if(!path_join(path,sys_usb,e->d_name,"/driver")){uncertain=1;continue;}
            ssize_t len=readlink(path,target,sizeof target-1);
            if(len<0||len>=(ssize_t)(sizeof target-1)){uncertain=1;continue;}
            target[len]='\0';
            const char *last=strrchr(target,'/');
            if(!strcmp(last?last+1:target,"cdc_acm"))bound=1;
        }
    }
    closedir(d);
    r.cdc_binding=bound?PF_USB_PRESENT:interfaces&&!uncertain?PF_USB_ABSENT:PF_USB_UNKNOWN;
    r.cdc_interface=cdc_control?PF_USB_PRESENT:interfaces&&!class_uncertain?PF_USB_ABSENT:PF_USB_UNKNOWN;
    return r;
}

pf_usb_snapshot pf_usb_discover(const char *sys_usb,const char *dev,
                                const char *sys_drivers,const char *sys_modules){
    return discover(sys_usb,dev,sys_drivers,sys_modules,0);
}
pf_usb_snapshot pf_usb_probe(const char *sys_usb,const char *dev,
                             const char *sys_drivers,const char *sys_modules){
    return discover(sys_usb,dev,sys_drivers,sys_modules,1);
}

pf_usb_snapshot pf_usb_live_descriptor(const char *sys_usb,const char *dev,
                                      const char *sys_drivers,const char *sys_modules){
    return discover(sys_usb,dev,sys_drivers,sys_modules,2);
}

pf_usb_snapshot pf_usb_led_test(const char *sys_usb,const char *dev,
                               const char *sys_drivers,const char *sys_modules){
    return discover(sys_usb,dev,sys_drivers,sys_modules,3);
}

pf_usb_snapshot pf_usb_net_status(const char *sys_usb,const char *dev,
                                 const char *sys_drivers,const char *sys_modules){
    return discover(sys_usb,dev,sys_drivers,sys_modules,4);
}

pf_usb_snapshot pf_usb_wifi_detail(const char *sys_usb,const char *dev,
                                  const char *sys_drivers,const char *sys_modules){
    return discover(sys_usb,dev,sys_drivers,sys_modules,5);
}

#ifdef PF_B10_R5_RELAY
/* Only linked into the separate Linux B10 lab executable. */
int r5_discover(void){
    pf_usb_snapshot r=discover("/sys/bus/usb/devices","/dev","/sys/bus/usb/drivers","/sys/module",6);
    return r.usbfs_closed==PF_USB_PRESENT;
}
#endif
