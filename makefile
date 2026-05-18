all: mypipeline myshell

mypipeline: mypipeline.c
	gcc -g -Wall -o mypipeline mypipeline.c

myshell: myshell.c LineParser.c LineParser.h
	gcc -g -Wall -o myshell myshell.c LineParser.c

clean:
	rm -f mypipeline myshell