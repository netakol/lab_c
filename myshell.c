#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <linux/limits.h>
#include "LineParser.h"
#include <fcntl.h>

#define MAX_INPUT_SIZE 2048

// =========================================================================
// EXECUTION FUNCTION (Handles regular commands, I/O redirection, and Pipes)
// =========================================================================
int execute(cmdLine *pCmdLine, int debug_mode) {
    // ---------------------------------------------------------
    // PIPELINE EXECUTION
    // ---------------------------------------------------------
    if (pCmdLine->next != NULL) {
        
        // Handle I/O redirection conflicts for pipes
        if (pCmdLine->outputRedirect != NULL) {
            fprintf(stderr, "Error: Left side of pipe cannot have output redirection.\n");
            return 0;
        }
        if (pCmdLine->next->inputRedirect != NULL) {
            fprintf(stderr, "Error: Right side of pipe cannot have input redirection.\n");
            return 0;
        }

        int pipefd[2];
        pid_t pid1, pid2;

        // Create a pipe
        if (pipe(pipefd) == -1) {
            perror("pipe failed");
            return 0;
        }

        // --- FIRST CHILD PROCESS (Left side of pipe) ---
        pid1 = fork();
        if (pid1 == -1) { perror("fork failed"); return 0; }

        if (pid1 == 0) {
            // Handle input redirection (<)
            if (pCmdLine->inputRedirect != NULL) {
                int fd_in = open(pCmdLine->inputRedirect, O_RDONLY);
                if (fd_in == -1) { perror("failed to open input file"); _exit(1); }
                dup2(fd_in, STDIN_FILENO);
                close(fd_in);
            }
            
            // Redirect standard output to the write-end of the pipe
            close(STDOUT_FILENO);
            dup(pipefd[1]);
            
            // Close the pipe file descriptors
            close(pipefd[0]);
            close(pipefd[1]);
            
            // Execute command
            if (execvp(pCmdLine->arguments[0], pCmdLine->arguments) == -1) {
                perror("execvp failed");
                _exit(1);
            }
        }

        // PARENT PROCESS (Middle): Close the write-end of the pipe
        close(pipefd[1]);

        // --- SECOND CHILD PROCESS (Right side of pipe) ---
        pid2 = fork();
        if (pid2 == -1) { perror("fork failed"); return 0; }

        if (pid2 == 0) {
            // Handle output redirection (>)
            if (pCmdLine->next->outputRedirect != NULL) {
                int fd_out = open(pCmdLine->next->outputRedirect, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if (fd_out == -1) { perror("failed to open output file"); _exit(1); }
                dup2(fd_out, STDOUT_FILENO);
                close(fd_out);
            }
            
            // Redirect standard input to the read-end of the pipe
            close(STDIN_FILENO);
            dup(pipefd[0]);
            
            // Close the pipe file descriptor
            close(pipefd[0]);
            
            // Execute command
            if (execvp(pCmdLine->next->arguments[0], pCmdLine->next->arguments) == -1) {
                perror("execvp failed");
                _exit(1);
            }
        }

        // PARENT PROCESS (End): Close the read-end of the pipe
        close(pipefd[0]);
        
        // Wait for children if needed
        if (pCmdLine->blocking || pCmdLine->next->blocking) {
            waitpid(pid1, NULL, 0);
            waitpid(pid2, NULL, 0);
        }

        return 1; // Success
    } 
    // ---------------------------------------------------------
    // REGULAR COMMAND EXECUTION
    // ---------------------------------------------------------
    else {
        pid_t pid = fork();
        
        if (pid == -1) { 
            perror("fork failed"); 
            return 0; 
        }

        if (pid == 0) {
            // CHILD PROCESS
            // Handle input redirection (<)
            if (pCmdLine->inputRedirect != NULL) {
                int fd_in = open(pCmdLine->inputRedirect, O_RDONLY);
                if (fd_in == -1) { perror("failed to open input file"); _exit(1); }
                dup2(fd_in, STDIN_FILENO);
                close(fd_in);
            }
            
            // Handle output redirection (>)
            if (pCmdLine->outputRedirect != NULL) {
                int fd_out = open(pCmdLine->outputRedirect, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if (fd_out == -1) { perror("failed to open output file"); _exit(1); }
                dup2(fd_out, STDOUT_FILENO);
                close(fd_out);
            }
            
            // Execute command
            if (execvp(pCmdLine->arguments[0], pCmdLine->arguments) == -1) {
                perror("execvp failed");
                _exit(1); 
            }
        } 
        else {
            // PARENT PROCESS
            if (debug_mode) {
                fprintf(stderr, "PID: %d\n", pid);
                fprintf(stderr, "Executing command: %s\n", pCmdLine->arguments[0]);
                if (pCmdLine->blocking) {
                    fprintf(stderr, "Run in: Foreground\n");
                } else {
                    fprintf(stderr, "Run in: Background\n");
                }
            }
            
            // Wait for the specific child process if blocking
            if (pCmdLine->blocking) {
                if (waitpid(pid, NULL, 0) == -1) {
                    perror("waitpid failed");
                }
            } 
        }
        return 1; // Success
    }
}

// =========================================================================
// MAIN FUNCTION
// =========================================================================
int main(int argc, char **argv) {
    char cwd[PATH_MAX];
    char input_buffer[MAX_INPUT_SIZE];
    cmdLine *parsed_line;
    int debug_mode = 0;

    // Check for the "-d" debug flag in the command line arguments
    for (int i = 1; i < argc; i++) {
        if (strncmp(argv[i], "-d", 2) == 0) {
            debug_mode = 1;
            break;
        }
    }

    // Infinite shell loop
    while (1) {
        // Retrieve and print the current working directory
        if (getcwd(cwd, PATH_MAX) != NULL) {
            printf("%s$ ", cwd);
            fflush(stdout); // Ensure prompt is displayed immediately
        } else {
            perror("getcwd failed");
            exit(1);
        }

        // Read a line from stdin
        if (fgets(input_buffer, MAX_INPUT_SIZE, stdin) == NULL) break;
        
        // Check if the user entered the "quit" command
        if (strncmp(input_buffer, "quit", 4) == 0) break;
        
        // Parse the user input into a cmdLine structure
        parsed_line = parseCmdLines(input_buffer);
        if (parsed_line == NULL) continue; // Skip execution if input was empty

        // Handle built-in "cd" command
        if (strcmp(parsed_line->arguments[0], "cd") == 0) {
            if (parsed_line->arguments[1] != NULL) {
                if (chdir(parsed_line->arguments[1]) == -1) {
                    perror("cd failed");
                }
            }
            freeCmdLines(parsed_line); // Free memory and continue
            continue;
        }

        // Check for multiple pipes (only single pipe is supported in this lab)
        if (parsed_line->next != NULL && parsed_line->next->next != NULL) {
            fprintf(stderr, "Error: Only a single pipe is supported.\n");
            freeCmdLines(parsed_line);
            continue;
        }

        // Execute regular or pipeline commands
        execute(parsed_line, debug_mode);
        
        // At the end of Part 2, we must free the cmdLine on every iteration
        // because we don't save it in any linked list.
        freeCmdLines(parsed_line);
    }

    return 0;
}

