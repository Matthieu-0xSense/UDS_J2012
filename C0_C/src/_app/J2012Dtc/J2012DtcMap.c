//**************************************************************************************************
//! @file       J2012DtcMap.c
//! @brief      Static SPN/FMI -> J2012 DTC mapping table.
//!
//! TODO: populate from OEM J2012 spec. The entries below are EXAMPLES only.
//! Use J2012_FMI_ANY (0xFF) in u8Fmi to match any FMI for a given SPN.
//**************************************************************************************************
#include "J2012DtcMap.h"

#define J2012_FMI_ANY   0xFFu

//! Mapping table. Terminated by an entry with u32Spn == 0.
static const TJ2012MapEntry gatJ2012Map[] =
{
    // { u32Spn,  u8Fmi,           u16Code,  u8System              }
    //
    // EXAMPLES — replace with OEM-supplied mapping:
    {   100,      J2012_FMI_ANY,   0x0521,   J2012_SYS_POWERTRAIN   }, // engine oil pressure -> P0521
    {   110,      J2012_FMI_ANY,   0x0118,   J2012_SYS_POWERTRAIN   }, // engine coolant temp -> P0118
    {   168,      J2012_FMI_ANY,   0x0562,   J2012_SYS_POWERTRAIN   }, // battery voltage -> P0562

    // Sentinel — must be last.
    {     0,      0,               0x0000,   0                      }
};

TBoolean boJ2012MapResolve( TUint32 u32Spn, TUint8 u8Fmi, TJ2012Dtc* ptDtc )
{
    if( ptDtc == NULL || u32Spn == 0u )
    {
        return FALSE;
    }

    for( TUint16 u16I = 0u; gatJ2012Map[u16I].u32Spn != 0u; u16I++ )
    {
        const TJ2012MapEntry* cptE = &gatJ2012Map[u16I];

        if( cptE->u32Spn == u32Spn &&
            (cptE->u8Fmi == J2012_FMI_ANY || cptE->u8Fmi == u8Fmi) )
        {
            ptDtc->u16Code  = cptE->u16Code;
            ptDtc->u8System = cptE->u8System;
            ptDtc->u8Status = 0u;
            return TRUE;
        }
    }
    return FALSE;
}
