#undef NDEBUG /* the checks must run in every build type (ADR 0006) */
#include <assert.h>

/* Proves ctest runs and that assert survives Release; replace once real tests exist. */
int main(void)
{
    assert(1 + 1 == 2);
    return 0;
}
