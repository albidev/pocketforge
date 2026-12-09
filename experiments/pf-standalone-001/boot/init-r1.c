#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>

static int run(const char *path, char *const argv[])
{
    int status;
    pid_t result;

    printf("[EXEC] %s\n", path);
    fflush(stdout);

    pid_t pid = fork();

    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        execv(path, argv);
        perror("execv");
        _exit(127);
    }

    do {
        result = waitpid(pid, &status, 0);
    } while (result < 0 && errno == EINTR);

    if (result != pid ||
        !WIFEXITED(status) ||
        WEXITSTATUS(status) != 0) {
        printf("[FAIL] %s\n", path);
        return 1;
    }

    printf("[PASS] %s\n", path);
    return 0;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);

    printf("PocketForge OS - Init R1\n");
    printf("PID: %ld\n", (long)getpid());

    char *probe[] = {
        "/pocketforge/probe-mipsel", NULL
    };

    char *launcher[] = {
        "/pocketforge/native-launcher-mipsel",
        "RABLAB", NULL
    };

    char *core[] = {
        "/pocketforge/core-mipsel", NULL
    };

    int failed = getpid() != 1;

    failed |= run(probe[0], probe);
    failed |= run(launcher[0], launcher);
    failed |= run(core[0], core);

    if (failed)
        puts("[FAIL] PocketForge system startup");
    else
        puts("[PASS] PocketForge system ready");

    for (;;)
        sleep(60);
}
