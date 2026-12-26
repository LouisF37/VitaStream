#include "psp2common/types.h"
#include "stdbool.h"

bool vita_motion_init();
/* After a game of the PS5, whose engine stops the sensors when it is over. */
void vita_motion_resume(void);

void *vitainput_motion_gyro_thread(void *argp);
void *vitainput_motion_accel_thread(void *argp);

void motion_process_gyro();
void motion_process_accel();