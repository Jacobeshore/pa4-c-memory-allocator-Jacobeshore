#include <assert.h>
#include <stdint.h>
#include "vmlib.h"
#include "vm.h"

int main() {
    vminit(512);

    void *a = vmalloc(8);
    void *b = vmalloc(8);
    void *c = vmalloc(8);
    assert(a && b && c);

    vmfree(a);
    vmfree(c);
    vmfree(b);  // should merge all three

    void *x = vmalloc(64);
    assert(x != NULL);
    assert(((uint64_t)x % 16) == 0);

    vmdestroy();
    return 0;
}
