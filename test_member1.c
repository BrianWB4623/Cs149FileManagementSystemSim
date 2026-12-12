
#include <stdio.h>
#include "filesystem.h"

// Functions from file_operations.c
void listDirectory(int sectorNumber);
void goToRoot(int *currentDirectory);
int createFile(int sectorNumber, const char *name);
int deleteFile(int sectorNumber, const char *name);

int main(void) {

    // Initialize the root directory
    initDir(0, -1, -1);
    buildList();  // Prepare the available disk blocks

    // Create two files
    printf("Test 1: Create files\n");
    createFile(0, "hello");
    createFile(0, "notes");

    // Display files before deletion
    printf("\nTest 2: Before deletion\n");
    listDirectory(0);

    // Delete one file
    printf("\nTest 3: Delete hello\n");
    deleteFile(0, "hello");

    // Display files after deletion
    printf("\nTest 4: After deletion\n");
    listDirectory(0);

    // Try deleting a nonexistent file
    printf("\nTest 5: Delete nonexistent file\n");
    deleteFile(0, "missing");

    // Check remaining free entries
    printf("\nFree entries: %d\n",
           sector[0].directory.free);

    
    // Test ROOT command
    printf("\nTest 6: Return to root\n");

    int currentDirectory = 5;

    printf("Before ROOT: Sector %d\n", currentDirectory);

    goToRoot(&currentDirectory);

    printf("After ROOT: Sector %d\n", currentDirectory);


    // Test 7: Delete a file containing data
    printf("\nTest 7: Delete file with data\n");

    createFile(0, "data");

    // Open the file for writing
    if (openFile('O', "data") == 0) {

        // Write 12 characters into the file
        writeFile(12, "Hello CS149!");

        // Check that deletion is blocked while open
        printf("\nTrying to delete an open file:\n");
        deleteFile(0, "data");

        // Close the file before deleting it
        closeFile();

        printf("\nBefore deletion:\n");
        listDirectory(0);

        // Delete the file and release its blocks
        printf("\nDeleting data file:\n");
        deleteFile(0, "data");

        printf("\nAfter deletion:\n");
        listDirectory(0);
    }


    // Test 8: Verify a deleted file's block is reusable
    printf("\nTest 8: Verify released disk block\n");

    int reusedBlock = Remove();

    if (reusedBlock != -1) {
        printf("Available block: %d\n", reusedBlock);

        // Return the block so it stays available
        Insert(reusedBlock);
    } else {
        printf("No available blocks found.\n");
    }

    return 0;
}
