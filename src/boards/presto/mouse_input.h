#pragma once
#include <stdbool.h>
// Called by the machine at its existing input cadence, never from a BT callback.
typedef struct {short x,y;unsigned char buttons;} MouseSample;
bool mouse_take(MouseSample *out,bool accept);
