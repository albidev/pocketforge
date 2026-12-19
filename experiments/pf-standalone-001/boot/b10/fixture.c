/* Linux host equivalent of the static MIPS helper. */
#include <unistd.h>
int main(void) { return 32 + (getpid() & 63); }
