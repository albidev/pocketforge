#ifndef PF_R6_OBSERVE_H
#define PF_R6_OBSERVE_H

enum result { UNREADABLE, MISSING, MATCH, DIFFERENT };
enum mount_ref { UNKNOWN, ROOT, OTHER };
typedef struct {
    enum result result;
    enum mount_ref mount;
    const char *fs;
} observation;
typedef struct {
    const char *root_fs;
    observation files[3];
} snapshot;

void observe(snapshot *s);

#endif
