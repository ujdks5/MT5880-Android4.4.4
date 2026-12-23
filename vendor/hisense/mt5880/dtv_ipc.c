// Bionic 4.4 lacks the SysV SHM exports used by Hisense's ICS middleware.
// On ARM EABI Linux 3.0 has direct shmat and shmdt system calls.
#include <sys/syscall.h>
#include <stdint.h>
void *shmat(int id, const void *addr, int flags) {
    return (void *)(intptr_t)syscall(__NR_shmat, id, addr, flags);
}
int shmdt(const void *addr) {
    return syscall(__NR_shmdt, addr);
}
