/* SPDX-License-Identifier: MIT
 * GCC may lower an aggregate assignment to this ABI even with -fno-builtin.
 * The implementation is owned by Fuman and does not require a C runtime.
 */
#include <stddef.h>
#include "copy_forward.h"
void *memcpy(void *destination,const void *source,size_t bytes)
{fuman_copy_forward(destination,source,bytes);return destination;}
