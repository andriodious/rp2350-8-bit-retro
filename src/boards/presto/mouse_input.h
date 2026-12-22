#pragma once
#include <stdbool.h>
// Called by the machine at its existing input cadence, never from a BT callback.
typedef struct {short x,y;unsigned char buttons;} MouseSample;
bool mouse_take(MouseSample *out,bool accept);

#if PRESTO_MOUSE_ROUTER
bool mouse_read(MouseSample *out,bool accept);
bool mouse_active(void);
bool mouse_browser(const char *args);
void machine_mouse(MouseSample sample,bool active);
#endif
