#ifndef LOG_H
#define LOG_H

#include <stdarg.h>

int _write(int file, char *data, int length);
int printf(const char *format, ...);
int log_printf(const char *format, ...);
void log_vprintf(const char *format, va_list arguments);
void log_message(const char *tag, const char *format, ...);

#define LOG_INFO(...)  log_message("INFO", __VA_ARGS__)
#define LOG_DEBUG(...) log_message("DEBUG", __VA_ARGS__)
#define LOG_WARN(...)  log_message("WARN", __VA_ARGS__)
#define LOG_ERROR(...) log_message("ERROR", __VA_ARGS__)
#define LOG_TAG(tag, ...) log_message((tag), __VA_ARGS__)

#endif
