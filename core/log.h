#ifndef LOG_H
#define LOG_H

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define LOG_LOCK_ACQUIRE
#define LOG_LOCK_RELEASE

#define LOG_LEVEL_FATAL 0
#define LOG_LEVEL_INFO  1
#define LOG_LEVEL_DEBUG 2

#ifndef LOG_LEVEL
#define LOG_LEVEL INFO
#endif

#ifndef LOG_PREFIX
#define LOG_PREFIX ""
#endif

#ifndef LOG_SUFFIX
#define LOG_SUFFIX "\n"
#endif

#define LOG_PASTE(LEVEL)  LOG_LEVEL##_##LEVEL
#define LOG_EXPAND(LEVEL) LOG_PASTE(LEVEL)
#define LOG_LEVEL_        LOG_EXPAND(LOG_LEVEL)

#define LOG_MAX_LEN 1024
#define log_printf(fmt, ...)                                                   \
    do {                                                                       \
        char msg[LOG_MAX_LEN];                                                 \
        int n = snprintf(msg, LOG_MAX_LEN, fmt, ##__VA_ARGS__);                \
        if (write(STDOUT_FILENO, msg, n) == -1) {                              \
            perror("write stdout");                                            \
            exit(EXIT_FAILURE);                                                \
        }                                                                      \
    } while (0)

#define log_warn(fmt, ...)                                                     \
    do {                                                                       \
        log_printf(LOG_PREFIX);                                                \
        log_printf(fmt, ##__VA_ARGS__);                                        \
        log_printf(LOG_SUFFIX);                                                \
    } while (0)

#if LOG_LEVEL_ >= LOG_LEVEL_DEBUG
#define log_debug(fmt, ...)                                                    \
    do {                                                                       \
        log_printf(LOG_PREFIX);                                                \
        log_printf(fmt, ##__VA_ARGS__);                                        \
        log_printf(LOG_SUFFIX);                                                \
    } while (0)
#else
#define log_debug log_none
#endif

#if LOG_LEVEL_ >= LOG_LEVEL_INFO
#define log_info(fmt, ...)                                                     \
    do {                                                                       \
        log_printf(LOG_PREFIX);                                                \
        log_printf(fmt, ##__VA_ARGS__);                                        \
        log_printf(LOG_SUFFIX);                                                \
    } while (0)
#else
#define log_info log_none
#endif

/* log_fatal always prints the message and exits with EXIT_FAILURE.
 *
 * It indicates a fatal error was detected, but it is a possibly expected error
 * (in contrast to abort below).
 */
#define log_fatal(fmt, ...)                                                    \
    do {                                                                       \
        log_printf(LOG_PREFIX);                                                \
        log_printf(fmt, ##__VA_ARGS__);                                        \
        log_printf(LOG_SUFFIX);                                                \
        exit(EXIT_FAILURE);                                                    \
    } while (0)

#define log_none(...)                                                          \
    do {                                                                       \
    } while (0)

#endif /* LOG_H */
