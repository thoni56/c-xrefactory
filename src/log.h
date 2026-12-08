/**
 * Copyright (c) 2020 rxi
 *
 * This library is free software; you can redistribute it and/or modify it
 * under the terms of the MIT license. See `log.c` for details.
 */

#ifndef LOG_H
#define LOG_H

#include <stdio.h>
#include <stdarg.h>
#include <stdbool.h>
#include <time.h>

#define LOG_VERSION "0.2.0"

typedef struct {
  va_list ap;
  const char *fmt;
  const char *file;
  struct tm *time;
  void *udata;
  int line;
  int level;
} log_Event;

typedef void (*log_LogFn)(log_Event *ev);
typedef void (*log_LockFn)(bool lock, void *udata);

typedef enum {
    LOG_DEBUG, LOG_TRACE, LOG_INFO, LOG_WARN, LOG_ERROR, LOG_FATAL
} LogLevel;

/* The lowest level that the console or a callback logs. A call below it does not call
 * log_log() and does not evaluate its arguments, so a disabled log_debug() costs a compare */
extern int log_lowest_level;

#define log_at(level, ...) \
    ((level) >= log_lowest_level ? log_log(level, __FILE__, __LINE__, __VA_ARGS__) : (void)0)

#define log_debug(...) log_at(LOG_DEBUG, __VA_ARGS__)
#define log_trace(...) log_at(LOG_TRACE, __VA_ARGS__)
#define log_info(...)  log_at(LOG_INFO,  __VA_ARGS__)
#define log_warn(...)  log_at(LOG_WARN,  __VA_ARGS__)
#define log_error(...) log_at(LOG_ERROR, __VA_ARGS__)
#define log_fatal(...) log_at(LOG_FATAL, __VA_ARGS__)

const char* log_level_string(int level);
void log_set_lock(log_LockFn fn, void *udata);
void log_set_level(int level);
void log_set_quiet(bool enable);
int log_add_callback(log_LogFn fn, void *udata, int level);
int log_add_fp(FILE *fp, int level);

void log_log(LogLevel level, const char *file, int line, const char *fmt, ...);

void log_indent(void);
void log_outdent(void);

#endif
