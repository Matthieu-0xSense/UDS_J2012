//**************************************************************************************************
//! @file       J2012Datalogger.c
//! @brief      Encodes J2012 DTCs into raw CAN frames and emits them via eCoreSndCanSndHwBuf().
//!
//! Strategy: event-driven (delta vs prior cycle) + 1 Hz cyclic refresh of the full active list.
//! Frame layout (8 bytes):
//!   byte 0: (system << 6) | ((code >> 8) & 0x3F)
//!   byte 1:  code & 0xFF
//!   byte 2:  ISO 14229 status byte
//!   byte 3:  origin FMI (traceability)
//!   byte 4-7: u32 last-occurrence engine seconds (little-endian, matches eDtcFormat=DATA_INTEL)
//**************************************************************************************************
#include <string.h>
#include <ItfGlobal.h>
#include <ItfCore.h>
#include <ItfCoreCan.h>
#include <ItfCoreEcu.h>     // resolves the ECU-specific board header (CBUSx_HWBUF_*)

#include "J2012Datalogger.h"

//--------------------------------------------------------------------------------------------------
//! @brief Compile-time configuration. Adjust to match the OEM CAN spec before bench test.
//--------------------------------------------------------------------------------------------------
//! 29-bit J1939-style proprietary B PGN = 0xFF00 | reserved low byte; src addr = 0x21 (matches UDS).
#define J2012_DTC_CAN_ID        0x18FF0021u
#define J2012_DTC_USE_29BIT     TRUE
#define J2012_DTC_HW_SND_BUF    CBUS0_HWBUF_SND0
#define J2012_DTC_DLC           8u
#define J2012_DTC_REFRESH_MS    1000u    // cyclic re-broadcast period

//--------------------------------------------------------------------------------------------------
//! @brief Encode one alarm entry into a TSndMsg ready for eCoreSndCanSndHwBuf().
//--------------------------------------------------------------------------------------------------
static TVoid vEncodeFrame( const TJ2012AlarmEntry* cptEntry, TSndMsg* ptMsg )
{
    memset( ptMsg, 0, sizeof(*ptMsg) );

    ptMsg->u32Id = J2012_DTC_CAN_ID;
    ptMsg->u8Xtd = J2012_DTC_USE_29BIT;
    ptMsg->u8Dlc = J2012_DTC_DLC;

    const TUint16 u16Code   = cptEntry->tDtc.u16Code;
    const TUint8  u8System  = cptEntry->tDtc.u8System & 0x03u;

    ptMsg->au8Data[0] = (TUint8)((u8System << 6) | (TUint8)((u16Code >> 8) & 0x3Fu));
    ptMsg->au8Data[1] = (TUint8)(u16Code & 0xFFu);
    ptMsg->au8Data[2] = cptEntry->tDtc.u8Status;
    ptMsg->au8Data[3] = cptEntry->u8Fmi;

    const TUint32 u32T = cptEntry->u32LastOccurrenceSec;
    ptMsg->au8Data[4] = (TUint8)( u32T        & 0xFFu);
    ptMsg->au8Data[5] = (TUint8)((u32T >> 8)  & 0xFFu);
    ptMsg->au8Data[6] = (TUint8)((u32T >> 16) & 0xFFu);
    ptMsg->au8Data[7] = (TUint8)((u32T >> 24) & 0xFFu);
}

//--------------------------------------------------------------------------------------------------
//! @brief Send one frame for the given entry.
//--------------------------------------------------------------------------------------------------
static TVoid vSendOne( const TJ2012AlarmEntry* cptEntry )
{
    TSndMsg tMsg;
    vEncodeFrame( cptEntry, &tMsg );
    (void)eCoreSndCanSndHwBuf( J2012_DTC_HW_SND_BUF, &tMsg );
}

//--------------------------------------------------------------------------------------------------
//! @brief Look for an entry with the same J2012 code+system in the given list.
//--------------------------------------------------------------------------------------------------
static const TJ2012AlarmEntry* cptFindIn( const TJ2012AlarmEntry* catList, TUint8 u8N,
                                          TUint16 u16Code, TUint8 u8System )
{
    for( TUint8 u8I = 0u; u8I < u8N; u8I++ )
    {
        if( catList[u8I].tDtc.u16Code == u16Code && catList[u8I].tDtc.u8System == u8System )
        {
            return &catList[u8I];
        }
    }
    return NULL;
}

ERetVal eJ2012DataloggerLogic( const TJ2012Alarm* cptAlarmList )
{
    if( cptAlarmList == NULL )
    {
        return R_NULL_POINTER;
    }

    // Snapshot of the previous cycle's active list, used for delta detection.
    static TJ2012AlarmEntry s_atPrevActive[J2012_DTC_LIST_MAX];
    static TUint8           s_u8PrevNum = 0u;
    static TUint32          s_u32LastRefreshMs = 0u;

    // 1) Event detection: new activations.
    for( TUint8 u8I = 0u; u8I < cptAlarmList->u8NumActive; u8I++ )
    {
        const TJ2012AlarmEntry* cptCur = &cptAlarmList->atActive[u8I];

        if( cptFindIn( s_atPrevActive, s_u8PrevNum,
                       cptCur->tDtc.u16Code, cptCur->tDtc.u8System ) == NULL )
        {
            vSendOne( cptCur );
        }
    }

    // 2) Event detection: clears (in prev, gone now). Send a frame with status cleared.
    for( TUint8 u8I = 0u; u8I < s_u8PrevNum; u8I++ )
    {
        const TJ2012AlarmEntry* cptOld = &s_atPrevActive[u8I];

        if( cptFindIn( cptAlarmList->atActive, cptAlarmList->u8NumActive,
                       cptOld->tDtc.u16Code, cptOld->tDtc.u8System ) == NULL )
        {
            TJ2012AlarmEntry tCleared = *cptOld;
            tCleared.tDtc.u8Status = J2012_STATUS_CONFIRMED_DTC; // testFailed bit cleared
            tCleared.boIsActive    = FALSE;
            vSendOne( &tCleared );
        }
    }

    // 3) Cyclic refresh: re-broadcast the full active list once per refresh period.
    const TUint32 u32NowMs = u32CoreGetTime();
    if( (u32NowMs - s_u32LastRefreshMs) >= J2012_DTC_REFRESH_MS )
    {
        s_u32LastRefreshMs = u32NowMs;
        for( TUint8 u8I = 0u; u8I < cptAlarmList->u8NumActive; u8I++ )
        {
            vSendOne( &cptAlarmList->atActive[u8I] );
        }
    }

    // 4) Save snapshot for next-cycle delta detection.
    s_u8PrevNum = cptAlarmList->u8NumActive;
    if( s_u8PrevNum > J2012_DTC_LIST_MAX )
    {
        s_u8PrevNum = J2012_DTC_LIST_MAX;
    }
    memcpy( s_atPrevActive, cptAlarmList->atActive,
            (size_t)s_u8PrevNum * sizeof(TJ2012AlarmEntry) );

    return R_OKAY;
}
