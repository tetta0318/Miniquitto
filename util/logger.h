#ifndef LOGGER_H_
#define LOGGER_H_

#include <stdio.h>

#define logf(lv, fmt, ...) lprintf(stderr, lv, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)

#define errorf(fmt, ...) logf('E', fmt, ##__VA_ARGS__)
#define warnf(fmt, ...) logf('W', fmt, ##__VA_ARGS__)
#define infof(fmt, ...) logf('I', fmt, ##__VA_ARGS__)
#define debugf(fmt, ...) logf('D', fmt, ##__VA_ARGS__)
#define tracef(fmt, ...) logf('T', fmt, ##__VA_ARGS__)
#define fatalf(fmt, ...) logf('F', fmt, ##__VA_ARGS__)

int lprintf(FILE *fp, int level, const char *file, int line, const char *func, const char *fmt, ...)
    __attribute__((format(printf, 6, 7)));

#endif
