#ifndef GBLOG_H
#define GBLOG_H

#ifdef GB_LOG_STDERR
#include <stdio.h>
#define GB_LOG(...) fprintf(stderr, __VA_ARGS__)
#else
#define GB_LOG(...) ((void)0)
#endif

#endif
