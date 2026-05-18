#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <linux/limits.h> 
#include "LineParser.h"
#include <sys/wait.h>
#include <signal.h>
#include <fcntl.h>

// Global variable to track debug mode
int debug_mode = 0;

void execute(cmdLine *pCmdLine){
    //execv replaces the current process image (Shell's code) 
    //with a new process image (the program we want to run)
    if (execvp(pCmdLine->arguments[0], pCmdLine->arguments) == -1) {
        // If execv returns, it means there was an error
        perror("Execution failed");
        _exit(1);
    }
}

// Function to handle built-in commands
// Returns 1 if a built-in command was executed, 0 otherwise
int handle_built_in_commands(struct cmdLine *cmd) {
    //stop <pid>
    if (strcmp(cmd->arguments[0], "stop") == 0) {
        pid_t target_pid = atoi(cmd->arguments[1]); // Convert string PID to integer
        kill(target_pid, SIGSTOP);
        return 1;
    }

    //wakeup <pid>
    if (strcmp(cmd->arguments[0], "wakeup") == 0) {
        pid_t target_pid = atoi(cmd->arguments[1]);
        kill(target_pid, SIGCONT);
        return 1;
    }

    //ice <pid>
    if (strcmp(cmd->arguments[0], "ice") == 0) {
        pid_t target_pid = atoi(cmd->arguments[1]);
        kill(target_pid, SIGINT);
        return 1;
    }

    //nuke <pid>
    if (strcmp(cmd->arguments[0], "nuke") == 0) {
        pid_t target_pid = atoi(cmd->arguments[1]);
        // Sending SIGKILL to -PID (negative) sends it to the whole process group
        kill(-target_pid, SIGKILL);        
        return 1;
    }

    //1b
    if (strcmp(cmd->arguments[0], "cd") == 0) {
        // cmd->arguments[1] contains the path
        if (chdir(cmd->arguments[1]) == -1) {
            // If chdir fails, print error to stderr
            perror("cd failed");
        }
        return 1;
    }

    return 0; // Not a built-in command
}

// Function to handle I/O redirections
void handle_redirections(struct cmdLine *cmd) {
    if (cmd->inputRedirect != NULL) {
        int fd_in = open(cmd->inputRedirect, O_RDONLY); // Open file for reading
        if (fd_in == -1) {  
            perror("error opening input file"); 
            _exit(1); 
        }
        //Redirect standard input to the file created by the user
        dup2(fd_in, STDIN_FILENO);
        close(fd_in);
    }

    if (cmd->outputRedirect != NULL) {
        // Open file for writing (create if it doesn't exist, truncate if it does)
        int fd_out = open(cmd->outputRedirect, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd_out == -1) {
            perror("error opening output file"); 
            _exit(1); 
        }
        //Redirect standard output to the file created by the user
        dup2(fd_out, STDOUT_FILENO);
        close(fd_out);
    }
}

// Function to handle the forking and execution of external commands
void execute_external_command(struct cmdLine *cmd) {
    //1a
    // Fork a child process to execute the command
    pid_t pid = fork();

    if (pid == -1) {
        perror("fork failed");
        return;
    } else if (pid == 0) {  //Child Process
        handle_redirections(cmd);
        execute(cmd);
    } else {
        if (debug_mode) {
            //Print debug information to stderr
            fprintf(stderr, "PID: %d\n", pid);
            fprintf(stderr, "Executing command: %s\n", cmd->arguments[0]);
            fprintf(stderr, "Mode: %s\n", cmd->blocking ? "Foreground" : "Background");
        }

        //1c
        if (cmd->blocking == 1) {
            // The parent waits for the specific child process to terminate
            waitpid(pid, NULL, 0);
        }
    }
}

int main(int argc, char **argv) {
    char cwd[PATH_MAX];
    char input[2048];

    // Check for debug flag -d
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-d") == 0) {
            debug_mode = 1;
            break;
        }
    }

    while (1) {
        if (getcwd(cwd, PATH_MAX) != NULL) {
            printf("%s> ", cwd); // Print the current working directory as the prompt
        } else {
            perror("getcwd() error");
            return 1;
        }

        // Read user input
        if (fgets(input, sizeof(input), stdin) == NULL) {
            break; 
        }

        // Check if the user wants to quit
        if (strcmp(input, "quit\n") == 0) {
            printf("Exiting shell\n");
            break; 
        }
        
        // Parse the input and execute the command
        struct cmdLine *cmd = parseCmdLines(input);
        if (cmd == NULL) continue; 

        // Check if the command is a built-in command
        if (handle_built_in_commands(cmd)) {
            freeCmdLines(cmd);
            continue;
        }

        // If not a built-in command, execute it as an external command
        execute_external_command(cmd);

        freeCmdLines(cmd); 
    }
    return 0;
}