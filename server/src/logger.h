#ifndef LOGGER_H
#define LOGGER_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LOG_LEVEL_INFO = 0,
    LOG_LEVEL_WARN = 1,
    LOG_LEVEL_ERROR = 2
} LogLevel;

/* Khoi tao module ghi log (neu file_path == NULL thi chi ghi ra console va DB) */
int logger_init(const char *file_path);

/* Dong file log khi tat server */
void logger_close(void);

/* Ham ghi log hoat dong dung chung (an toan da luong):
 * - Ghi ra console + file log kem moc thoi gian [YYYY-MM-DD HH:MM:SS]
 * - Dong thoi luu vao bang logs cua CSDL qua db_log_add()
 */
void log_write(LogLevel level, int user_id, const char *action, const char *fmt, ...);

#define LOG_INFO(uid, act, ...)  log_write(LOG_LEVEL_INFO,  (uid), (act), __VA_ARGS__)
#define LOG_WARN(uid, act, ...)  log_write(LOG_LEVEL_WARN,  (uid), (act), __VA_ARGS__)
#define LOG_ERROR(uid, act, ...) log_write(LOG_LEVEL_ERROR, (uid), (act), __VA_ARGS__)

#ifdef __cplusplus
}
#endif

#endif /* LOGGER_H */
