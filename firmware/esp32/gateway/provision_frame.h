#ifndef PF_PROVISION_FRAME_H
#define PF_PROVISION_FRAME_H
#include <stddef.h>
#include <stdint.h>
#define PF_ENVELOPE_MAX 272
typedef struct {unsigned char bytes[PF_ENVELOPE_MAX];size_t used,total;uint32_t started;int active;} pf_provision_frame;
void pf_provision_frame_clear(pf_provision_frame *);
int pf_provision_frame_begin(pf_provision_frame *,uint32_t,size_t);
int pf_provision_frame_append(pf_provision_frame *,uint32_t,size_t,const char *);
int pf_provision_frame_complete(const pf_provision_frame *,uint32_t);
#endif
