#ifndef EPI_APP_H
#define EPI_APP_H

#include <stdbool.h>

typedef struct App App;

App *app_create(int argc, char **argv);
bool app_frame(App *app);
void app_destroy(App *app);

#endif
