// SPDX-License-Identifier: BSD-2-Clause-Patent
#pragma once
#include <stddef.h>
typedef struct IOLock IOLock;
IOLock *IOLockAlloc(void);
void IOLockFree(IOLock *);
void IOLockLock(IOLock *);
void IOLockUnlock(IOLock *);
