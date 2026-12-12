#include "filesystem.h"
#include <stdio.h>
#include <string.h>

//will display the contents of directory
void listDirectory(int sectorNumber) {

    // Display column headings
    printf("Filename\tSize\tFirst Block\n");
    printf("--------------------------------\n");

    // Go through all 25 directory entries
    for (int i = 0; i < ENTRIES_PER_SECTOR; i++) {

        struct dirEntry *entry =
            &sector[sectorNumber].directory.dir[i];

        // Only display entries that contain a filename
        if (entry->name[0] != '\0') {

            printf("%s\t\t%d\t%d\n",
                   entry->name,
                   entry->size,
                   entry->link);
        }
    }
}

// searches for a filename in a directory sector
// returns entry index, or -1 if not found
int findEntry(int sectorNumber, const char *name) {

    for (int i = 0; i < ENTRIES_PER_SECTOR; i++) {

        if (strcmp(sector[sectorNumber].directory.dir[i].name,
                   name) == 0) {
            return i;
        }
    }

    return -1;
}

int createFile(int sectorNumber, const char *name) {

    // Check if the filename is valid (1 to 8 characters)
    if (name == NULL || strlen(name) == 0 || strlen(name) > 8) {
        printf("Invalid filename.\n");
        return -1;
    }

    // Check if the file already exists
    if (findEntry(sectorNumber, name) != -1) {
        printf("File already exists.\n");
        return -1;
    }

    // Search for an empty directory entry
    for (int i = 0; i < ENTRIES_PER_SECTOR; i++) {

        if (sector[sectorNumber].directory.dir[i].name[0] == '\0') {

            // Store the new file information
            struct dirEntry *entry =
                &sector[sectorNumber].directory.dir[i];

            entry->type = 'U';
            strcpy(entry->name, name);
            entry->link = 0;
            entry->size = 0;

            // updates the number of available entries
            sector[sectorNumber].directory.free--;

            printf("File '%s' created successfully.\n", name);
            return 0;
        }
    }

    printf("Directory is full.\n");
    return -1;
}


int deleteFile(int sectorNumber, const char *name) {

    // Make sure the filename is valid
    if (name == NULL) {
        printf("Invalid filename.\n");
        return -1;
    }

    // Find the file in the directory
    int index = findEntry(sectorNumber, name);

    if (index == -1) {
        printf("File not found.\n");
        return -1;
    }

    // Get the file's information
    struct dirEntry *entry =
        &sector[sectorNumber].directory.dir[index];

    // Make sure this is a regular file
    if (entry->type != 'U') {
        printf("Cannot delete this entry.\n");
        return -1;
    }

    // Do not delete a file that is currently open
    if (currentFile.isOpen &&
        currentFile.directorySector == sectorNumber &&
        currentFile.directoryEntry == index) {

        printf("Cannot delete an open file.\n");
        return -1;
    }

    // Start with the first allocated block
    int current = entry->link;
    int blocksReleased = 0;

    // Check the block chain before releasing anything
    int visited[NUM_SECTORS] = {0};
    int check = current;

    while (check != 0) {
        if (check < 1 || check >= NUM_SECTORS ||
            visited[check]) {
            printf("Invalid file block chain.\n");
            return -1;
        }

        visited[check] = 1;
        check = sector[check].data.frwdf;
    }

    // Release all blocks belonging to this file
    while (current != 0) {

        // Remember the next block
        int next = sector[current].data.frwdf;

        // Return this block to the free list
        Insert(current);
        blocksReleased++;

        // Move to the next block
        current = next;
    }

    // Clear the file information
    entry->type = 'F';
    entry->name[0] = '\0';
    entry->link = 0;
    entry->size = 0;

    // Update the available directory entries
    sector[sectorNumber].directory.free++;

    printf("File '%s' deleted successfully.\n", name);
    printf("Released %d disk blocks.\n", blocksReleased);

    return 0;
}

void goToRoot(int *currentDirectory) {

    // sets the current directory to sector 0
    *currentDirectory = 0;

    printf("Returned to root directory.\n");
}
