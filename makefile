all: mypipeline myshell looper

mypipeline: mypipeline.c
	gcc -g -Wall -o mypipeline mypipeline.c

myshell: myshell.c LineParser.c LineParser.h
	gcc -g -Wall -o myshell myshell.c LineParser.c

looper: looper.c
	gcc -g -Wall -o looper looper.c

clean:
	rm -f mypipeline myshell looper