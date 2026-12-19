#ifndef PF_R12_OBSERVE_H
#define PF_R12_OBSERVE_H
#define LEVELS 4
#define INTERFACES 4
typedef struct {
    unsigned pid, parent;
    const char *label;
    char start[21];
} task;
typedef struct {
    unsigned number, cls;
    const char *driver;
} interface;
typedef struct {
    task chain[LEVELS];
    unsigned depth, count;
    const char *ancestry, *usb;
    interface ports[INTERFACES];
} snapshot;
void observe(snapshot *s);
#endif
