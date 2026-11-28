#ifndef VOODKA_ENHANCED_FRAME_BUDGET_H
#define VOODKA_ENHANCED_FRAME_BUDGET_H

#include <cstddef>
#include <initializer_list>
#include <utility>

namespace voodka {
namespace enhanced {
namespace budget {

bool addStorageBytes(size_t& total, size_t count, size_t elementBytes);
bool sumStorageBytes(
    size_t& total,
    std::initializer_list<std::pair<size_t, size_t>> entries);

}  // namespace budget
}  // namespace enhanced
}  // namespace voodka

#endif
