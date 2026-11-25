// demo_logging_reference.h - reference Demo log initialization policy.
#ifndef VOODKA_DEMO_LOGGING_REFERENCE_H
#define VOODKA_DEMO_LOGGING_REFERENCE_H

#include <cstdint>

namespace vk::demo {

inline constexpr uint16_t kLogBasename[] = {
    'v', 'o', 'o', 'd', 'k', 'a', '.', 'l', 'o', 'g', 0
};

void logInit(const uint16_t* basename = kLogBasename);

} // namespace vk::demo

#endif // VOODKA_DEMO_LOGGING_REFERENCE_H
