#ifndef PF_METADATA_DIGEST_H
#define PF_METADATA_DIGEST_H

#include <stddef.h>
#include <stdint.h>

/* Internal catalog binding primitive, also exercised by the portable known-answer tests. */
int pf_metadata_digest_matches(const uint8_t *data, size_t size, const uint8_t *digest);

#endif
