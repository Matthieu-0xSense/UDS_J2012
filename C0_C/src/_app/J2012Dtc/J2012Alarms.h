//**************************************************************************************************
//! @file       J2012Alarms.h
//! @brief      Read the MATCH core error stack and build the J2012 active/historical lists.
//**************************************************************************************************
#ifndef J2012ALARMS_H
#define J2012ALARMS_H

#include <ItfGlobal.h>
#include "J2012DtcTypes.h"

//--------------------------------------------------------------------------------------------------
//! @brief      Cyclic logic — call once per app cycle, before the Datalogger logic.
//!             Rebuilds atActive[] from the core error stack and updates the sticky atAll[] list.
//! @param[in,out] ptAlarmList - Alarm container (must be zero-initialised on first call)
//! @retval     R_OKAY         - ok
//! @retval     R_NULL_POINTER - ptAlarmList is NULL
//--------------------------------------------------------------------------------------------------
extern ERetVal eJ2012AlarmsLogic( TJ2012Alarm* ptAlarmList );

//--------------------------------------------------------------------------------------------------
//! @brief      Drop the local sticky history list. Mirrors a UDS service 0x14 effect on our side.
//!             Does NOT clear the underlying core error stack — that's the UDS lib's job.
//--------------------------------------------------------------------------------------------------
extern TVoid vJ2012AlarmsClear( TJ2012Alarm* ptAlarmList );

#endif // J2012ALARMS_H
