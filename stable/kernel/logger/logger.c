#include "../include/va_list.h"
#include "../utils/panic.h"
#include "../klib/string.h"
#include "../klib/strbuff.h"
#include "../drivers/serial.h"
#include "../drivers/screen.h"
#include "../drivers/timer.h"
#include "../logger/logger.h"
#include "mem_log.h"

static char *level_captions[] = {
    "NONE",
    "CRIT",
    "ERROR",
    "WARN",
    "INFO",
    "DEBUG",
    "TRACE"
};



#define MAX_APPENDERS   8
typedef struct appender {
    log_level_t level;
    log_appender_func *write;
    void *context;
} appender_t;

static appender_t appenders[MAX_APPENDERS];
static int appender_count;

#define MAX_COL_WIDTHS  4 // time, module/process, file:line,  severity.
static int column_widths[MAX_COL_WIDTHS] = {0,};
log_level_t _logger_global_minimum_log_level;



// -------------------------------------------------------------------------

void logger_add_appender(log_appender_func *write, void *context, log_level_t level) {
    if (appender_count >= MAX_APPENDERS) {
        logger_append("LOGGER", NULL, 0, NULL, 0, LOG_LEVEL_WARN, "Log appenders array full, increase array size");
        return;
    }

    appenders[appender_count].write = write;
    appenders[appender_count].context = context;
    appenders[appender_count].level = level;

    // since we added this, echo the mem_log, if any
    write(context, mem_log_get_contents());
    
    appender_count++;
}

void logger_remove_appender(log_appender_func *write, void *context) {
    for (int i = 0; i < MAX_APPENDERS; i++) {
        if (appenders[i].write == write && appenders[i].context == context) {
            appenders[i].write = NULL;
            appenders[i].context = NULL;
            break;
        }
    }
}


void init_logger() {
    appender_count = 0;
    _logger_global_minimum_log_level = LOG_LEVEL_WARN;
}

void logger_set_global_minimum_log_level(log_level_t level) {
    _logger_global_minimum_log_level = level;
}

// --------------------------------------------------------------------------------------------------

static void _append_one_column(appender_t *app, const char *text, int col_num) {
    int len = text == NULL ? 0 : strlen(text);
    
    if (col_num < MAX_COL_WIDTHS) {
        if (len > column_widths[col_num])
            column_widths[col_num] = len;
    }

    if (text != NULL)
        app->write(app->context, text);
    
    if (col_num < MAX_COL_WIDTHS) {
        for (int i = 0; i < column_widths[col_num] - len; i++)
            app->write(app->context, " ");
    }

    app->write(app->context, " ");
}

static void _append_one_appender(const char *timing, const char *module_name, const char *file, unsigned line, const char *proc_name, pid_t pid, log_level_t level, const char *prompt, const char *message, appender_t *app) {
    char buffer[128] = {0,};
    if (!app->write)
        return;

    _append_one_column(app, timing, 0);

    if (proc_name != NULL) {
        _append_one_column(app, proc_name, 1);
    } else if (module_name != NULL) {
        _append_one_column(app, module_name, 1);
    }

    if (file != NULL && line > 0) {
        char *sep = strrchr(file, '/');
        sprintfn(buffer, sizeof(buffer), "%s:%u", sep == NULL ? file : sep + 1, line);
        _append_one_column(app, buffer, 2);
    }

    _append_one_column(app, level_captions[level], 3);

    if (prompt != NULL && prompt[0] != 0) {
        // prompt is a prefix for formatters
        app->write(app->context, prompt);
        app->write(app->context, " ");
    }
    app->write(app->context, message);
    app->write(app->context, "\n");
}

static void _append_all_appenders(const char *module_name, const char *file, unsigned line, const char *proc_name, pid_t pid, log_level_t level, const char *prompt, const char *message) {
    char timing[64];
    uint32_t msecs = (uint32_t)timer_get_uptime_msecs();
    sprintfn(timing, sizeof(timing), "%u.%03u", msecs / 1000, msecs % 1000);

    for (int i = 0; i < appender_count; i++) {
        appender_t *app = &appenders[i];
        if (app->write == 0)    continue;
        _append_one_appender(timing, module_name, file, line, proc_name, pid, level, prompt, message, app);
    }
}

// ----------------------------------------------------------------------

void logger_append(const char *module_name, const char *file, unsigned line, const char *proc_name, pid_t pid, log_level_t level, const char *format, ...) {
    if (format == NULL || strlen(format) == 0)
        return;

    va_list args;
    char message[256];
    va_start(args, format);
    vsprintfn(message, sizeof(message), format, args);
    va_end(args);

    _append_all_appenders(module_name, file, line, proc_name, pid, level, NULL, message);
}


struct _log_stream_printf_context {
    const char *timing;
    const char *module_name;
    const char *file;
    unsigned line;
    const char *proc_name;
    pid_t pid;
    log_level_t level;
    const char *prompt;
};

static void _log_stream_printf(log_write_stream_t *stream, const char *format, ...) {
    struct _log_stream_printf_context *ctx = (struct _log_stream_printf_context *)stream->context;

    va_list args;
    char message[256];
    va_start(args, format);
    vsprintfn(message, sizeof(message), format, args);
    va_end(args);

    _append_all_appenders(ctx->module_name, ctx->file, ctx->line, ctx->proc_name, ctx->pid, ctx->level, ctx->prompt, message);
}

static void _log_stream_print_fmt(log_write_stream_t *stream, char *prefix, log_formatter_t *formatter, ...) {
    struct _log_stream_printf_context *ctx = (struct _log_stream_printf_context *)stream->context;

    const char *original_prompt = ctx->prompt;
    if (prefix != NULL && prefix[0] != 0) {
        char composite_prompt[256] = {0};
        strncat(composite_prompt, ctx->prompt, sizeof(composite_prompt) - 1);
        strncat(composite_prompt, " ", sizeof(composite_prompt) - 1);
        strncat(composite_prompt, prefix, sizeof(composite_prompt) - 1);
        ctx->prompt = composite_prompt;
    }

    va_list args;
    va_start(args, formatter);
    formatter(stream, args);
    va_end(args);
    
    ctx->prompt = original_prompt;
}

void logger_append_using_formatter(const char *module_name, const char *file, unsigned line, const char *proc_name, pid_t pid, log_level_t level, const char *prompt, log_formatter_t *formatter, ...) {

    if (formatter == NULL)
        return;

    char timing[64];
    uint32_t msecs = (uint32_t)timer_get_uptime_msecs();
    sprintfn(timing, sizeof(timing), "%u.%03u", msecs / 1000, msecs % 1000);

    struct _log_stream_printf_context stream_context = {
        .level = level,
        .module_name = module_name,
        .file = file,
        .line = line,
        .proc_name = proc_name,
        .pid = pid,
        .timing = timing,
        .prompt = prompt
    };

    log_write_stream_t stream = {
        .printf    = _log_stream_printf,
        .print_fmt = _log_stream_print_fmt,
        .context = &stream_context,
    };

    va_list args;
    va_start(args, formatter);
    formatter(&stream, args);
    va_end(args);
}

static inline char is_printable(char c) {
    return (c >= ' ' && 'c' <= '~' ? c : '.');
}

void logger_append_hex(const char *module_name, const char *file, unsigned line, const char *proc_name, pid_t pid, log_level_t level, const void *buffer, size_t length, uint32_t start_address) {
    char last_row[16];
    bool have_last_row = false;
    bool star_given = false;
    const unsigned char *cptr = buffer;

    if (length == 0)
        return;

    
    while (length > 0) {
        if (have_last_row && memcmp(cptr, last_row, 16) == 0) {
            if (!star_given) {
                logger_append(module_name, file, line, proc_name, pid, level, "*");
                star_given = true;
            }

            cptr += 16;
            length -= length > 16 ? 16 : length;
            start_address += 16;
            continue;
        }

        uint32_t w0 = *(uint32_t *)(cptr +  0);
        uint32_t w1 = *(uint32_t *)(cptr +  4);
        uint32_t w2 = *(uint32_t *)(cptr +  8);
        uint32_t w3 = *(uint32_t *)(cptr + 12);

        logger_append(module_name, file, line, proc_name, pid, level,
            "%08x: %02x %02x %02x %02x %02x %02x %02x %02x  %02x %02x %02x %02x %02x %02x %02x %02x   %c%c%c%c%c%c%c%c %c%c%c%c%c%c%c%c   %4d %4d %4d %4d",
            start_address,
            cptr[0], cptr[1], cptr[2], cptr[3], 
            cptr[4], cptr[5], cptr[6], cptr[7],
            cptr[8], cptr[9], cptr[10], cptr[11], 
            cptr[12], cptr[13], cptr[14], cptr[15],
            is_printable(cptr[0]), is_printable(cptr[1]), is_printable(cptr[2]), is_printable(cptr[3]),
            is_printable(cptr[4]), is_printable(cptr[5]), is_printable(cptr[6]), is_printable(cptr[7]),
            is_printable(cptr[8]), is_printable(cptr[9]), is_printable(cptr[10]), is_printable(cptr[11]),
            is_printable(cptr[12]), is_printable(cptr[13]), is_printable(cptr[14]), is_printable(cptr[15]),
            w0, w1, w2, w3
        );

        memcpy(last_row, cptr, 16);
        have_last_row = true;
        star_given = false;

        cptr += 16;
        length -= length > 16 ? 16 : length;
        start_address += 16;
    }
}

// --------------------------------------------------------------------------------------------

log_level_t string_to_log_level(const char *level_str, log_level_t default_value) {
    if (!level_str) 
        return default_value;

    // Convert to lowercase for case-insensitive comparison
    char lower_level_str[32]; // Max length of log level string + null terminator
    strscpy(lower_level_str, level_str, sizeof(lower_level_str) - 1);
    lower_level_str[sizeof(lower_level_str) - 1] = '\0';
    for (int i = 0; lower_level_str[i]; i++) {
        lower_level_str[i] = tolower(lower_level_str[i]);
    }

    if (strcmp(lower_level_str, "critical") == 0) return LOG_LEVEL_CRIT;
    if (strcmp(lower_level_str, "error") == 0) return LOG_LEVEL_ERROR;
    if (strcmp(lower_level_str, "warn") == 0 || strcmp(lower_level_str, "warning") == 0) return LOG_LEVEL_WARN;
    if (strcmp(lower_level_str, "info") == 0) return LOG_LEVEL_INFO;
    if (strcmp(lower_level_str, "debug") == 0) return LOG_LEVEL_DEBUG;
    if (strcmp(lower_level_str, "trace") == 0) return LOG_LEVEL_TRACE;

    return default_value;
}

