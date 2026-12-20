#ifndef EPI_PLATFORM_WEB_H
#define EPI_PLATFORM_WEB_H

#include <stdbool.h>
#include <stddef.h>

/* The page address and clipboard. On the web this is the project's only JavaScript:
 * emscripten_run_script_string (read location) and emscripten_run_script (history.replaceState).
 * Natively, argv[1] stands in for the hash (a bare payload or a URL containing '#'). */
void web_init(int argc, char **argv);
bool web_read_hash(char *buf, size_t cap);    /* without '#'; false if empty or too long */
bool web_page_base(char *buf, size_t cap);    /* origin + pathname; natively "epicycles:" */
void web_set_hash(const char *payload);       /* history.replaceState(null, '', '#' + payload) */
/* Hand a link to the user. Natively: SDL clipboard + stdout, returns WEB_COPY_COPIED or WEB_COPY_FAILED.
 * Web: phones get the share sheet, others the clipboard; the result arrives later through
 * epi_web_copy_done(int) (see app.c) and this returns WEB_COPY_PENDING. */
typedef enum { WEB_COPY_FAILED = 0, WEB_COPY_COPIED = 1, WEB_COPY_SHARED = 2, WEB_COPY_CANCELLED = 3,
               WEB_COPY_PENDING = 4 } WebCopyResult;
WebCopyResult web_copy_text(const char *text);
/* Web: click the page's hidden file input (the click must follow a user gesture). Native: no-op. */
void web_open_file_picker(void);
/* Web: the main pointer is coarse (a finger). Native: false. */
bool web_is_touch(void);

#endif
