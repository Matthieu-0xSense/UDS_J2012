//**************************************************************************************************
//! @file       J2012DtcTypes.h
//! @brief      Types for the SAE J2012 DTC handling layer.
//!
//! The PtcUds library reports DTCs in J1939-style packed format (SPN/FMI/FMIext).
//! This module runs alongside the UDS lib and broadcasts J2012-formatted DTCs
//! (ASCII letter P/C/B/U + 4 hex digits, encoded as 2 bytes on the wire) on CAN.
//**************************************************************************************************
#ifndef J2012DTCTYPES_H
#define J2012DTCTYPES_H

#include <ItfGlobal.h>

//! Maximum number of distinct J2012 DTCs that can be tracked simultaneously.
#define J2012_DTC_LIST_MAX      32

//! J2012 system letter (high 2 bits of the 16-bit on-wire code).
#define J2012_SYS_POWERTRAIN    0u   // 'P' - 0b00
#define J2012_SYS_CHASSIS       1u   // 'C' - 0b01
#define J2012_SYS_BODY          2u   // 'B' - 0b10
#define J2012_SYS_NETWORK       3u   // 'U' - 0b11

//! ISO 14229 status byte bit masks (subset).
#define J2012_STATUS_TEST_FAILED            0x01u
#define J2012_STATUS_CONFIRMED_DTC          0x08u
#define J2012_STATUS_PENDING_DTC            0x04u
#define J2012_STATUS_TEST_FAILED_THIS_OP    0x20u

//! J2012 DTC code.
//! @details   Wire encoding: byte0 = (u8System << 6) | ((u16Code >> 8) & 0x3F), byte1 = u16Code & 0xFF.
typedef struct
{
    TUint16 u16Code;        //!< 14-bit J2012 numeric code (0x0000..0x3FFF). E.g. 0x0420 = "P0420".
    TUint8  u8System;       //!< J2012_SYS_POWERTRAIN / CHASSIS / BODY / NETWORK
    TUint8  u8Status;       //!< ISO 14229 DTC status byte (bit mask)
} TJ2012Dtc;

//! Single mapping entry from internal SPN/FMI to a J2012 code.
typedef struct
{
    TUint32 u32Spn;         //!< Internal SPN (J1939). 0 = end-of-table sentinel.
    TUint8  u8Fmi;          //!< Internal FMI. 0xFF = wildcard, match any FMI for this SPN.
    TUint16 u16Code;        //!< Resulting J2012 14-bit numeric code.
    TUint8  u8System;       //!< Resulting J2012 system letter (J2012_SYS_*).
} TJ2012MapEntry;

//! Live entry in the alarm list.
typedef struct
{
    TJ2012Dtc tDtc;                 //!< J2012 code + system + status
    TUint32   u32Spn;               //!< Origin internal SPN (for traceability / clear)
    TUint8    u8Fmi;                //!< Origin internal FMI
    TBoolean  boIsActive;           //!< Currently triggered
    TUint32   u32FirstOccurrenceSec;//!< Engine seconds of first activation
    TUint32   u32LastOccurrenceSec; //!< Engine seconds of most recent activation
} TJ2012AlarmEntry;

//! Top-level alarm container — one instance owned by the application.
typedef struct
{
    TJ2012AlarmEntry atActive[J2012_DTC_LIST_MAX];  //!< Currently active DTCs (rebuilt each cycle)
    TJ2012AlarmEntry atAll[J2012_DTC_LIST_MAX];     //!< Historical sticky list (RAM, lost on reset)
    TUint8           u8NumActive;
    TUint8           u8NumAll;
} TJ2012Alarm;

#endif // J2012DTCTYPES_H
