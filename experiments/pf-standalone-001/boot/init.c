#include <stdio.h>
#include <unistd.h>

int main(void)
{
    printf("\nPocketForge OS — Init R0\n");
    printf("PID: %ld\n", (long)getpid());
    printf("[PASS] PocketForge userspace started\n");
    fflush(stdout);

    for (;;) {
        sleep(60);
    }
}
