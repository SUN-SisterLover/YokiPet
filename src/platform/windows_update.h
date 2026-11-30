#ifndef YOKIPET_WINDOWS_UPDATE_H
#define YOKIPET_WINDOWS_UPDATE_H

#include <stdbool.h>

bool yokipet_update_check(const char *data_root, bool chinese);
bool yokipet_update_requested_exit(void);
void yokipet_update_close(void);

#endif
