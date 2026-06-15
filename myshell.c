#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <linux/limits.h> 
#include "LineParser.h"
#include <sys/wait.h>
#include <signal.h>
#include <fcntl.h>

#define HISTLEN 10 // PART 4

// Global variable to track debug mode
int debug_mode = 0;

// C 3
// define states for the processes in the process list
#define TERMINATED  -1
#define RUNNING      1
#define SUSPENDED    0

typedef struct process{
    cmdLine* cmd;   /* the parsed command line*/
    pid_t pid; 	    /* the process id that is running the command*/
    int status;     /* status of the process: RUNNING/SUSPENDED/TERMINATED */
    struct process *next;	/* next process in chain */
} process;

// Global variable to hold the process list
process* global_process_list = NULL; // Initialize global list the process list to NULL 

// C-3b
// help function to update the status of a process in the process list
void updateProcessStatus(process* process_list, int pid, int status) {
    process* current = process_list;
    while (current != NULL) {
        if (current->pid == pid) {
            current->status = status;
            return;
        }
        current = current->next;
    }
}

// C-3b
// help function to scan and active update of the status of the processes in the process list
void updateProcessList(process **process_list) {
    process* current = *process_list;
    int status;
    pid_t result;

    while (current != NULL) {
        // WNOHANG prevents blocking, WUNTRACED and WCONTINUED detect stops and resumptions
        result = waitpid(current->pid, &status, WNOHANG | WUNTRACED | WCONTINUED);

        if (result > 0) {
            if (WIFEXITED(status) || WIFSIGNALED(status)) {
                current->status = TERMINATED;
            } else if (WIFSTOPPED(status)) {
                current->status = SUSPENDED;
            } else if (WIFCONTINUED(status)) {
                current->status = RUNNING;
            }
        } else if (result == -1) {
            current->status = TERMINATED; // if waitpid returns -1, it means the process has terminated
        }
        current = current->next;
    }
}

// C-3a
// help function to add a process to the process list
void addProcess(process** process_list, cmdLine* cmd, pid_t pid) {
    process* new_proc = (process*)malloc(sizeof(process));
    if (new_proc == NULL) {
        perror("malloc failed in addProcess");
        return;
    }
    new_proc->cmd = cmd; 
    new_proc->pid = pid;
    new_proc->status = RUNNING; // new processes are initially running
    new_proc->next = *process_list;
    *process_list = new_proc;
}

// C-3a
// help function to print the process list and delete terminated processes from the list
void printProcessList(process** process_list) {
    updateProcessList(process_list); // update the status of the processes in the process list before printing
    
    printf("PID          STATUS       Command\n");
    
    process* current = *process_list;

    while (current != NULL) {
        char* status_str;
        if (current->status == TERMINATED) {
            status_str = "Terminated";
        } else if (current->status == RUNNING) {
            status_str = "Running";
        } else if (current->status == SUSPENDED) {
            status_str = "Suspended";
        }

        printf("%-12d %-12s ", current->pid, status_str);
        
        cmdLine* c = current->cmd;
        for (int i = 0; i < c->argCount; i++) {
            printf("%s ", c->arguments[i]);
        }
        printf("\n");
        current = current->next;
    }

    // clean up the process list by removing terminated processes
    process* prev = NULL;
    current = *process_list;

    while (current != NULL) {
        if (current->status == TERMINATED) {
            process* to_delete = current;
            
            if (prev == NULL) {
                *process_list = current->next;
                current = *process_list;
            } else {
                prev->next = current->next;
                current = current->next;
            }

            
            if (to_delete->cmd != NULL) {
                to_delete->cmd->next = NULL; 
                freeCmdLines(to_delete->cmd);
            }
            free(to_delete);
        } 
        else {
            prev = current;
            current = current->next;
        }
    }
}

// C-3a
// release memory allocated for the process list, used when exiting the shell
void freeProcessList(process* process_list) {
    process* curr = process_list;
    process* next_node;
    
    while (curr != NULL) {
        next_node = curr->next;            // Save the next pointer
        freeCmdLines(curr->cmd);           // Free the parsed command line
        free(curr);                        // Free the process node itself
        curr = next_node;                  // Move to the next node
    }
}

// PART 4 - History implementation
char *history_list[HISTLEN] = {NULL};
int history_count = 0;

// PART 4 - History helper functions
void addToHistory(const char *cmdLine) {
    int idx = history_count % HISTLEN;
    if (history_list[idx] != NULL) {
        free(history_list[idx]);
    }
    history_list[idx] = strdup(cmdLine);
    history_count++;
}

void printHistory() {
    int oldest = (history_count < HISTLEN) ? 1 : (history_count - HISTLEN + 1);
    for (int i = oldest; i <= history_count; i++) {
        int idx = (i - 1) % HISTLEN;
        printf("%d %s", i, history_list[idx]); // The cmdLine already contains \n
    }
}

void freeHistory() {
    for (int i = 0; i < HISTLEN; i++) {
        if (history_list[i] != NULL) {
            free(history_list[i]);
        }
    }
}


void execute(cmdLine *pCmdLine){
    // execv replaces the current process image (Shell's code) 
    // with a new process image (the program we want to run)
    if (execvp(pCmdLine->arguments[0], pCmdLine->arguments) == -1) {
        // If execv returns, it means there was an error
        perror("Execution failed");

        ///////new
        // Clean inherited memory before the child exits
        freeProcessList(global_process_list);
        freeHistory();
        freeCmdLines(pCmdLine);

        _exit(1);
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
        } 
        else {
            perror("getcwd() error");

            freeProcessList(global_process_list);
            freeHistory();
            exit(1);
        }

        // Read user input 
        if (fgets(input, sizeof(input), stdin) == NULL) {
            break; 
        }

        // PART 4 - History Execution (!! or !n)
        if (input[0] == '!') {
            int cmd_num = -1;
            if (input[1] == '!') { // "!!" command
                if (history_count == 0) {
                    fprintf(stderr, "Error: History is empty\n");
                    continue;
                }
                cmd_num = history_count;
            } else { // "!n" command
                cmd_num = atoi(&input[1]);
                int oldest = (history_count < HISTLEN) ? 1 : (history_count - HISTLEN + 1);
                if (cmd_num < oldest || cmd_num > history_count || cmd_num <= 0) {
                    fprintf(stderr, "Error: Invalid history command number\n");
                    continue;
                }
            }
            
            // Retrieve the command from history and overwrite the input buffer
            int idx = (cmd_num - 1) % HISTLEN;
            strcpy(input, history_list[idx]);
        }

        // PART 4 - Add the unparsed command to history
        addToHistory(input);

        // Check if the user wants to quit
        if (strcmp(input, "quit\n") == 0) {
            printf("Exiting shell\n");
            freeProcessList(global_process_list); //  PART 3 - Free the process list before exitin
            freeHistory();                        // <--- התוספת שלנו! מנקה את ההיסטוריה
            break; 
        }

        // Parse the input and execute the command
        struct cmdLine *cmd = parseCmdLines(input);
        if (cmd == NULL) continue; 

        // PART 4 - add the "history" command to print the history list
        if (strcmp(cmd->arguments[0], "history") == 0) {
            printHistory();
            freeCmdLines(cmd);
            continue;
        }

        // PART 3 - add the "procs" command to print the process list
        if (strcmp(cmd->arguments[0], "procs") == 0) {
            printProcessList(&global_process_list);
            freeCmdLines(cmd);
            continue;
        }
        
        // C PART 2 - check for ilegal paths in pipe
        if (cmd->next != NULL) {
            if (cmd->outputRedirect != NULL || cmd->next->inputRedirect != NULL) {
                fprintf(stderr, "Error: Invalid pipeline redirection.\n");
                freeCmdLines(cmd);
                continue;
            }
        }


        // 2 + PART 3 - add the "stop", "wakeup", "ice", and "nuke" commands to control processes in the process list
        // stop <pid>
        if (strcmp(cmd->arguments[0], "stop") == 0) {
            pid_t target_pid = atoi(cmd->arguments[1]); // Convert string PID to integer

            if (kill(target_pid, SIGSTOP) == 0) {
                updateProcessStatus(global_process_list, target_pid, SUSPENDED);
                printf("Signal SIGSTOP sent to process %d\n", target_pid);
            } 
            else { 
                perror("stop failed"); 
            }
            
            // kill(target_pid, SIGSTOP); 
            freeCmdLines(cmd);
            continue;
        }

        // wakeup <pid>
        if (strcmp(cmd->arguments[0], "wakeup") == 0) {
            pid_t target_pid = atoi(cmd->arguments[1]);
            
            if (kill(target_pid, SIGCONT) == 0) {
                updateProcessStatus(global_process_list, target_pid, RUNNING);
                printf("Signal SIGCONT sent to process %d\n", target_pid);
            } 
            else { 
                perror("wakeup failed"); 
            }

            //kill(target_pid, SIGCONT);
            freeCmdLines(cmd);
            continue;
        }

        // ice <pid>
        if (strcmp(cmd->arguments[0], "ice") == 0) {
            pid_t target_pid = atoi(cmd->arguments[1]);

            if (kill(target_pid, SIGINT) == 0) {
                updateProcessStatus(global_process_list, target_pid, TERMINATED);
                printf("Signal SIGINT sent to process %d\n", target_pid);
            } 
            else { 
                perror("ice failed"); 
            }

            //kill(target_pid, SIGINT);
            freeCmdLines(cmd);
            continue;
        }

        // nuke <pid>
        if (strcmp(cmd->arguments[0], "nuke") == 0) {
            pid_t target_pid = atoi(cmd->arguments[1]);
            // Sending SIGKILL to -PID (negative) sends it to the whole process group

            if (kill(-target_pid, SIGKILL) == 0) {
                updateProcessList(&global_process_list);
                printf("Signal SIGKILL sent to process group %d\n", target_pid);
            } 
            else { 
                perror("nuke failed"); 
            }

            //kill(-target_pid, SIGKILL);        
            freeCmdLines(cmd);
            continue;
        }


        // 1b
        if (strcmp(cmd->arguments[0], "cd") == 0) {
            // cmd->arguments[1] contains the path
            if (chdir(cmd->arguments[1]) == -1) {
                // If chdir fails, print error to stderr
                perror("cd failed");
            }
            
            // Cleanup and skip the fork
            freeCmdLines(cmd);
            continue;
        }

        // 1a
        // Fork a child process to execute the command
        // C PART 2 
        // check if the command is a pipe command and if so, create a pipe and set up the file descriptors accordingly
        if (cmd->next != NULL) {
            int pipefd[2];
            if (pipe(pipefd) == -1) {
                perror("pipe failed");
                freeCmdLines(cmd);
                continue;
            }

            // --- Child 1: Executes the left-hand side command (e.g., ls) ---            
            pid_t child1 = fork();
            if (child1 == -1) {
                perror("fork child1 failed");
                freeCmdLines(cmd);
                continue;
            }
            
            if (child1 == 0) { // Left child process code
                setpgid(0, 0); // Set the process group ID to the child's PID to allow group signal handling
                // Valid input redirection (<) for the first command if it exists
                if (cmd->inputRedirect != NULL) {
                    int fd_in = open(cmd->inputRedirect, O_RDONLY);
                    if (fd_in == -1) { 
                        perror("error opening input file"); 

                        freeProcessList(global_process_list);
                        freeHistory();
                        freeCmdLines(cmd);
                        _exit(1); 
                    }
                    dup2(fd_in, STDIN_FILENO);
                    close(fd_in);
                }
                
                // Redirect child's stdout to the write end of the pipe
                dup2(pipefd[1], STDOUT_FILENO);
                
                // Close original pipe file descriptors
                close(pipefd[0]);
                close(pipefd[1]);
                
                ///new
                // Free the right side of the pipe in child1 before executing to prevent leaks on failure
                cmdLine* right_cmd = cmd->next;
                cmd->next = NULL;
                freeCmdLines(right_cmd);
                
                execute(cmd); 
            }

            // Parent closes the write end immediately after the first fork
            setpgid(child1, child1); // Set the process group ID for the first child to its own PID
            close(pipefd[1]);

            // --- Child 2: Executes the right-hand side command (e.g., grep) ---            
            pid_t child2 = fork();
            if (child2 == -1) {
                perror("fork child2 failed");
                freeCmdLines(cmd);
                continue;
            }
            
            if (child2 == 0) { // Right child process code
                setpgid(0, child1); // Join the process group of child1
                
                // Redirect child's stdin to the read end of the pipe
                dup2(pipefd[0], STDIN_FILENO);
                close(pipefd[0]); // Close original pipe read end
                
                // Valid output redirection (>) for the second command if it exists
                if (cmd->next->outputRedirect != NULL) {
                    int fd_out = open(cmd->next->outputRedirect, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                    if (fd_out == -1) { 
                        perror("error opening output file"); 

                        freeProcessList(global_process_list);
                        freeHistory();
                        freeCmdLines(cmd);
                        _exit(1); 
                    }
                    dup2(fd_out, STDOUT_FILENO);
                    close(fd_out);
                }
                
                //new 
                cmdLine* right_cmd = cmd->next;
                cmd->next = NULL;
                freeCmdLines(cmd); 

                execute(right_cmd); // Dynamic execution of the next command in the list
                //execute(cmd->next); // Dynamic execution of the next command in the list
            }

            // Parent closes the read end of the pipe
            setpgid(child2, child1);
            close(pipefd[0]);

            // PART 3 - Add both child processes to the process list
            /* ///////new
            addProcess(&global_process_list, cmd, child1);
            addProcess(&global_process_list, cmd->next, child2);
            */
            cmdLine* next_cmd = cmd->next;
            cmd->next = NULL; // Sever the link to prevent double free in freeProcessList
            addProcess(&global_process_list, cmd, child1);
            addProcess(&global_process_list, next_cmd, child2);

            // Synchronization and waiting only if the command is blocking (without & at the end)
            if (cmd->blocking == 1 || next_cmd->blocking == 1) {
                waitpid(child2, NULL, 0);
                waitpid(child1, NULL, 0);
            }
        } 
        // the command is not a pipe command, proceed with the normal fork and execute - original code from lab 2
        else {
            pid_t pid = fork();

            setpgid(pid, pid); // Set the process group ID for the child to its own PID to allow group signal handling

            if (pid == -1) {
                perror("fork failed");

                freeProcessList(global_process_list);
                freeHistory();
                freeCmdLines(cmd);
                _exit(1);
            } 
            else if (pid == 0) {  //Child Process
                //3
                if (cmd->inputRedirect != NULL) {
                    int fd_in = open(cmd->inputRedirect, O_RDONLY); // Open file for reading
                    if (fd_in == -1) {  
                        perror("error opening input file"); 

                        freeProcessList(global_process_list);
                        freeHistory();
                        freeCmdLines(cmd);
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

                        freeProcessList(global_process_list);
                        freeHistory();
                        freeCmdLines(cmd);
                        _exit(1); 
                    }
                    //Redirect standard output to the file created by the user
                    dup2(fd_out, STDOUT_FILENO);
                    close(fd_out);
                }
                
                execute(cmd);
            } 
            else {
                setpgid(0, 0); // Create a new process group for the single command

                if (debug_mode) {
                    //Print debug information to stderr
                    fprintf(stderr, "PID: %d\n", pid);
                    fprintf(stderr, "Executing command: %s\n", cmd->arguments[0]);
                    fprintf(stderr, "Mode: %s\n", cmd->blocking ? "Foreground" : "Background");
                }

                // PART 3 - Add the child process to the process list
                addProcess(&global_process_list, cmd, pid);

                //1c
                if (cmd->blocking == 1) {
                    // The parent waits for the specific child process to terminate
                    waitpid(pid, NULL, 0);
                }
            }
        }

        
    }
    return 0;
}