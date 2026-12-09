#ifndef PF_IO_WORKER_H
#define PF_IO_WORKER_H
#include <pthread.h>
#include "wifi_adapter.h"
/* One outstanding snapshot. Client exclusively owned by worker until destroy.
 * Submit/take called by UI owner; no concurrent destroy. */
typedef struct {
    pthread_t thread;
    pthread_mutex_t lock;
    pthread_cond_t wake;
    pf_client *client;
    pf_wifi_adapter adapter;
    pf_connected_menu mailbox;
    unsigned char owner_key[32];
    int secure_request;
    int state, stopping;
} pf_io_worker;
int pf_io_worker_init(pf_io_worker *w,pf_client *client);
int pf_io_worker_submit(pf_io_worker *w,const pf_connected_menu *menu);
/* On successful submission consumes and wipes caller key; on busy caller retains it. */
int pf_io_worker_submit_secure(pf_io_worker *,const pf_connected_menu *,unsigned char key[32]);
int pf_io_worker_take(pf_io_worker *w,pf_connected_menu *menu);
void pf_io_worker_destroy(pf_io_worker *w);
#endif
