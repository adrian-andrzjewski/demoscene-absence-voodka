#include "enhanced_frame_budget.h"

#include <limits>

namespace voodka {
namespace enhanced {
namespace budget {

bool addStorageBytes(size_t& total, size_t count, size_t elementBytes) {
    if (elementBytes != 0 &&
        count > (std::numeric_limits<size_t>::max() - total) / elementBytes)
        return false;
    total += count * elementBytes;
    return true;
}

bool sumStorageBytes(
    size_t& total,
    std::initializer_list<std::pair<size_t, size_t>> entries) {
    for (const auto& entry : entries)
        if (!addStorageBytes(total, entry.first, entry.second)) return false;
    return true;
}

}  // namespace budget
}  // namespace enhanced
}  // namespace voodka
