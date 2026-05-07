//**************************************************************************************************
//! @file       J2012Alarms.c
//! @brief      Pulls the MATCH core error fault list, maps each entry to a J2012 DTC,
//!             and maintains the active + sticky historical lists in RAM.
//**************************************************************************************************
#include <string.h>
#include <ItfGlobal.h>
#include <ItfCore.h>
#include <ItfBasEleErr.h>

#include "J2012Alarms.h"
#include "J2012DtcMap.h"

//! Access level used when querying the core error stack.
//! ACC_ECU_CUS gives the customer view — entries with boCustList == TRUE.
#define J2012_ERR_QUERY_ACC_LEVEL   ACC_ECU_CUS

//--------------------------------------------------------------------------------------------------
//! @brief  Find an entry in the sticky history list (atAll). Returns NULL if not present.
//--------------------------------------------------------------------------------------------------
static TJ2012AlarmEntry* ptFindInAll( TJ2012Alarm* ptAlarmList, TUint16 u16Code, TUint8 u8System )
{
    for( TUint8 u8I = 0u; u8I < ptAlarmList->u8NumAll; u8I++ )
    {
        TJ2012AlarmEntry* ptE = &ptAlarmList->atAll[u8I];
        if( ptE->tDtc.u16Code == u16Code && ptE->tDtc.u8System == u8System )
        {
            return ptE;
        }
    }
    return NULL;
}

//--------------------------------------------------------------------------------------------------
//! @brief  Build a single TJ2012AlarmEntry from a core error record.
//!         Returns FALSE if the (SPN, FMI) is not mapped to a J2012 code.
//--------------------------------------------------------------------------------------------------
static TBoolean boBuildEntry( const TCoreErrRec* cptRec, const TCoreErrRecExt* cptExt,
                              TJ2012AlarmEntry* ptOut )
{
    TUint32 u32Spn = 0u;
    TUint8  u8Fmi = 0u;
    TUint8  u8FmiExt = 0u;

    vCoreErrCodeUnPack( cptExt->u32ErrCode, &u32Spn, &u8Fmi, &u8FmiExt );

    TJ2012Dtc tDtc;
    if( !boJ2012MapResolve( u32Spn, u8Fmi, &tDtc ) )
    {
        return FALSE;
    }

    // Translate core error state -> ISO 14229 status byte (subset).
    TUint8 u8Status = 0u;
    switch( cptRec->eErrSta )
    {
        case ERR_STA_ACTIV:
        case ERR_STA_ACTIV_RC:
        case ERR_STA_ACTIV_EX:
            u8Status = J2012_STATUS_TEST_FAILED |
                       J2012_STATUS_TEST_FAILED_THIS_OP |
                       J2012_STATUS_CONFIRMED_DTC;
            break;
        case ERR_STA_INACT:
        case ERR_STA_INACT_SC:
        case ERR_STA_INACT_EX:
            u8Status = J2012_STATUS_CONFIRMED_DTC;   // historical, not currently failing
            break;
        default:
            u8Status = 0u;
            break;
    }
    tDtc.u8Status = u8Status;

    ptOut->tDtc                  = tDtc;
    ptOut->u32Spn                = u32Spn;
    ptOut->u8Fmi                 = u8Fmi;
    ptOut->boIsActive            = (u8Status & J2012_STATUS_TEST_FAILED) ? TRUE : FALSE;
    ptOut->u32FirstOccurrenceSec = cptExt->u32FirstEngineSec;
    ptOut->u32LastOccurrenceSec  = cptExt->u32EngineSec;
    return TRUE;
}

ERetVal eJ2012AlarmsLogic( TJ2012Alarm* ptAlarmList )
{
    if( ptAlarmList == NULL )
    {
        return R_NULL_POINTER;
    }

    static TCoreErrRec    s_atRec[LIST_ERR_ROW_MAX];
    static TCoreErrRecExt s_atExt[LIST_ERR_ROW_MAX];

    TUint8 u8Cnt = u8CoreErrFaultFilterStackCopy( J2012_ERR_QUERY_ACC_LEVEL,
                                                  ERR_FILTER_ALL,
                                                  s_atRec, s_atExt );

    ptAlarmList->u8NumActive = 0u;

    for( TUint8 u8I = 0u; u8I < u8Cnt; u8I++ )
    {
        TJ2012AlarmEntry tEntry;
        memset( &tEntry, 0, sizeof(tEntry) );

        if( !boBuildEntry( &s_atRec[u8I], &s_atExt[u8I], &tEntry ) )
        {
            continue;   // not mapped to J2012, skip
        }

        // 1. Sticky history list: insert or update.
        TJ2012AlarmEntry* ptHist = ptFindInAll( ptAlarmList,
                                                tEntry.tDtc.u16Code,
                                                tEntry.tDtc.u8System );
        if( ptHist == NULL )
        {
            if( ptAlarmList->u8NumAll < J2012_DTC_LIST_MAX )
            {
                ptAlarmList->atAll[ptAlarmList->u8NumAll] = tEntry;
                ptAlarmList->u8NumAll++;
            }
        }
        else
        {
            ptHist->tDtc.u8Status       = tEntry.tDtc.u8Status;
            ptHist->boIsActive          = tEntry.boIsActive;
            ptHist->u32LastOccurrenceSec = tEntry.u32LastOccurrenceSec;
            // Keep the original u32FirstOccurrenceSec.
        }

        // 2. Active list: only currently-failing DTCs.
        if( tEntry.boIsActive && ptAlarmList->u8NumActive < J2012_DTC_LIST_MAX )
        {
            ptAlarmList->atActive[ptAlarmList->u8NumActive] = tEntry;
            ptAlarmList->u8NumActive++;
        }
    }

    return R_OKAY;
}

TVoid vJ2012AlarmsClear( TJ2012Alarm* ptAlarmList )
{
    if( ptAlarmList == NULL )
    {
        return;
    }
    memset( ptAlarmList, 0, sizeof(*ptAlarmList) );
}
