// Compile the public ABI header as C as well as C++. Layout checks live in the
// header; this executable exists to keep C compatibility in the build graph.

#include "voodka_abi.h"
#include "demo_timeline_abi.h"

int main(void) {
    return sizeof(VoodkaAppStartupConfig) == 64u &&
                   sizeof(ProcessorekNevosolekDrawArgs) == 64u
               ? 0
               : 1;
}
