#include "logger.h"
#include "../db/db.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static FILE *g_log_file = NULL;
static pthread_mutex_t g_log_mutex = PTHREAD_MUTEX_INITIALIZER;

static const char *level_to_str(LogLevel level) {
    switch (level) {
        case LOG_LEVEL_INFO:  return "INFO";
        case LOG_LEVEL_WARN:  return "WARN";
        case LOG_LEVEL_ERROR: return "ERROR";
        default:              return "INFO";
    }
}

static void format_timestamp(char *out, size_t out_sz) {
    time_t now = time(NULL);
    struct tm tm_buf;
#ifdef _WIN32
    localtime_s(&tm_buf, &now);
#else
    localtime_r(&now, &tm_buf);
#endif
    strftime(out, out_sz, "%Y-%m-%d %H:%M:%S", &tm_buf);
}

int logger_init(const char *file_path) {
    pthread_mutex_lock(&g_log_mutex);
    if (g_log_file) {
        fclose(g_log_file);
        g_log_file = NULL;
    }
    if (file_path && file_path[0] != '\0') {
        g_log_file = fopen(file_path, "a");
        if (!g_log_file) {
            pthread_mutex_unlock(&g_log_mutex);
            return -1;
        }
    }
    pthread_mutex_unlock(&g_log_mutex);
    return 0;
}

void logger_close(void) {
    pthread_mutex_lock(&g_log_mutex);
    if (g_log_file) {
        fflush(g_log_file);
        fclose(g_log_file);
        g_log_file = NULL;
    }
    pthread_mutex_unlock(&g_log_mutex);
}

void log_write(LogLevel level, int user_id, const char *action, const char *fmt, ...) {
    char detail[512];
    detail[0] = '\0';

    if (fmt && fmt[0] != '\0') {
        va_list args;
        va_start(args, fmt);
        vsnprintf(detail, sizeof(detail), fmt, args);
        va_end(args);
    }

    char ts[32];
    format_timestamp(ts, sizeof(ts));
    const char *lv = level_to_str(level);
    const char *act = (action && action[0] != '\0') ? action : "SYSTEM";

    pthread_mutex_lock(&g_log_mutex);

    FILE *console = (level == LOG_LEVEL_ERROR) ? stderr : stdout;
    fprintf(console, "[%s] [%s] [user=%d] [%s] %s\n", ts, lv, user_id, act, detail);
    fflush(console);

    if (g_log_file) {
        fprintf(g_log_file, "[%s] [%s] [user=%d] [%s] %s\n", ts, lv, user_id, act, detail);
        fflush(g_log_file);
    }

    pthread_mutex_unlock(&g_log_mutex);

    /* Luu vet hoat dong vao bang logs cua CSDL (neu DB da duoc khoi tao) */
    db_log_add(user_id, act, detail);
}
