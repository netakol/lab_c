#include <stdio.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <signal.h>
#include <string.h>

void handler(int sig)
{
	// Print the received signal name using strsignal
	printf("\nReceived Signal : %s\n", strsignal(sig));

	// Set the signal handler to default
	signal(sig, SIG_DFL);

	// Raise the signal again. 
    // If sig is SIGTSTP, the process will pause here and wait for SIGCONT.
	raise(sig);

	// Re-register the signal handler for SIGTSTP and SIGCONT
	if (sig == SIGTSTP){
		signal(SIGCONT, handler);
	}
	else if (sig == SIGCONT){
		signal(SIGTSTP, handler);
	}
	
}

int main(int argc, char **argv)
{

	printf("Starting the program\n");
	signal(SIGINT, handler);
	signal(SIGTSTP, handler);
	signal(SIGCONT, handler);

	while (1)
	{
		sleep(1);
	}

	return 0;
}