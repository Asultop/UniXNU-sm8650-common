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
static volatile uint32_t *uart14_owner;
static bool uart14_uncertain;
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
    IOLockLock(lock);
    bool ok=false;
    if(uart14_uncertain || (uart14_owner && uart14_owner!=reg)) goto out;
    if(!enabled && !uart14_owner){ok=true;goto out;}

    uint32_t value=*reg;
    if(uart14_owner) {
        // A second get is idempotent. Do not reclaim a lost engine or
        // clear a different client's vote after uncertain readback.
        if(value==UINT32_MAX || (value&0x40fu)!=0x40fu){uart14_uncertain=true;goto out;}
        if(enabled){ok=true;goto out;}
        value&=~0x400u;
        // Keep the wrapper clocks for other QUP2 engines and IBI users.
        if(!(value&(0x203f0u|(15u<<25)))) value&=~(0xfu&~uart14_initial_bus);
    } else {
        // Recheck SE6 under the same lock as the store, including after
        // the caller waited for a WCN power reservation.
        if(value&0x400u) goto out;
        uart14_initial_bus=value&0xfu;
        uart14_owner=reg;
        value|=0x40fu;
    }
    *reg=value;
    SM8650_DSB_SY();
    const uint32_t after=*reg;
    ok=after!=UINT32_MAX && (after&0x40fu)==(value&0x40fu);
    if(!ok) uart14_uncertain=true;
    else if(!enabled) uart14_owner=NULL;
out:
    IOLockUnlock(lock);
    return ok;
}
