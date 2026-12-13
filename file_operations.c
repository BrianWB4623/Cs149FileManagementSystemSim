#include "filesystem.h"
#include <stdio.h>
#include <string.h>


extern int currentDirectory;
int createFile(int sectorNumber, const char *name);
int deleteFile(int sectorNumber, const char *name);
void listDirectory(int sectorNumber);
int createDirectory(int parentSector, const char *name);

//will display the contents of directory


void listDirectory(int sectorNumber) {

    printf("%-12s %-12s %-8s %-12s\n",
           "Filename", "Type", "Size", "First Block");

    printf("------------------------------------------------\n");

    int current = sectorNumber;
    int visited[NUM_SECTORS] = {0};

    while (current >= 0 && current < NUM_SECTORS &&
           !visited[current]) {

        visited[current] = 1;

        // Display entries in the current directory sector
        for (int i = 0; i < ENTRIES_PER_SECTOR; i++) {

            struct dirEntry *entry =
                &sector[current].directory.dir[i];

            if (entry->type == 'F') {
                continue;
            }

            const char *type =
                entry->type == 'D' ? "Directory" : "File";

            printf("%-12s %-12s %-8d %-12d\n",
                   entry->name,
                   type,
                   (int)entry->size,
                   entry->link);
        }

        // Move to the next directory sector
        int next = sector[current].directory.frwd;

        if (next == 0 || next == -1) {
            break;
        }

        current = next;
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

/*
 * Search every sector belonging to a directory.
 * Returns 1 if found, 0 if not found.
 * Saves the sector and entry index through pointers.
 */
int findEntryInChain(int startSector, const char *name,
                     int *foundSector, int *foundIndex) {

    if (name == NULL || startSector < 0 ||
        startSector >= NUM_SECTORS) {
        return 0;
    }

    int current = startSector;
    int visited[NUM_SECTORS] = {0};

    while (current >= 0 && current < NUM_SECTORS &&
           !visited[current]) {

        visited[current] = 1;

        for (int i = 0; i < ENTRIES_PER_SECTOR; i++) {

            struct dirEntry *entry =
                &sector[current].directory.dir[i];

            if (entry->type != 'F' &&
                strcmp(entry->name, name) == 0) {

                if (foundSector != NULL) {
                    *foundSector = current;
                }

                if (foundIndex != NULL) {
                    *foundIndex = i;
                }

                return 1;
            }
        }

        // Move to the next sector in this directory
        current = sector[current].directory.frwd;

        // A forward link of 0 means end of chain
        if (current == 0) {
            break;
        }
    }

    return 0;
}

/*
 * Find an available directory entry.
 * If all entries are occupied, extend the directory.
 *
 * Returns 1 on success, 0 on failure.
 */
int findFreeDirectoryEntry(int startSector,
                           int *resultSector,
                           int *resultIndex) {

    if (startSector < 0 || startSector >= NUM_SECTORS ||
        resultSector == NULL || resultIndex == NULL) {
        return 0;
    }

    int current = startSector;
    int visited[NUM_SECTORS] = {0};

    while (1) {

        // Prevent invalid sector access or circular links
        if (current < 0 || current >= NUM_SECTORS ||
            visited[current]) {
            printf("Invalid directory chain.\n");
            return 0;
        }

        visited[current] = 1;

        // Search for an unused entry
        for (int i = 0; i < ENTRIES_PER_SECTOR; i++) {

            if (sector[current].directory.dir[i].type == 'F') {
                *resultSector = current;
                *resultIndex = i;
                return 1;
            }
        }

        // Follow an existing extension
        int next = sector[current].directory.frwd;

        if (next != 0 && next != -1) {
            current = next;
            continue;
        }

        // All existing directory sectors are full
        int newSector = Remove();

        if (newSector == -1) {
            printf("Disk is full.\n");
            return 0;
        }

        // Initialize and link the new directory sector
        initDir(newSector, current, 0);
        sector[current].directory.frwd = newSector;

        *resultSector = newSector;
        *resultIndex = 0;

        printf("Directory expanded into sector %d.\n",
               newSector);

        return 1;
    }
}


int createFile(int sectorNumber, const char *name) {

    // Validate the filename
    if (name == NULL || strlen(name) == 0 ||
        strlen(name) > 8) {
        printf("Invalid filename.\n");
        return -1;
    }

    // Check all directory sectors for duplicate names
    if (findEntryInChain(sectorNumber, name, NULL, NULL)) {
        printf("File or directory already exists.\n");
        return -1;
    }

    // Find an empty entry, expanding the directory if needed
    int targetSector;
    int targetIndex;

    if (!findFreeDirectoryEntry(sectorNumber,
                                &targetSector,
                                &targetIndex)) {
        return -1;
    }

    // Create the file in the selected directory sector
    struct dirEntry *entry =
        &sector[targetSector].directory.dir[targetIndex];

    entry->type = 'U';
    strcpy(entry->name, name);
    entry->link = 0;
    entry->size = 0;

    // Update the free-entry count for that sector
    sector[targetSector].directory.free--;

    printf("File '%s' created successfully.\n", name);
    return 0;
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

int createDirectory(int parentSector, const char *name) {

    // Check the directory name
    if (name == NULL || strlen(name) == 0 ||
        strlen(name) > 8) {
        printf("Invalid directory name.\n");
        return -1;
    }

    // Prevent duplicate names across directory sectors
    if (findEntryInChain(parentSector, name, NULL, NULL)) {
        printf("File or directory already exists.\n");
        return -1;
    }

    // Allocate a sector for the new directory
    int newSector = Remove();

    if (newSector == -1) {
        printf("Disk is full.\n");
        return -1;
    }

    // Find a free entry in the parent directory
    int targetSector, targetIndex;

    if (!findFreeDirectoryEntry(parentSector,
                                &targetSector,
                                &targetIndex)) {
        Insert(newSector);
        return -1;
    }

    // Initialize the new directory
    initDir(newSector, parentSector, 0);

    // Create its entry in the parent
    struct dirEntry *entry =
        &sector[targetSector].directory.dir[targetIndex];

    entry->type = 'D';
    strcpy(entry->name, name);
    entry->link = newSector;
    entry->size = 0;

    sector[targetSector].directory.free--;

    printf("Directory '%s' created successfully.\n", name);
    return 0;
}


int deleteDirectory(int parentSector, const char *name) {

    if (name == NULL || strlen(name) == 0) {
        printf("Invalid directory name.\n");
        return -1;
    }

    int index = findEntry(parentSector, name);

    if (index == -1) {
        printf("Directory not found.\n");
        return -1;
    }

    struct dirEntry *entry =
        &sector[parentSector].directory.dir[index];

    if (entry->type != 'D') {
        printf("Not a directory.\n");
        return -1;
    }

    int directorySector = entry->link;

    if (directorySector <= 0 ||
        directorySector >= NUM_SECTORS) {
        printf("Invalid directory sector.\n");
        return -1;
    }

    // First, check every sector before deleting anything
    int current = directorySector;
    int visited[NUM_SECTORS] = {0};

    while (current != 0 && current != -1) {

        if (current < 1 || current >= NUM_SECTORS ||
            visited[current]) {
            printf("Invalid directory chain.\n");
            return -1;
        }

        visited[current] = 1;

        if (current == currentDirectory ||
            (currentFile.isOpen &&
             currentFile.directorySector == current)) {
            printf("Cannot delete a directory currently in use.\n");
            return -1;
        }

        for (int i = 0; i < ENTRIES_PER_SECTOR; i++) {
            if (sector[current].directory.dir[i].type != 'F') {
                printf("Cannot delete a nonempty directory.\n");
                return -1;
            }
        }

        current = sector[current].directory.frwd;
    }

    // Return all directory sectors to the free list
    current = directorySector;

    while (current != 0 && current != -1) {
        int next = sector[current].directory.frwd;
        Insert(current);
        current = next;
    }

    // Remove the entry from its parent
    entry->type = 'F';
    entry->name[0] = '\0';
    entry->link = 0;
    entry->size = 0;

    sector[parentSector].directory.free++;

    printf("Directory '%s' deleted successfully.\n", name);
    return 0;
}
