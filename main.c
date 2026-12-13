#include <stdio.h>
#include "filesystem.h"

int main(void) {

    // verifies the requieres disks structures sizes
    if (sizeof(struct dirEntry) != 20 ||
        sizeof(union block) != 512) {
        printf("Error: Incorrect disk structure sizes.\n");
        return 1;
    }

    // init root directory
    initDir(0, -1, -1);

    // init available available disk sectors
    buildList();

    // file system start
    printf("File Management System Simulator\n");
    printf("Type EXIT to quit.\n");

    commandLoop();

    // release allocated memory dynamically
    releaseList();

    printf("File system closed.\n");

    return 0;
}

