/*
 * Minimal bare-metal OSA for the NXP USB host stack on the original Tracker (MK66).
 * Only the calls the KHCI host, hub and HID drivers use. Everything runs from the
 * main loop (USB_HostKhciTaskFunction) plus the USB0 interrupt, so the mutex is a
 * no-op and event waits never block: they return KOSA_StatusTimeout when the
 * flags are not set, like NXP's bare-metal OSA does with a 0 ms timeout.
 */
#ifndef TRACKER_FSL_OS_ABSTRACTION_H_
#define TRACKER_FSL_OS_ABSTRACTION_H_

#include "fsl_common.h"
#include <stdint.h>

#ifndef kStatusGroup_OSA
#define kStatusGroup_OSA 143
#endif

#ifndef USE_RTOS
#define USE_RTOS (0)
#endif

typedef void* osa_event_handle_t;
typedef void* osa_mutex_handle_t;
typedef uint32_t osa_event_flags_t;

typedef enum _osa_status
{
    KOSA_StatusSuccess = 0,
    KOSA_StatusError = 1,
    KOSA_StatusTimeout = 2,
    KOSA_StatusIdle = 3,
} osa_status_t;

#define osaWaitForever_c ((uint32_t)(-1))
#define OSA_EVENT_HANDLE_SIZE (8U)
#define OSA_MUTEX_HANDLE_SIZE (4U)

#define OSA_SR_ALLOC() uint32_t osaCurrentSr = 0U;
#define OSA_ENTER_CRITICAL() OSA_EnterCritical(&osaCurrentSr)
#define OSA_EXIT_CRITICAL() OSA_ExitCritical(osaCurrentSr)

#if defined(__cplusplus)
extern "C" {
#endif

void* OSA_MemoryAllocate(uint32_t memLength);
void OSA_MemoryFree(void* p);
void* OSA_MemoryAllocateAlign(uint32_t memLength, uint32_t alignbytes);
void OSA_MemoryFreeAlign(void* p);
void OSA_EnterCritical(uint32_t* sr);
void OSA_ExitCritical(uint32_t sr);

osa_status_t OSA_EventCreate(osa_event_handle_t eventHandle, uint8_t autoClear);
osa_status_t OSA_EventSet(osa_event_handle_t eventHandle, osa_event_flags_t flagsToSet);
osa_status_t OSA_EventClear(osa_event_handle_t eventHandle, osa_event_flags_t flagsToClear);
osa_status_t OSA_EventWait(osa_event_handle_t eventHandle,
                           osa_event_flags_t flagsToWait,
                           uint8_t waitAll,
                           uint32_t millisec,
                           osa_event_flags_t* pSetFlags);
osa_status_t OSA_EventDestroy(osa_event_handle_t eventHandle);

osa_status_t OSA_MutexCreate(osa_mutex_handle_t mutexHandle);
osa_status_t OSA_MutexLock(osa_mutex_handle_t mutexHandle, uint32_t millisec);
osa_status_t OSA_MutexUnlock(osa_mutex_handle_t mutexHandle);
osa_status_t OSA_MutexDestroy(osa_mutex_handle_t mutexHandle);

#if defined(__cplusplus)
}
#endif

#endif
