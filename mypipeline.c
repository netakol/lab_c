#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

int main() {
    int pipefd[2]; // an array that contains both read and write end
    pid_t child1, child2;

    if (pipe(pipefd) == -1) {
            perror("pipe failed");
            exit(EXIT_FAILURE);
        }

    fprintf(stderr, "(parent_process>forking…)\n");
    child1 = fork();

    if (child1 == -1) {
        perror("fork 1 failed");
        exit(EXIT_FAILURE);
    }

    // the code of the first child
    if (child1 == 0) { 
        fprintf(stderr, "(child1>redirecting stdout to the write end of the pipe…)\n");
        
        // close the Stdout
        close(STDOUT_FILENO); 
        
        // duplicate the write end of the pipe into stdout
        dup(pipefd[1]); 
        
        // close the original ends of the pipes since we already duplicated them
        close(pipefd[0]);
        close(pipefd[1]);
        
        // run the commands 
        fprintf(stderr, "(child1>going to execute cmd: ps -xl)\n");
        char *args[] = {"ps", "-xl", NULL};
        execvp(args[0], args); // replace the current process and run new one
        
        // if we get here then the execvp failed
        perror("execvp child1 failed");
        exit(EXIT_FAILURE);
    }

    fprintf(stderr, "(parent_process>created process with id: %d)\n", child1);
    fprintf(stderr, "(parent_process>closing the write end of the pipe…)\n");
    // if this is in comment (not active) then we won't get back to the terminal directly (only with ctrl+c) 
    close(pipefd[1]); // close the write end of the dad


    fprintf(stderr, "(parent_process>forking…)\n");
    child2 = fork();

    if (child2 == -1) {
        perror("fork 2 failed");
        exit(EXIT_FAILURE);
    }

    // the code of the second child
    if (child2 == 0) { 
        fprintf(stderr, "(child2>redirecting stdin to the read end of the pipe…)\n");
        
        // close the Stdin (keyboard)
        close(STDIN_FILENO); 
        
        // duplicate the write end into the Stdin
        dup(pipefd[0]); 
        
        // close the original pipe for reading
        close(pipefd[0]);
        
        // run the command
        fprintf(stderr, "(child2>going to execute cmd: grep 5)\n");
        char *args[] = {"grep", "5", NULL};
        execvp(args[0], args);
        
        // if we get here then the execvp failed
        perror("execvp child2 failed");
        exit(EXIT_FAILURE);
    }

    fprintf(stderr, "(parent_process>created process with id: %d)\n", child2);
    fprintf(stderr, "(parent_process>closing the read end of the pipe…)\n");
    
    // this doesnt affet the functionality of the code, it is terminated when the childs are done. the problem is that we have File Descriptor Leak for the dad
    close(pipefd[0]); // close the read end of the father

    fprintf(stderr, "(parent_process>waiting for child processes to terminate…)\n");
    
    // if we put this in comment and line 51 close(pipefd[1]); , the program is ending. open read end in the father doesn't prevent getting EOF of the children.
    // when comment both waitpid the dad finished and immediatliy close, and the childs keep running in the back
    waitpid(child1, NULL, 0); // wait for the first child 
    waitpid(child2, NULL, 0); // wait for the second child
    // to know when both of the childs are done to get back to the terminal 

    fprintf(stderr, "(parent_process>exiting…)\n");
    return 0;
}