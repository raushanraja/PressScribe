#pragma once

void sleep_mode_init(void);
void sleep_mode_activity(void);

/* Deep sleep after 5 minutes without activity. No wakeup source is armed —
 * wake the device with RESET or a power-cycle (full reboot). */
void sleep_mode_check(void);
