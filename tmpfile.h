#ifndef TMPFILE
#define TMPFILE

#include <ruby.h>
#include <stdio.h>

typedef struct tmpfile
	{
		FILE *fp;
		char filename[256];
		char flags[16];
		int no_unlink;
	} Tmpfile;

#endif //TMPFILE
