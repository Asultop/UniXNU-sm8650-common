/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/* Ported from UniXNU-sm8550-common Sm8550Gcc.c. The kernel-side locking and
 * GCC vote helpers are shared by Bluetooth and the apps-SMMU users; the
 * SM8650 register addresses live in the callers and the two headers. */
#include "Sm8650GeniUart.h"
#include "Sm8650QupDma.h"
#include <IOKit/IOLocks.h>
#if defined(__aarch64__)
#define SM8650_DSB_SY() __asm__ volatile("dsb sy" ::: "memory")
#else
#define SM8650_DSB_SY() __atomic_thread_fence(__ATOMIC_SEQ_CST)
#endif
static IOLock *gcc_lock;
static IOLock *smmu_lock;
static uint32_t uart14_initial_bus;
static bool uart14_claimed;
static IOLock *get_gcc_lock(void) {
    IOLock *lock=__atomic_load_n(&gcc_lock,__ATOMIC_ACQUIRE);
    if(!lock) {
        IOLock *candidate=IOLockAlloc();if(!candidate)return NULL;
        if(__atomic_compare_exchange_n(&gcc_lock,&lock,candidate,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))lock=candidate;
        else IOLockFree(candidate);
    }
    return lock;
}
bool sm8650_apps_smmu_lock(void) {
    IOLock *lock=__atomic_load_n(&smmu_lock,__ATOMIC_ACQUIRE);
    if(!lock) {
        IOLock *candidate=IOLockAlloc();if(!candidate)return false;
        if(__atomic_compare_exchange_n(&smmu_lock,&lock,candidate,false,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))lock=candidate;
        else IOLockFree(candidate);
    }
    IOLockLock(lock);return true;
}
void sm8650_apps_smmu_unlock(void) {IOLockUnlock(smmu_lock);}
bool sm8650_gcc_update32(volatile uint32_t *reg,uint32_t clear,uint32_t set) {
    if(!reg)return false;
    IOLock *lock=get_gcc_lock();if(!lock)return false;
    IOLockLock(lock);*reg=(*reg&~clear)|set;
    SM8650_DSB_SY();
    bool ok=(*reg&set)==set && (*reg&(clear&~set))==0;
    IOLockUnlock(lock);return ok;
}
bool sm8650_geni_uart14_vote(volatile uint32_t *reg,bool enabled) {
    if(!reg)return false;
    IOLock *lock=get_gcc_lock();if(!lock)return false;
    IOLockLock(lock);uint32_t value=*reg;
    if(!enabled && !uart14_claimed){IOLockUnlock(lock);return true;}
    if(enabled) {
        if(!uart14_claimed){uart14_initial_bus=value&0xfu;uart14_claimed=true;}
        value|=0x40fu;
    } else {
        value&=~0x400u;
        if(!(value&0x203f0u))value&=~(0xfu&~uart14_initial_bus);
    }
    *reg=value;SM8650_DSB_SY();
    bool ok=(*reg&0x40fu)==(value&0x40fu);IOLockUnlock(lock);return ok;
}
