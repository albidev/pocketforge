#ifndef PF_INPUT_IPC_H
#define PF_INPUT_IPC_H
#include <stdint.h>
#include <stdbool.h>
/* Zero-initialize before first use. A sample is two separate reads, not
 * a coherent snapshot or proof of a live producer. */
struct pf_input_ipc { const volatile uint32_t *words; };
struct pf_input_sample { uint32_t word0, word1; };
/* Existing segment only. Exactly 8 bytes. Caller supplies trusted key path.
 * Returns false and sets errno on failure; never creates or modifies IPC. */
bool pf_input_attach(struct pf_input_ipc *s, const char *path);
bool pf_input_sample(const struct pf_input_ipc *s, struct pf_input_sample *out);
bool pf_input_detach(struct pf_input_ipc *s);
#endif
