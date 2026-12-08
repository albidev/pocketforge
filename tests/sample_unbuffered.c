#include <stdio.h>

int sample_headless_main(int argc, char **argv);

int main(int argc, char **argv)
{
    if (setvbuf(stdout, NULL, _IONBF, 0) != 0) {
        return 2;
    }
    return sample_headless_main(argc, argv);
}
