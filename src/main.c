#include "app.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

static void web_frame(void *arg) {
    app_frame((App *)arg);
}
#endif

int main(int argc, char **argv) {
    App *app = app_create(argc, argv);
    if (!app) {
        return 1;
    }
#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop_arg(web_frame, app, 0, false);
    return 0;
#else
    while (app_frame(app)) {
    }
    app_destroy(app);
    return 0;
#endif
}
