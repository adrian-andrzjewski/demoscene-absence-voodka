// demo_automation.h - Demo-owned timed keyboard/close policy adapter.
#ifndef VOODKA_DEMO_AUTOMATION_H
#define VOODKA_DEMO_AUTOMATION_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int32_t demo_automation_start(void* window,
                             int32_t pause_after_ms,
                             int32_t close_after_ms);
uint32_t demo_automation_stop(void);

#ifdef __cplusplus
}
#endif

#endif // VOODKA_DEMO_AUTOMATION_H
