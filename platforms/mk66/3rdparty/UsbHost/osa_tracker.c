/* Bare-metal OSA for the NXP USB host stack, see fsl_os_abstraction.h. */
#include "fsl_os_abstraction.h"
#include <stdlib.h>
#include <string.h>

typedef struct
{
    volatile uint32_t flags;
    uint8_t autoClear;
} tracker_event_t;

void* OSA_MemoryAllocate(uint32_t memLength)
{
    void* p = malloc(memLength);
    if (p != NULL)
    {
        memset(p, 0, memLength);
    }
    return p;
}

void OSA_MemoryFree(void* p)
{
    free(p);
}

/* Over-allocate, align, keep the raw pointer just below the aligned block. */
void* OSA_MemoryAllocateAlign(uint32_t memLength, uint32_t alignbytes)
{
    if (alignbytes < sizeof(void*))
    {
        alignbytes = sizeof(void*);
    }
    uint8_t* raw = (uint8_t*)OSA_MemoryAllocate(memLength + alignbytes + sizeof(void*));
    if (raw == NULL)
    {
        return NULL;
    }
    uintptr_t a = ((uintptr_t)raw + sizeof(void*) + alignbytes - 1U) & ~((uintptr_t)alignbytes - 1U);
    ((void**)a)[-1] = raw;
    return (void*)a;
}

void OSA_MemoryFreeAlign(void* p)
{
    if (p != NULL)
    {
        free(((void**)p)[-1]);
    }
}

void OSA_EnterCritical(uint32_t* sr)
{
    uint32_t primask;
    __asm volatile("mrs %0, primask" : "=r"(primask));
    __asm volatile("cpsid i" ::: "memory");
    *sr = primask;
}

void OSA_ExitCritical(uint32_t sr)
{
    __asm volatile("msr primask, %0" ::"r"(sr) : "memory");
}

osa_status_t OSA_EventCreate(osa_event_handle_t eventHandle, uint8_t autoClear)
{
    tracker_event_t* e = (tracker_event_t*)eventHandle;
    e->flags = 0U;
    e->autoClear = autoClear;
    return KOSA_StatusSuccess;
}

osa_status_t OSA_EventSet(osa_event_handle_t eventHandle, osa_event_flags_t flagsToSet)
{
    uint32_t sr;
    tracker_event_t* e = (tracker_event_t*)eventHandle;
    if (e == NULL)
    {
        return KOSA_StatusError;
    }
    OSA_EnterCritical(&sr);
    e->flags |= flagsToSet;
    OSA_ExitCritical(sr);
    return KOSA_StatusSuccess;
}

osa_status_t OSA_EventClear(osa_event_handle_t eventHandle, osa_event_flags_t flagsToClear)
{
    uint32_t sr;
    tracker_event_t* e = (tracker_event_t*)eventHandle;
    if (e == NULL)
    {
        return KOSA_StatusError;
    }
    OSA_EnterCritical(&sr);
    e->flags &= ~flagsToClear;
    OSA_ExitCritical(sr);
    return KOSA_StatusSuccess;
}

osa_status_t OSA_EventWait(osa_event_handle_t eventHandle,
                           osa_event_flags_t flagsToWait,
                           uint8_t waitAll,
                           uint32_t millisec,
                           osa_event_flags_t* pSetFlags)
{
    (void)millisec; /* never blocks: the caller polls again on its next task call */
    uint32_t sr;
    osa_status_t ret = KOSA_StatusTimeout;
    tracker_event_t* e = (tracker_event_t*)eventHandle;
    if (e == NULL || pSetFlags == NULL)
    {
        return KOSA_StatusError;
    }
    OSA_EnterCritical(&sr);
    *pSetFlags = e->flags & flagsToWait;
    if (((waitAll == 0U) && (*pSetFlags != 0U)) || (*pSetFlags == flagsToWait))
    {
        if (e->autoClear == 1U)
        {
            e->flags &= ~flagsToWait;
        }
        ret = KOSA_StatusSuccess;
    }
    OSA_ExitCritical(sr);
    return ret;
}

osa_status_t OSA_EventDestroy(osa_event_handle_t eventHandle)
{
    (void)eventHandle;
    return KOSA_StatusSuccess;
}

osa_status_t OSA_MutexCreate(osa_mutex_handle_t mutexHandle)
{
    (void)mutexHandle;
    return KOSA_StatusSuccess;
}

osa_status_t OSA_MutexLock(osa_mutex_handle_t mutexHandle, uint32_t millisec)
{
    (void)mutexHandle;
    (void)millisec;
    return KOSA_StatusSuccess;
}

osa_status_t OSA_MutexUnlock(osa_mutex_handle_t mutexHandle)
{
    (void)mutexHandle;
    return KOSA_StatusSuccess;
}

osa_status_t OSA_MutexDestroy(osa_mutex_handle_t mutexHandle)
{
    (void)mutexHandle;
    return KOSA_StatusSuccess;
}
