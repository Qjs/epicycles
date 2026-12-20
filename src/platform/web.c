#include "platform/web.h"

#include <SDL3/SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#ifdef __EMSCRIPTEN__
static bool is_payload_char(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
}
#endif

static bool copy_out(const char *src, char *buf, size_t cap) {
    if (!src || !buf || cap == 0) {
        return false;
    }
    const size_t n = strlen(src);
    if (n == 0 || n + 1 > cap) {
        if (cap) buf[0] = '\0';
        return false;
    }
    memcpy(buf, src, n + 1);
    return true;
}

#ifdef __EMSCRIPTEN__
void web_init(int argc, char **argv) {
    (void)argc;
    (void)argv;
}

bool web_read_hash(char *buf, size_t cap) {
    const char *h = emscripten_run_script_string("location.hash");
    if (h && h[0] == '#') {
        ++h;
    }
    return copy_out(h, buf, cap);
}

bool web_page_base(char *buf, size_t cap) {
    return copy_out(emscripten_run_script_string("location.origin + location.pathname"), buf, cap);
}

void web_set_hash(const char *payload) {
    /* Only base64url characters ever reach the script string, so nothing can break out of the quotes. */
    for (const char *p = payload; *p; ++p) {
        if (!is_payload_char(*p)) {
            return;
        }
    }
    const size_t n = strlen(payload) + 64;
    char *js = SDL_malloc(n);
    if (!js) {
        return;
    }
    snprintf(js, n, "history.replaceState(null, '', '#%s')", payload);
    emscripten_run_script(js);
    SDL_free(js);
}
#else
static const char *s_native_hash;

void web_init(int argc, char **argv) {
    if (argc > 1) {
        const char *h = strrchr(argv[1], '#');
        s_native_hash = h ? h + 1 : argv[1];
    }
}

bool web_read_hash(char *buf, size_t cap) {
    return copy_out(s_native_hash, buf, cap);
}

bool web_page_base(char *buf, size_t cap) {
    return copy_out("epicycles:", buf, cap);
}

void web_set_hash(const char *payload) {
    (void)payload;
}
#endif

void web_open_file_picker(void) {
#ifdef __EMSCRIPTEN__
    emscripten_run_script("document.getElementById('epi-file').click()");
#endif
}

bool web_is_touch(void) {
#ifdef __EMSCRIPTEN__
    return emscripten_run_script_int("(window.matchMedia && matchMedia('(pointer: coarse)').matches) ? 1 : 0") != 0;
#else
    return false;
#endif
}

WebCopyResult web_copy_text(const char *text) {
#ifdef __EMSCRIPTEN__
    /* SDL 3.2's web port keeps clipboard text in its own memory only, so talk to the browser directly. */
    /* The page's epiCopy() reads the string straight from the heap, so nothing needs escaping. */
    char js[64];
    snprintf(js, sizeof js, "epiCopy(%lu)", (unsigned long)(uintptr_t)text);
    emscripten_run_script(js);
    return WEB_COPY_PENDING;
#else
    printf("%s\n", text);
    fflush(stdout);
    return SDL_SetClipboardText(text) ? WEB_COPY_COPIED : WEB_COPY_FAILED;
#endif
}
