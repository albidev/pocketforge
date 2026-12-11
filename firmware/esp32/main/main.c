#include "../gateway/command_policy.h"
#include "protocol.h"
#include "wifi_profiles.h"
#include "service_profiles.h"
#include "service_health.h"
#include "vault_dispatch.h"
#include "vault_nvs.h"
#include "mbedtls/platform_util.h"
#include "sdkconfig.h"
#include "esp_flash_encrypt.h"
#include "driver/usb_serial_jtag.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_wifi.h"
#include "esp_system.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_system.h"
#include <stdlib.h>
#include <stdio.h>
#include "microlink.h"
#include <stdatomic.h>
#include <string.h>
#include "lwip/inet.h"
#include "lwip/sockets.h"

#if defined(PF_XIAO_LED_LAB) && PF_XIAO_LED_LAB
#if (defined(PF_VAULT_PROVISIONED_BUILD) && PF_VAULT_PROVISIONED_BUILD) || !defined(CONFIG_IDF_TARGET_ESP32S3)
#error LED lab requires an unprotected XIAO ESP32-S3 development build
#endif
#include "driver/gpio.h"
#include "led_lab.h"
#include "wifi_detail_wire.h"
#define PF_XIAO_USER_LED GPIO_NUM_21
static atomic_bool led_lab_busy;
static bool led_lab_ready;
static void led_lab_init(void){
    /* Set the inactive output latch before enabling output. */
    if(gpio_set_level(PF_XIAO_USER_LED,1)!=ESP_OK)return;
    led_lab_ready=gpio_set_direction(PF_XIAO_USER_LED,GPIO_MODE_OUTPUT)==ESP_OK;
}
static void led_lab_task(void *arg){
    (void)arg;
    for(unsigned i=0;i<PF_LED_LAB_STEPS;i++){
        if(gpio_set_level(PF_XIAO_USER_LED,pf_led_lab_level(i))!=ESP_OK)break;
        vTaskDelay(pdMS_TO_TICKS(PF_LED_LAB_STEP_MS));
    }
    (void)gpio_set_level(PF_XIAO_USER_LED,1);
    atomic_store(&led_lab_busy,false);
    vTaskDelete(NULL);
}
static const char *led_lab_start(void){
    if(!led_lab_ready)return "ERR LED_UNAVAILABLE\n";
    if(atomic_exchange(&led_lab_busy,true))return "ERR LED_BUSY\n";
    if(xTaskCreate(led_lab_task,"pf_led_lab",2048,NULL,tskIDLE_PRIORITY+1,NULL)!=pdPASS){
        atomic_store(&led_lab_busy,false);
        return "ERR LED_UNAVAILABLE\n";
    }
    /* Acknowledgement means scheduled, not that the LED was observed. */
    return "OK LED SCHEDULED\n";
}
#endif

typedef struct { char ssid[33]; char password[64]; char ip[16]; uint16_t port; } pf_settings;
static pf_settings settings;
static pf_wifi_profiles profiles;
typedef struct { pf_settings active; pf_wifi_profiles profiles; } pf_config_v2;
static pf_config_v2 persisted;
static bool valid_profiles(const pf_wifi_profiles *p){
    if(p->count>PF_WIFI_PROFILE_MAX||p->active<0||(unsigned)p->active>=p->count)return false;
    for(unsigned i=0;i<p->count;i++){
        if(!memchr(p->entries[i].ssid,0,sizeof p->entries[i].ssid)||
           !memchr(p->entries[i].password,0,sizeof p->entries[i].password)||
           !p->entries[i].ssid[0]||strlen(p->entries[i].password)<8)return false;
    }
    return true;
}
static bool storage_ready;
static pf_service_profiles services;
static bool services_valid;
static atomic_bool wifi_ready;
static atomic_bool scan_done;
static bool scan_pending;
static wifi_ap_record_t scan_records[12];
static uint16_t scan_count;


static bool load_settings(void) {
    nvs_handle_t h;
    if (nvs_open("pf_gateway", NVS_READONLY, &h) != ESP_OK) return false;
    size_t n=sizeof persisted;
    esp_err_t v2=nvs_get_blob(h,"config_v2",&persisted,&n);
    if(v2==ESP_OK&&n==sizeof persisted&&valid_profiles(&persisted.profiles)&&
       memchr(persisted.active.ssid,0,sizeof persisted.active.ssid)&&
       memchr(persisted.active.password,0,sizeof persisted.active.password)&&
       memchr(persisted.active.ip,0,sizeof persisted.active.ip)&&
       !strcmp(persisted.active.ssid,persisted.profiles.entries[persisted.profiles.active].ssid)&&
       !strcmp(persisted.active.password,persisted.profiles.entries[persisted.profiles.active].password)){
        settings=persisted.active;profiles=persisted.profiles;nvs_close(h);return true;
    }
    /* Never resurrect legacy credentials when the current record is corrupt. */
    memset(&persisted,0,sizeof persisted);
    if(v2!=ESP_ERR_NVS_NOT_FOUND){nvs_close(h);return false;}
    n = sizeof(settings);
    esp_err_t e = nvs_get_blob(h, "config_v1", &settings, &n);
    nvs_close(h);
    if (e != ESP_OK || n != sizeof(settings) ||
        !memchr(settings.ssid,0,sizeof settings.ssid) ||
        !memchr(settings.password,0,sizeof settings.password) ||
        !memchr(settings.ip,0,sizeof settings.ip)) {
        memset(&settings,0,sizeof settings); return false;
    }
    int i=pf_wifi_profiles_put(&profiles,settings.ssid,settings.password);
    if(i<0){memset(&settings,0,sizeof settings);return false;}
    pf_wifi_profiles_select(&profiles,(unsigned)i);
    return true;
}

static bool credential_storage_allowed(void){
#if defined(PF_VAULT_PROVISIONED_BUILD) && PF_VAULT_PROVISIONED_BUILD
    const pf_vault_backend *v=pf_vault_nvs_backend();
    return storage_ready&&v->protected_storage(v->ctx)==1;
#else
    return storage_ready;
#endif
}
static bool save_settings(const pf_settings *next) {
    if(!credential_storage_allowed())return false;
    nvs_handle_t h;
    if (!storage_ready || nvs_open("pf_gateway", NVS_READWRITE, &h) != ESP_OK) return false;
    pf_config_v2 candidate={0};
    candidate.active=*next;
    candidate.profiles=profiles;
    int i=pf_wifi_profiles_put(&candidate.profiles,next->ssid,next->password);
    esp_err_t e=ESP_ERR_INVALID_ARG;
    if(i>=0){
        pf_wifi_profiles_select(&candidate.profiles,(unsigned)i);
        e=nvs_set_blob(h,"config_v2",&candidate,sizeof candidate);
        if(e==ESP_OK){
            esp_err_t old=nvs_erase_key(h,"config_v1");
            if(old!=ESP_OK&&old!=ESP_ERR_NVS_NOT_FOUND)e=old;
        }
        if(e==ESP_OK)e=nvs_commit(h);
    }
    nvs_close(h);
    if(e==ESP_OK){persisted=candidate;profiles=candidate.profiles;}
    volatile unsigned char *v=(volatile unsigned char*)&candidate;
    for(size_t k=0;k<sizeof candidate;k++)v[k]=0;
    return e==ESP_OK;
}

/* Reserved authenticated envelope reference. Payload: SSID NUL password. */
static bool secure_wifi_saved;
static int secure_wifi_put(void *ctx,const char *ref,const unsigned char *data,size_t n){
    (void)ctx;
    if(strcmp(ref,"wifi_config")||!data||n<10||n>96)return -1;
    const unsigned char *sep=memchr(data,0,n);
    if(!sep)return -1;
    size_t ssid=(size_t)(sep-data),pass=n-ssid-1;
    if(!ssid||ssid>32||pass<8||pass>63)return -1;
    for(size_t i=0;i<n;i++)if(i!=ssid&&(data[i]<32||data[i]>126))return -1;
    pf_settings next=profiles.count?persisted.active:settings;
    memset(next.ssid,0,sizeof next.ssid);memset(next.password,0,sizeof next.password);
    memcpy(next.ssid,data,ssid);memcpy(next.password,sep+1,pass);
    bool ok=save_settings(&next);
    mbedtls_platform_zeroize(&next,sizeof next);
    if(ok)secure_wifi_saved=true;
    return ok?0:-1;
}
const pf_vault_backend *pf_secure_wifi_backend(void){
    static pf_vault_backend target;
    const pf_vault_backend *v=pf_vault_nvs_backend();
    target=(pf_vault_backend){v->ctx,v->protected_storage,secure_wifi_put,NULL};
    return &target;
}
static bool delete_profile(unsigned index){
    if(!credential_storage_allowed())return false;
    if(index>=profiles.count||profiles.active==(int)index||
       !strcmp(profiles.entries[index].ssid,settings.ssid))return false;
    nvs_handle_t h;
    if(nvs_open("pf_gateway",NVS_READWRITE,&h)!=ESP_OK)return false;
    pf_config_v2 next=persisted;
    next.profiles=profiles;
    if(pf_wifi_profiles_remove(&next.profiles,index)<0){nvs_close(h);return false;}
    esp_err_t e=nvs_set_blob(h,"config_v2",&next,sizeof next);
    if(e==ESP_OK)e=nvs_commit(h);
    nvs_close(h);
    if(e==ESP_OK){persisted=next;profiles=next.profiles;}
    volatile unsigned char *v=(volatile unsigned char*)&next;
    for(size_t i=0;i<sizeof next;i++)v[i]=0;
    return e==ESP_OK;
}

static bool load_services(void){
    nvs_handle_t h;
    esp_err_t open=nvs_open("pf_gateway",NVS_READONLY,&h);
    if(open==ESP_ERR_NVS_NOT_FOUND){memset(&services,0,sizeof services);return true;}
    if(open!=ESP_OK)return false;
    size_t n=sizeof services;
    esp_err_t e=nvs_get_blob(h,"services_v1",&services,&n);
    nvs_close(h);
    if(e==ESP_ERR_NVS_NOT_FOUND){memset(&services,0,sizeof services);return true;}
    if(e!=ESP_OK||n!=sizeof services||services.count>PF_SERVICE_MAX)goto invalid;
    for(unsigned i=0;i<services.count;i++){
        if(pf_service_validate(&services.entries[i])<0)goto invalid;
        for(unsigned j=0;j<i;j++)if(!strcmp(services.entries[i].id,services.entries[j].id))goto invalid;
    }
    return true;
invalid:
    memset(&services,0,sizeof services);return false;
}

static pf_service_profiles service_next;
static pf_service_profile service_pending;
static bool service_edit;
static bool commit_services(void){
    nvs_handle_t h;
    if(!storage_ready||!services_valid||nvs_open("pf_gateway",NVS_READWRITE,&h)!=ESP_OK)return false;
    esp_err_t e=nvs_set_blob(h,"services_v1",&service_next,sizeof service_next);
    if(e==ESP_OK)e=nvs_commit(h);
    nvs_close(h);
    if(e==ESP_OK)services=service_next;
    else services_valid=false;
    return e==ESP_OK;
}
static bool service_field(char *dst,size_t cap,const char *value){
    size_t n=strlen(value);
    if(n>=cap)return false;
    memset(dst,0,cap);memcpy(dst,value,n);return true;
}
static microlink_t *ml;
static const char *service_command(const char *cmd,char *out,size_t cap,bool busy){
    if(!services_valid)return "ERR SERVICE_STORAGE\n";
    if(!strcmp(cmd,"SERVICE LIST")){
        snprintf(out,cap,"SERVICES %u\n",services.count);return out;
    }
    if(!strncmp(cmd,"SERVICE GET ",12)){
        const char *a=cmd+12;
        if(a[0]<'0'||a[0]>'7'||a[1]|| (unsigned)(a[0]-'0')>=services.count)return "ERR SERVICE\n";
        const pf_service_profile *p=&services.entries[a[0]-'0'];
        snprintf(out,cap,"SERVICE %s\n",p->id);return out;
    }
    if(!strncmp(cmd,"SERVICE READ ",13)){
        unsigned index,offset;char field[8],extra;
        if(sscanf(cmd+13,"%u %7s %u %c",&index,field,&offset,&extra)!=3||index>=services.count)return "ERR SERVICE\n";
        const pf_service_profile *p=&services.entries[index];
        const char *value=NULL;char port[6];
        if(!strcmp(field,"ID"))value=p->id;
        else if(!strcmp(field,"NAME"))value=p->name;
        else if(!strcmp(field,"HOST"))value=p->host;
        else if(!strcmp(field,"IP"))value=p->ip;
        else if(!strcmp(field,"PATH"))value=p->path;
        else if(!strcmp(field,"REF"))value=p->credential_ref;
        else if(!strcmp(field,"PORT")){snprintf(port,sizeof port,"%u",(unsigned)p->port);value=port;}
        if(!value)return "ERR SERVICE\n";
        size_t len=strlen(value);
        if(offset>len||cap<80)return "ERR SERVICE\n";
        size_t count=len-offset;if(count>32)count=32;
        int n=snprintf(out,cap,"FIELD %u ",(unsigned)len);
        static const char hex[]="0123456789abcdef";
        for(size_t i=0;i<count;i++){unsigned char v=(unsigned char)value[offset+i];out[n++]=hex[v>>4];out[n++]=hex[v&15];}
        out[n++]='\n';out[n]=0;return out;
    }
    if(busy)return "ERR BUSY\n";
    if(!strncmp(cmd,"SERVICE HEALTH ",15)){
        if(service_edit)return "ERR BUSY\n";
        for(unsigned i=0;i<services.count;i++)
            if(!strcmp(services.entries[i].id,cmd+15))
                return pf_service_health(ml,&services.entries[i]);
        return "ERR SERVICE\n";
    }
    if(!strcmp(cmd,"SERVICE CANCEL")){service_edit=false;memset(&service_pending,0,sizeof service_pending);return "OK SERVICE\n";}
    if(!strncmp(cmd,"SERVICE BEGIN ",14)){
        pf_service_profile next={0};
        if(!service_field(next.id,sizeof next.id,cmd+14)||!next.id[0])return "ERR SERVICE\n";
        for(unsigned i=0;i<services.count;i++)if(!strcmp(services.entries[i].id,next.id)){next=services.entries[i];break;}
        service_pending=next;service_edit=true;return "OK SERVICE\n";
    }
    if(!strncmp(cmd,"SERVICE DELETE ",15)){
        service_next=services;
        if(pf_service_remove(&service_next,cmd+15)<0)return "ERR SERVICE\n";
        return commit_services()?"OK SERVICE\n":"ERR SERVICE_STORAGE\n";
    }
    if(!service_edit)return "ERR SERVICE\n";
    if(!strcmp(cmd,"SERVICE SAVE")){
        service_next=services;
        if(pf_service_put(&service_next,&service_pending)<0)return "ERR SERVICE\n";
        if(!commit_services())return "ERR SERVICE_STORAGE\n";
        service_edit=false;memset(&service_pending,0,sizeof service_pending);return "OK SERVICE\n";
    }
    if(!strncmp(cmd,"SERVICE APPEND ",15)){
        const char *a=cmd+15;char *dst=NULL;size_t capacity=0;
        if(!strncmp(a,"HOST ",5)){dst=service_pending.host;capacity=sizeof service_pending.host;a+=5;}
        else if(!strncmp(a,"PATH ",5)){dst=service_pending.path;capacity=sizeof service_pending.path;a+=5;}
        if(!dst)return "ERR SERVICE\n";
        size_t used=strlen(dst),n=strlen(a);
        if(!n||n>32||used+n>=capacity)return "ERR SERVICE\n";
        memcpy(dst+used,a,n+1);return "OK SERVICE\n";
    }
    if(!strncmp(cmd,"SERVICE SET ",12)){
        const char *a=cmd+12;bool ok=false;
        if(!strncmp(a,"NAME ",5))ok=service_field(service_pending.name,sizeof service_pending.name,a+5);
        else if(!strncmp(a,"HOST ",5))ok=service_field(service_pending.host,sizeof service_pending.host,a+5);
        else if(!strncmp(a,"IP ",3))ok=service_field(service_pending.ip,sizeof service_pending.ip,a+3);
        else if(!strncmp(a,"PATH ",5))ok=service_field(service_pending.path,sizeof service_pending.path,a+5);
        else if(!strncmp(a,"REF ",4))ok=service_field(service_pending.credential_ref,sizeof service_pending.credential_ref,a+4);
        else if(!strncmp(a,"PORT ",5)){
            const char *v=a+5;
            if(*v&&strlen(v)<=5&&strspn(v,"0123456789")==strlen(v)){
                unsigned long port=strtoul(v,NULL,10);
                if(port&&port<=65535){service_pending.port=(uint16_t)port;ok=true;}
            }
        }
        return ok?"OK SERVICE\n":"ERR SERVICE\n";
    }
    return "ERR SERVICE\n";
}

static microlink_tcp_socket_t *stream;
static TickType_t stream_last;

static void wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg; (void)data;
    if (base == WIFI_EVENT && id == WIFI_EVENT_SCAN_DONE) atomic_store(&scan_done,true);
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED)
        atomic_store(&wifi_ready, false);
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP)
        atomic_store(&wifi_ready, true);
}

static esp_err_t network_init(void) {
    esp_err_t e;
    if ((e = esp_netif_init()) != ESP_OK) return e;
    if ((e = esp_event_loop_create_default()) != ESP_OK) return e;
    if (!esp_netif_create_default_wifi_sta()) return ESP_FAIL;
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    if ((e = esp_wifi_init(&init)) != ESP_OK) return e;
    if ((e = esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event, NULL)) != ESP_OK) return e;
    if ((e = esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event, NULL)) != ESP_OK) return e;
    if ((e = esp_wifi_set_storage(WIFI_STORAGE_RAM)) != ESP_OK) return e;
    if ((e = esp_wifi_set_mode(WIFI_MODE_STA)) != ESP_OK) return e;
    return esp_wifi_start();
}
static esp_err_t configure_station(void) {
    wifi_config_t cfg = { .sta = { .threshold.authmode = WIFI_AUTH_WPA2_PSK } };
    if (strlen(settings.ssid) == 0 || strlen(settings.ssid) > sizeof(cfg.sta.ssid) ||
        strlen(settings.password) < 8 || strlen(settings.password) >= sizeof(cfg.sta.password)) return ESP_ERR_INVALID_ARG;
    memcpy(cfg.sta.ssid, settings.ssid, strlen(settings.ssid));
    memcpy(cfg.sta.password, settings.password, strlen(settings.password));
    return esp_wifi_set_config(WIFI_IF_STA, &cfg);
}

/* A fixed destination only. TCP handshake is not application authentication. */
static const char *probe(bool online) {
    if (!online) return "ERR OFFLINE\n";
    if (scan_pending) return "ERR BUSY\n";
    struct in_addr addr;
    if (lwip_inet_pton(AF_INET, settings.ip, &addr) != 1 ||
        (ntohl(addr.s_addr) & 0xffc00000u) != 0x64400000u)
        return "ERR PROBE_DISABLED\n";
    uint32_t ip = microlink_parse_ip(settings.ip);
    microlink_tcp_socket_t *sock = microlink_tcp_connect(ml, ip, settings.port, 2000);
    if (!sock) return "ERR UNREACHABLE\n";
    microlink_tcp_close(sock);
    return "PROBE TCP_OK\n";
}

static void close_stream(void) {
    if (stream) microlink_tcp_close(stream);
    stream = NULL;
}

static int hexval(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static const char *stream_command(const char *cmd, bool online, char *out) {
    if (strcmp(cmd, "CLOSE") == 0) { close_stream(); return "OK CLOSE\n"; }
    if (!online) { close_stream(); return "ERR OFFLINE\n"; }
    if (strcmp(cmd, "OPEN") == 0) {
        if (scan_pending) return "ERR BUSY\n";
        if (stream) return "ERR BUSY\n";
        struct in_addr addr;
        if (lwip_inet_pton(AF_INET, settings.ip, &addr) != 1 ||
            (ntohl(addr.s_addr) & 0xffc00000u) != 0x64400000u)
            return "ERR PROBE_DISABLED\n";
        stream = microlink_tcp_connect(ml, microlink_parse_ip(settings.ip), settings.port, 2000);
        if (!stream) return "ERR UNREACHABLE\n";
        stream_last = xTaskGetTickCount();
        return "OK OPEN\n";
    }
    if (!stream) return "ERR NO_STREAM\n";
    if (strncmp(cmd, "SEND ", 5) == 0) {
        size_t n = strlen(cmd + 5);
        unsigned char buf[60];
        if (!n || n % 2 || n > sizeof(buf)*2) return "ERR DATA\n";
        for (size_t i=0; i<n/2; i++) {
            int a=hexval(cmd[5+2*i]), b=hexval(cmd[6+2*i]);
            if (a<0 || b<0) return "ERR DATA\n";
            buf[i]=(unsigned char)((a<<4)|b);
        }
        if (microlink_tcp_send(stream, buf, n/2) != ESP_OK) {
            close_stream(); return "ERR STREAM\n";
        }
        stream_last = xTaskGetTickCount();
        return "OK SEND\n";
    }
    unsigned char buf[60];
    int n = microlink_tcp_recv(stream, buf, sizeof(buf), 100);
    if (n < 0 || n > (int)sizeof(buf)) { close_stream(); return "ERR STREAM\n"; }
    if (!n) return "WAIT\n";
    static const char hex[]="0123456789abcdef";
    memcpy(out,"DATA ",5);
    for (int i=0;i<n;i++) { out[5+2*i]=hex[buf[i]>>4]; out[6+2*i]=hex[buf[i]&15]; }
    out[5+2*n]='\n'; out[6+2*n]=0;
    stream_last = xTaskGetTickCount();
    return out;
}

void app_main(void) {
    usb_serial_jtag_driver_config_t cfg = { .tx_buffer_size = 512, .rx_buffer_size = 512 };
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&cfg));
#if defined(PF_XIAO_LED_LAB) && PF_XIAO_LED_LAB
    led_lab_init();
#endif
    pf_gateway_parser parser = {0};
    /* Protected builds must never initialize storage on an unencrypted device. */
#if defined(PF_VAULT_PROVISIONED_BUILD) && PF_VAULT_PROVISIONED_BUILD
#if defined(CONFIG_NVS_ENCRYPTION) && CONFIG_NVS_ENCRYPTION
    storage_ready = esp_flash_encryption_enabled() && nvs_flash_init()==ESP_OK;
    pf_vault_nvs_set_initialized(storage_ready);
    const pf_vault_backend *vault=pf_vault_nvs_backend();
    storage_ready=storage_ready&&vault->protected_storage(vault->ctx)==1;
#else
    storage_ready=false;
#endif
#else
    storage_ready = nvs_flash_init() == ESP_OK;
#endif
    pf_wifi_profiles_init(&profiles);
    if (storage_ready) {load_settings();services_valid=load_services();}
    bool radio_ready = storage_ready && network_init() == ESP_OK;
    bool enabled = radio_ready && configure_station() == ESP_OK;
    pf_settings pending = settings;
    TickType_t last = xTaskGetTickCount() - pdMS_TO_TICKS(10000);
    bool attempted = false;
    bool reboot_allowed = false;
    for (;;) {
        TickType_t now = xTaskGetTickCount();
        pf_vault_tick((uint32_t)(now*portTICK_PERIOD_MS),stream||scan_pending);
        if (scan_pending && atomic_exchange(&scan_done,false)) {
            scan_count=12;
            if(esp_wifi_scan_get_ap_records(&scan_count,scan_records)!=ESP_OK) scan_count=0;
            scan_pending=false;
        }
        if (enabled && !scan_pending && !atomic_load(&wifi_ready) && now - last >= pdMS_TO_TICKS(10000)) {
            last = now;
            esp_wifi_connect();
        }
        if (enabled && atomic_load(&wifi_ready) && !attempted) {
            attempted = true;
            microlink_config_t mc = { .auth_key = "", .device_name = "pocketforge-gateway" };
            ml = microlink_init(&mc);
            if (ml && microlink_start(ml) != ESP_OK) ml = NULL;
        }
        if (stream && (!atomic_load(&wifi_ready) || !ml || !microlink_is_connected(ml) || now-stream_last >= pdMS_TO_TICKS(30000))) close_stream();
        unsigned char byte;
        if (usb_serial_jtag_read_bytes(&byte, 1, pdMS_TO_TICKS(100)) != 1) continue;
        bool online = ml && atomic_load(&wifi_ready) && microlink_is_connected(ml);
        /* AUTH is a local, explicit request; never print the login URL automatically. */
        bool auth = byte == '\n' && !parser.discard && parser.len == 4 &&
                    memcmp(parser.line, "AUTH", 4) == 0;
        bool do_probe = byte == '\n' && !parser.discard && parser.len == 5 &&
                        memcmp(parser.line, "PROBE", 5) == 0;
        char cmd[129] = {0};
        bool stream_request = false;
        if (byte == '\n' && !parser.discard) {
            memcpy(cmd, parser.line, parser.len);
            stream_request = strcmp(cmd,"OPEN")==0 || strcmp(cmd,"CLOSE")==0 ||
                strcmp(cmd,"RECV")==0 || strncmp(cmd,"SEND ",5)==0;
        }
        const char *reply = pf_gateway_feed(&parser, byte, online);
#if defined(PF_VAULT_PROVISIONED_BUILD) && PF_VAULT_PROVISIONED_BUILD
        /* Until authenticated command sessions exist, protected builds expose
         * read-only profile metadata and TLS health, not raw TCP or mutations. */
        if(byte=='\n' && !parser.discard && cmd[0] && !pf_protected_command_allowed(cmd)){
            static const char denied[]="ERR AUTH_REQUIRED\n";
            usb_serial_jtag_write_bytes(denied,sizeof denied-1,pdMS_TO_TICKS(100));
            memset(cmd,0,sizeof cmd);
            continue;
        }
#endif

        char scan_reply[96];
#if defined(PF_XIAO_LED_LAB) && PF_XIAO_LED_LAB
        if(byte=='\n' && pf_led_lab_matches(cmd))reply=led_lab_start();
#endif
        if(byte=='\n' && strcmp(cmd,"SCAN START")==0){
            reply="ERR SCAN_UNAVAILABLE\n";
            if(scan_pending)reply="ERR BUSY\n";
            else if(radio_ready && !stream){
                scan_count=0;
                atomic_store(&scan_done,false);
                wifi_scan_config_t sc={0};
                if(esp_wifi_scan_start(&sc,false)==ESP_OK){scan_pending=true;reply="OK SCAN\n";}
            }
        }else if(byte=='\n' && strcmp(cmd,"SCAN STATUS")==0){
            if(scan_pending)reply="SCAN BUSY\n";
            else {snprintf(scan_reply,sizeof scan_reply,"SCAN %u\n",(unsigned)scan_count);reply=scan_reply;}
        }else if(byte=='\n' && strncmp(cmd,"SCAN GET ",9)==0){
            const char *v=cmd+9;
            reply="ERR SCAN_INDEX\n";
            if(!scan_pending && *v && strlen(v)<=2 && strspn(v,"0123456789")==strlen(v)){
                unsigned long i=strtoul(v,NULL,10);
                if(i<scan_count){
                    const wifi_ap_record_t *ap=&scan_records[i];
                    int n=snprintf(scan_reply,sizeof scan_reply,"AP %d %u ",(int)ap->rssi,(unsigned)ap->authmode);
                    static const char h[]="0123456789abcdef";
                    for(unsigned k=0;k<32 && ap->ssid[k];k++){
                        scan_reply[n++]=h[ap->ssid[k]>>4];scan_reply[n++]=h[ap->ssid[k]&15];
                    }
                    scan_reply[n++]='\n';scan_reply[n]=0;reply=scan_reply;
                }
            }
        }
        char stream_reply[127];
        if (stream_request) reply = stream_command(cmd, online, stream_reply);
        /* Local USB provisioning stages settings for next boot only.
         * Never changes the active endpoint or VPN identity. */
        if(byte=='\n'&&!strcmp(cmd,"CFG MODE")){
#if defined(PF_VAULT_PROVISIONED_BUILD) && PF_VAULT_PROVISIONED_BUILD
            reply="CFG PROTECTED\n";
#else
            reply="CFG DEVELOPMENT\n";
#endif
        }
        if (byte == '\n' && storage_ready && strcmp(cmd,"CFG MODE")) {
#if defined(PF_VAULT_PROVISIONED_BUILD) && PF_VAULT_PROVISIONED_BUILD
            if(!strncmp(cmd,"CFG ",4))reply="ERR CONFIG_SECURE_REQUIRED\n";
            else
#endif
            if (strncmp(cmd,"CFG SSID ",9)==0) {
                size_t n=strlen(cmd+9);
                reply="ERR CONFIG\n";
                if(n && n<=32){memset(pending.ssid,0,sizeof pending.ssid);memcpy(pending.ssid,cmd+9,n);reply="OK CONFIG\n";}
            } else if (strncmp(cmd,"CFG PASS ",9)==0) {
                size_t n=strlen(cmd+9);
                reply="ERR CONFIG\n";
                if(n>=8 && n<=63){memset(pending.password,0,sizeof pending.password);memcpy(pending.password,cmd+9,n);reply="OK CONFIG\n";}
            } else if (strncmp(cmd,"CFG IP ",7)==0) {
                struct in_addr a;
                reply="ERR CONFIG\n";
                if(strlen(cmd+7)<sizeof pending.ip && lwip_inet_pton(AF_INET,cmd+7,&a)==1 &&
                   (ntohl(a.s_addr)&0xffc00000u)==0x64400000u){
                    memset(pending.ip,0,sizeof pending.ip);strcpy(pending.ip,cmd+7);if(!pending.port) pending.port=443;reply="OK CONFIG\n";
                }
             } else if (strncmp(cmd,"CFG PORT ",9)==0) {
                const char *v=cmd+9;
                reply="ERR CONFIG\n";
                if (*v && strlen(v)<=5 && strspn(v,"0123456789")==strlen(v)) {
                    unsigned long port=strtoul(v,NULL,10);
                    if(port>=1 && port<=65535){pending.port=(uint16_t)port;reply="OK CONFIG\n";}
                }
            } else if (strcmp(cmd,"CFG CANCEL")==0) {
                pending=reboot_allowed?persisted.active:settings;
                reply="OK CONFIG\n";
            } else if (strcmp(cmd,"CFG CLEAR ENDPOINT")==0) {
                memset(pending.ip,0,sizeof pending.ip);pending.port=0;
                reply="OK CONFIG\n";
            } else if (strcmp(cmd,"CFG SAVE")==0) {
                reply="ERR CONFIG\n";
                if(strlen(pending.ssid)>0 && strlen(pending.password)>=8 && save_settings(&pending)) {
                    reboot_allowed=true;
                    reply="OK REBOOT_REQUIRED\n";
                }
            }
        }
        if (byte=='\n' && strcmp(cmd,"NET STATUS")==0) {
            wifi_ap_record_t associated;
            bool association=radio_ready && esp_wifi_sta_get_ap_info(&associated)==ESP_OK;
            bool ip_ready=association && atomic_load(&wifi_ready);
            snprintf(scan_reply,sizeof scan_reply,"NET %u %u %u\n",
                     (unsigned)association,(unsigned)ip_ready,(unsigned)(ip_ready&&online));
            reply=scan_reply;
        }
#if defined(PF_XIAO_LED_LAB) && PF_XIAO_LED_LAB
        /* Explicit owner-local diagnostics only, excluded from default and
         * protected firmware. Report only this station, never peer data. */
        if(byte=='\n'&&!strcmp(cmd,"WIFI DETAIL")){
            wifi_ap_record_t ap={0};
            unsigned a=radio_ready&&esp_wifi_sta_get_ap_info(&ap)==ESP_OK;
            unsigned rssi=255,auth=255;
            if(a){
                if(ap.rssi<=0&&ap.rssi>=-127)rssi=(unsigned)(-ap.rssi);
                switch(ap.authmode){
                    case WIFI_AUTH_OPEN:auth=0;break;
                    case WIFI_AUTH_WPA2_PSK:auth=1;break;
                    case WIFI_AUTH_WPA3_PSK:auth=2;break;
                    case WIFI_AUTH_WPA2_WPA3_PSK:auth=3;break;
                    default:auth=4;break;
                }
            }
            esp_netif_ip_info_t info={0};
            esp_netif_dns_info_t dns={0};
            esp_netif_t *sta=a?esp_netif_get_handle_from_ifkey("WIFI_STA_DEF"):NULL;
            unsigned i=sta&&atomic_load(&wifi_ready)&&
                esp_netif_get_ip_info(sta,&info)==ESP_OK&&info.ip.addr!=0;
            uint32_t primary=0;
            if(i&&esp_netif_get_dns_info(sta,ESP_NETIF_DNS_MAIN,&dns)==ESP_OK&&
               dns.ip.type==ESP_IPADDR_TYPE_V4)primary=ntohl(dns.ip.u_addr.ip4.addr);
            reply=pf_wifi_detail_encode(scan_reply,sizeof scan_reply,a,i,i&&online,rssi,auth,
                i?ntohl(info.ip.addr):0,i?ntohl(info.gw.addr):0,
                i?ntohl(info.netmask.addr):0,primary)?scan_reply:"ERR DETAIL\n";
        }
#endif
        if(byte=='\n' && !strcmp(cmd,"PROFILE LIST")){
            snprintf(scan_reply,sizeof scan_reply,"PROFILES %u %d\n",profiles.count,profiles.active);
            reply=scan_reply;
        }else if(byte=='\n' && !strncmp(cmd,"PROFILE ",8)){
            const char *arg=NULL;
            int op=0;
            if(!strncmp(cmd,"PROFILE GET ",12)){arg=cmd+12;op=1;}
            else if(!strncmp(cmd,"PROFILE SELECT ",15)){arg=cmd+15;op=2;}
            else if(!strncmp(cmd,"PROFILE DELETE ",15)){arg=cmd+15;op=3;}
            reply="ERR PROFILE\n";
            if(arg&&arg[0]>='0'&&arg[0]<='7'&&!arg[1]){
                unsigned i=(unsigned)(arg[0]-'0');
                if(i<profiles.count){
                    if(op==1){
                        int n=snprintf(scan_reply,sizeof scan_reply,"PROFILE %u ",i);
                        static const char hex[]="0123456789abcdef";
                        for(size_t k=0;profiles.entries[i].ssid[k];k++){
                            unsigned char ch=(unsigned char)profiles.entries[i].ssid[k];
                            scan_reply[n++]=hex[ch>>4];scan_reply[n++]=hex[ch&15];
                        }
                        scan_reply[n++]='\n';scan_reply[n]=0;reply=scan_reply;
                    }else if(stream||scan_pending)reply="ERR BUSY\n";
                    else if(storage_ready&&op==2){
                        pf_settings next=settings;
                        if(reboot_allowed)next=persisted.active;
                        memcpy(next.ssid,profiles.entries[i].ssid,sizeof next.ssid);
                        memcpy(next.password,profiles.entries[i].password,sizeof next.password);
                        if(save_settings(&next)){pending=next;reboot_allowed=true;reply="OK REBOOT_REQUIRED\n";}
                        volatile unsigned char *v=(volatile unsigned char*)&next;
                        for(size_t k=0;k<sizeof next;k++)v[k]=0;
                    }else if(storage_ready&&op==3&&delete_profile(i))reply="OK PROFILE\n";
                }
            }
        }
        if(byte=='\n'&&!strncmp(cmd,"SERVICE ",8))
            reply=service_command(cmd,scan_reply,sizeof scan_reply,stream||scan_pending);
        if(byte=='\n'&&!strncmp(cmd,"VAULT ",6))
            reply=pf_vault_dispatch(cmd,(uint32_t)(now*portTICK_PERIOD_MS),radio_ready,stream||scan_pending,scan_reply,sizeof scan_reply);
        if(secure_wifi_saved){pending=persisted.active;reboot_allowed=true;secure_wifi_saved=false;}
        if (do_probe) reply = probe(online);
        char url[MICROLINK_AUTH_URL_MAX] = {0};
        char auth_reply[MICROLINK_AUTH_URL_MAX + 6];
        if (auth) {
            reply = "ERR AUTH_UNAVAILABLE\n";
            if (ml && microlink_get_state(ml) == ML_STATE_NEEDS_LOGIN &&
                microlink_get_auth_url(ml, url, sizeof(url)) == ESP_OK &&
                memchr(url, 0, sizeof(url)) && strncmp(url, "https://", 8) == 0 &&
                strpbrk(url, "\r\n") == NULL) {
                size_t n = strlen(url);
                memcpy(auth_reply, "AUTH ", 5);
                memcpy(auth_reply + 5, url, n);
                auth_reply[5+n] = '\n';
                auth_reply[6+n] = 0;
                reply = auth_reply;
            }
        }
        if (byte=='\n' && strcmp(cmd,"REBOOT")==0) {
            if (!reboot_allowed) reply="ERR REBOOT_NOT_REQUIRED\n";
            else if (stream || scan_pending) reply="ERR BUSY\n";
            else {
                const char ack[]="OK REBOOTING\n";
                if (usb_serial_jtag_write_bytes(ack,sizeof ack-1,pdMS_TO_TICKS(100))==sizeof ack-1) {
                    vTaskDelay(pdMS_TO_TICKS(250));
                    esp_restart();
                }
                reply=NULL;
            }
        }
        if (reply) usb_serial_jtag_write_bytes(reply, strlen(reply), pdMS_TO_TICKS(100));
        if(byte=='\n'){mbedtls_platform_zeroize(cmd,sizeof cmd);mbedtls_platform_zeroize(parser.line,sizeof parser.line);}
    }
}
