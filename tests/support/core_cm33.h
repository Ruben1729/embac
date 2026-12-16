/* Test-only CMSIS core shim. Device peripheral layouts remain the vendor's.
 * ARM builds use the real CMSIS core_cm33.h and never include this directory. */
#ifndef EMBAC_TEST_CORE_CM33_H
#define EMBAC_TEST_CORE_CM33_H
#include <stdint.h>
#define __I volatile const
#define __O volatile
#define __IO volatile
#define __IM volatile const
#define __OM volatile
#define __IOM volatile
#endif
