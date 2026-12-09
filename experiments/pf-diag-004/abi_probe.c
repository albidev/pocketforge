#include <stdio.h>
#include <stddef.h>
#include <time.h>
#include <sys/ipc.h>
#include <sys/shm.h>
int main(void) {
    printf("sizeof shmid_ds=%zu ipc_perm=%zu size_t=%zu time_t=%zu\n", sizeof(struct shmid_ds),sizeof(struct ipc_perm),sizeof(size_t),sizeof(time_t));
    printf("shm_segsz offset=%zu size=%zu\n",offsetof(struct shmid_ds,shm_segsz),sizeof(((struct shmid_ds*)0)->shm_segsz));
    printf("shm_atime=%zu shm_dtime=%zu shm_ctime=%zu shm_cpid=%zu shm_lpid=%zu shm_nattch=%zu\n",offsetof(struct shmid_ds,shm_atime),offsetof(struct shmid_ds,shm_dtime),offsetof(struct shmid_ds,shm_ctime),offsetof(struct shmid_ds,shm_cpid),offsetof(struct shmid_ds,shm_lpid),offsetof(struct shmid_ds,shm_nattch));
    return 0;
}
