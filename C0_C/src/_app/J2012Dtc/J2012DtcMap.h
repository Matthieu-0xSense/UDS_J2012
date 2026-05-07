//**************************************************************************************************
//! @file       J2012DtcMap.h
//! @brief      SPN/FMI -> J2012 DTC mapping lookup.
//**************************************************************************************************
#ifndef J2012DTCMAP_H
#define J2012DTCMAP_H

#include <ItfGlobal.h>
#include "J2012DtcTypes.h"

//--------------------------------------------------------------------------------------------------
//! @brief      Resolve an internal (SPN, FMI) pair to a J2012 DTC.
//! @param[in]  u32Spn  - Internal SPN (J1939)
//! @param[in]  u8Fmi   - Internal FMI
//! @param[out] ptDtc   - Filled on hit (u8Status set to 0; caller fills based on err state)
//! @retval     TRUE    - mapping found, ptDtc populated
//! @retval     FALSE   - no mapping; this error stays J1939-only and is not broadcast as J2012
//--------------------------------------------------------------------------------------------------
extern TBoolean boJ2012MapResolve( TUint32 u32Spn, TUint8 u8Fmi, TJ2012Dtc* ptDtc );

#endif // J2012DTCMAP_H
