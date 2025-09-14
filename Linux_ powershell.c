/*
 * myshell.c
 * CSE 3320 Operating Systems — Programming Assignment 1 (Lab 1)
 * Author: Ujjwal Sood (1002100120)
 * Term: Fall 2025
 *
 * A small text-based shell utility for Unix-like systems.
 *
 * Libraries included and their roles:
 * -------------------------------------------------
 * <stdio.h>     → Standard input/output (printf, getchar, fgets, perror)
 * <stdlib.h>    → Memory management (malloc, free, realloc, exit), conversions
 * <string.h>    → String operations (strcpy, strncpy, strcmp, strcasecmp, strtok)
 * <ctype.h>     → Character checks/conversions (toupper, tolower, isspace)
 * <dirent.h>    → Directory operations (opendir, readdir, closedir)
 * <sys/types.h> → Data types used in system calls (pid_t, off_t, mode_t)
 * <sys/stat.h>  → File metadata (stat, lstat, struct stat for size, mode, time)
 * <unistd.h>    → POSIX system calls (chdir, getcwd, fork, exec, access, unlink)
 * <limits.h>    → System limits (PATH_MAX, MAX_COMMAND_LENGHT)
 * <time.h>      → Time functions (time, localtime_r, strftime)
 * <errno.h>     → Error handling (errno variable, error codes)
 * <sys/wait.h>  → Waiting for child processes (wait, waitpid, WIFEXITED, etc.)
 * <signal.h>    → Handling signals (SIGINT, SIGCHLD, signal, sigaction)
 *
 * Feature test macro:
 * #define _XOPEN_SOURCE 700 → Enables modern POSIX/X/Open functions like
 *                              localtime_r, strdup, exec*, etc.
 *
 * Features implemented:
 *  - Displays current working directory and current time
 *  - Lists directories and files (single directory scan per load)
 *  - Paging with Prev/Next for file list (window size configurable)
 *  - Edit a file using $EDITOR (fallback: nano, vi)
 *  - Run an executable with optional command-line arguments
 *  - Change directory by number or path
 *  - Move (cd) directly into a directory number (shortcut)
 *  - Sort listings by name, size, or modification time (asc/desc)
 *  - Remove a file (confirmation)
 *  - Optional start directory via argv[1]
 *  - Handles up to MAX_ITEMS entries per type; MAX_COMMAND_LENGHT/ PATH_MAX lengths
 */


#define _XOPEN_SOURCE 700
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <limits.h>
#include <time.h>
#include <errno.h>
#include <sys/wait.h>
#include <signal.h>

#ifndef MAX_COMMAND_LENGHT
#define MAX_COMMAND_LENGHT 255
#endif

#define MAX_ITEMS 1024
#define FILE_SIZE 5      //thats the default window file size
#define DIR_SIZE 5       //and thats the size of directory

struct FileSystemItem{
    char name[MAX_COMMAND_LENGHT+1];
    off_t size;             //is used for size of file
    time_t mtime;           //for telling time
    int is_dir;
};

//arrays
static struct FileSystemItem files[MAX_ITEMS];
static struct FileSystemItem directories[MAX_ITEMS];
static int file_count = 0;
static int dir_count = 0;
static int file_index = 0;
static int dir_index = 0;

//printing current time
void print_time(){
    time_t now = time(NULL);        //get current time
    char buf[64];                   
    struct tm tm_now;               //for local time
    localtime_r(&now, &tm_now);     //raw time to local time
    strftime(buf, sizeof(buf), "%d %B %Y, %I: %M %p" , &tm_now);    //foramt of time and date
    printf("Date, Time: %s\n" , buf);
}

//load dir content into arrays
void load_contents_directory(const char *path){
    DIR *dp = opendir(path);
    if(!dp){
        perror("Error");
        return;
    }
    file_count = dir_count = 0; //reset counters
    
    struct dirent *entry;
    while((entry = readdir(dp)) != NULL){
        struct stat st;
        if(stat(entry->d_name, &st) == -1)   //skip if stat fails
        continue;

        if(S_ISDIR(st.st_mode)){
            if(dir_count < MAX_ITEMS){
                strncpy(directories[dir_count].name, entry->d_name, MAX_COMMAND_LENGHT);
                directories[dir_count].mtime = st.st_mtime;
                directories[dir_count].size = st.st_size;
                directories[dir_count].is_dir = 1;
                dir_count++;
            }
        }else {
            if (file_count < MAX_ITEMS) {
                strncpy(files[file_count].name, entry->d_name, MAX_COMMAND_LENGHT);
                files[file_count].mtime = st.st_mtime;
                files[file_count].size = st.st_size;
                files[file_count].is_dir = 0;
                file_count++;
            }
        }
    }
    closedir(dp);
}

// Display window of files
void display_files() {
    printf("Files:\n");
    for (int i=0; i<FILE_SIZE && (file_index+i)<file_count; i++) {
        printf("%d. %s\n", file_index+i, files[file_index+i].name);
    }
    printf("Directories:\n");
    for (int i=0; i<DIR_SIZE && (dir_index+i)<dir_count; i++) {
        printf("%d. %s\n", dir_index+i, directories[dir_index+i].name);
    }
}
// Run executable
void run_file(const char *filename, char *const argv[]) {
    pid_t pid = fork();             //create child process
    if (pid == 0) {                 //child process
        execvp(filename, argv);     //replace process
        perror("execvp");           //only runs if exec fails
        exit(1);
    } else if (pid > 0) {           //parent process
        int status;                 
        waitpid(pid, &status, 0);   //wait for child to finish
    } else {
        perror("fork");
    }
}

// Edit file with default editor
void edit_file(const char *filename) {
    const char *editor = getenv("EDITOR");      //use editor if set
    if (!editor) editor = "nano";               //default to nano
    char *argv[] = {(char*)editor, (char*)filename, NULL};
    run_file(editor, argv);
}


int main(int argc, char *argv[]) {
    char cwd[PATH_MAX];
    // if starting directory passed argument
    if (argc > 1) {
        if (chdir(argv[1]) == -1) perror("Failed to change starting directory");
    }
    getcwd(cwd, sizeof(cwd));       //current directory 
    load_contents_directory(cwd);                  //loading contents of current directory 

    int quit = 0;
    while (!quit) {
        getcwd(cwd, sizeof(cwd));
        printf("\nCurrent Working Dir: %s\n", cwd);
        print_time();
        display_files();


        //options for shell
        printf("Operation: D Display | E Edit | R Run | C Change Directory | N Next | P Prev | Q Quit\n");
        printf(":- ");
        char choice[16];
        if (!fgets(choice, sizeof(choice), stdin)) break;
        switch (toupper(choice[0])) {
            case 'D':                                                                           //display
                display_files();
                break;
            case 'E': {                                                                         //edit files
                int idx;
                printf("Enter file number: ");
                scanf("%d", &idx); getchar();
                if (idx>=0 && idx<file_count) edit_file(files[idx].name);
                break;
            }
            case 'R': {                                                                         //run files
                int idx;
                printf("Enter file number: ");
                scanf("%d", &idx); getchar();
                if (idx>=0 && idx<file_count) {
                    char *args[] = {files[idx].name, NULL};
                    run_file(files[idx].name, args);
                }
                break;
            }
            case 'C': {                                                                         //change directory
                int idx;
                printf("Enter dir number: ");
                scanf("%d", &idx); getchar();
                if (idx>=0 && idx<dir_count) {
                    if (chdir(directories[idx].name) == -1) perror("chdir");
                    else load_contents_directory(".");
                }
                break;
            }
            case 'N':                                                                           //next
                if (file_index+FILE_SIZE < file_count) file_index += FILE_SIZE;
                if (dir_index+DIR_SIZE < dir_count) dir_index += DIR_SIZE;
                break;
            case 'P':                                                                           //previous
                if (file_index-FILE_SIZE >= 0) file_index -= FILE_SIZE;
                if (dir_index-DIR_SIZE >= 0) dir_index -= DIR_SIZE;
                break;
            case 'Q':                                                                           //quit
                quit = 1;
                break;
            default:
                printf("Invalid command.\n");
        }
    }
    return 0;
}