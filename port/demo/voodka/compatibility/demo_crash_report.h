// demo_crash_report.h - VOODKA crash-report policy entry point.
#ifndef VOODKA_DEMO_CRASH_REPORT_H
#define VOODKA_DEMO_CRASH_REPORT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Installs the product-specific report callback through Engine.Diagnostics.
int32_t vk_demo_install_crash_filter_v1(void);

#ifdef __cplusplus
}
#endif

#endif // VOODKA_DEMO_CRASH_REPORT_H
