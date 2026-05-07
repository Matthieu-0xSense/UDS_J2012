//**************************************************************************************************
//! @file       J2012Datalogger.h
//! @brief      Encode and broadcast J2012 DTC frames on CAN.
//**************************************************************************************************
#ifndef J2012DATALOGGER_H
#define J2012DATALOGGER_H

#include <ItfGlobal.h>
#include "J2012DtcTypes.h"

//--------------------------------------------------------------------------------------------------
//! @brief      Cyclic logic — call once per app cycle, AFTER eJ2012AlarmsLogic().
//!             Detects activations / clears against the previous cycle's snapshot and emits one
//!             event frame per change. Also re-broadcasts the full active list once per second.
//! @param[in]  cptAlarmList   - Alarm container produced by eJ2012AlarmsLogic()
//! @retval     R_OKAY         - logic ran (individual frame send errors are not propagated)
//! @retval     R_NULL_POINTER - cptAlarmList is NULL
//--------------------------------------------------------------------------------------------------
extern ERetVal eJ2012DataloggerLogic( const TJ2012Alarm* cptAlarmList );

#endif // J2012DATALOGGER_H
