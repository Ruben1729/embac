/* Test-only CMSIS core shim. Device peripheral layouts remain the vendor's.
 * ARM builds use the real CMSIS core_cm4.h and never include this directory. */
#ifndef STMINI_TEST_CORE_CM4_H
#define STMINI_TEST_CORE_CM4_H
#include <stdint.h>
#define __I volatile const
#define __O volatile
#define __IO volatile
#define __IM volatile const
#define __OM volatile
#define __IOM volatile
#endif
