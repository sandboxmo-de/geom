/* The version macros agree with each other and with the compiled library. */
#include "check.h"

/* The version number has to work in the preprocessor too. */
#if GEOM_VERSION_NUMBER < 0x000201
#error "GEOM_VERSION_NUMBER is wrong in #if"
#endif

#include <stdio.h>

int main(void) {
  char s[32];
  snprintf(s, sizeof s, "%d.%d.%d", GEOM_VERSION_MAJOR, GEOM_VERSION_MINOR, GEOM_VERSION_PATCH);
  CHECK(strcmp(s, GEOM_VERSION) == 0);
  CHECK(GEOM_VERSION_NUMBER ==
        ((uint32_t)GEOM_VERSION_MAJOR << 16 | (uint32_t)GEOM_VERSION_MINOR << 8 | (uint32_t)GEOM_VERSION_PATCH));
  CHECK(geom_version() == GEOM_VERSION_NUMBER);
  return check_done("test_version");
}
