#ifndef PF_CATALOG_H
#define PF_CATALOG_H
#include <stdint.h>
#include <stdio.h>
typedef struct { FILE *file; uint32_t count, pool, size; } pf_catalog;
typedef struct { uint32_t system, rank, title, path; } pf_game;
int pf_catalog_open(pf_catalog *c,const char *path);
void pf_catalog_close(pf_catalog *c);
int pf_catalog_get(pf_catalog *c,uint32_t index,pf_game *g);
int pf_catalog_string(pf_catalog *c,uint32_t offset,char *out,size_t capacity);
#endif
