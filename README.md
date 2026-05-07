# UDS_J2012

Custom SAE J2012 DTC (P/C/B/U + 4 hex) module for a HYDAC MATCH / TTControl
TTC2390 application. Runs alongside the stock `PtcUds` library (which reports
DTCs in J1939 SPN/FMI format) and broadcasts J2012-formatted DTC frames on
CAN.

> **Scope of this repo.** Only the J2012 module source and documentation is
> tracked here. The MATCH SDK headers (`C0_C/include/`), the TTControl BSP
> (`C0_C/env/.../dist/`), generated MATCH config (`AUTO_CEN_TTC2390/`), the
> HYDAC project file (`.hdb`), bootloader hex, vendor binaries, etc. are
> proprietary to HYDAC Software GmbH and TTControl and **excluded from this
> repository** (see `.gitignore`). To build, drop the `J2012Dtc/` directory
> into a properly licensed MATCH/TTControl workspace and apply the integration
> snippet below.

## Layout (this repo)

```
README.md
.gitignore
C0_C/src/_app/J2012Dtc/
    J2012DtcTypes.h
    J2012DtcMap.h/.c        SPN+FMI -> J2012 code lookup table
    J2012Alarms.h/.c        poll core err stack, build active+history lists
    J2012Datalogger.h/.c    encode + broadcast J2012 frames on CAN
```

The J2012 module is **broadcast-only**: it polls the MATCH core error stack each cycle,
maps mapped SPN/FMI pairs to a J2012 14-bit code + system letter, and sends raw CAN
frames via `eCoreSndCanSndHwBuf(CBUS0_HWBUF_SND0, ...)` at id `0x18FF0021` (29-bit).
Strategy: edge-triggered on activation/clear + 1 Hz cyclic refresh.

The stock `PtcUds` library is **untouched** and continues handling UDS service `0x19
ReadDTCInformation` and `0x14 ClearDiagnosticInformation` from the MATCH error stack
in its own format.

## Configuration knobs

| File | Knob | Notes |
|---|---|---|
| `J2012Datalogger.c` | `J2012_DTC_CAN_ID` | 29-bit broadcast id; placeholder, set per OEM spec |
| `J2012Datalogger.c` | `J2012_DTC_HW_SND_BUF` | hwbuf used for send (`CBUS0_HWBUF_SND0`) |
| `J2012Datalogger.c` | `J2012_DTC_USE_29BIT` | TRUE = extended, FALSE = standard 11-bit |
| `J2012Datalogger.c` | `J2012_DTC_REFRESH_MS` | cyclic re-broadcast period (default 1000 ms) |
| `J2012DtcMap.c` | `gatJ2012Map[]` | SPN/FMI -> J2012 code; stubbed with three examples, populate from OEM spec |
| `J2012DtcTypes.h` | `J2012_DTC_LIST_MAX` | maximum tracked DTCs (default 32) |

## Frame layout (raw broadcast, 8 bytes)

| Byte | Field |
|---|---|
| 0 | `(system << 6) \| ((code >> 8) & 0x3F)` — system letter (`P`=00, `C`=01, `B`=10, `U`=11) + code high 6 bits |
| 1 | code low 8 bits |
| 2 | ISO 14229 DTC status byte |
| 3 | origin FMI (traceability) |
| 4..7 | last-occurrence engine seconds (uint32, little-endian) |

---

# Handling incoming UDS J2012 DTC requests

A tester polls J2012 DTCs over UDS using ISO 14229 service `0x19
ReadDTCInformation` and clears them with `0x14 ClearDiagnosticInformation`. The
`DTCFormatIdentifier` byte in the `0x19` response selects the DTC format the ECU
declares it is reporting:

| Identifier | Format |
|---|---|
| 0x00 | SAE_J2012 |
| 0x01 | ISO_14229-1 |
| 0x02 | SAE_J1939 |
| 0x03 | ISO_11992-4 |
| 0x04 | SAE_J2012_DTCFormat_04 |

J2012 itself is **format only** — no transport, no request semantics. Transport is
ISO 14229 (UDS) over ISO 15765-2 (CAN-TP).

## Status of the stock `PtcUds` library

`PtcUds` consumes the full UDS request stream. Services `0x19` and `0x14` are
handled fully internally against the MATCH core error stack. The library
**does not expose** a callback for either service — all known user hooks
(`ItfPtcUds.h`):

| Service | Hook | DTC-relevant |
|---|---|---|
| 0x27 SecurityAccess | `ePtcUdsSetSeedFunction` / `ePtcUdsSetKeyFunction` | no |
| (any) ConditionCheck | `ePtcUdsSetConditionFunction` | gates services incl. 0x19/0x14, can return NRC but cannot rewrite reply |
| 0x22 / 0x2E | `ePtcUdsSetReadDidFunction` / `WriteDidFunction` | no |
| 0x31 | `ePtcUdsSetRoutineControlFunc` | no |
| 0x2F | `ePtcUdsSetIOControlFunc` | no |
| 0x28 | `ePtcUdsSetCommCtrlFunction` | no |
| 0x19 / 0x04 (snapshot) | `ePtcUdsSetDtcSnapshotFunction` | provides snapshot record bytes per DTC; cannot rewrite the DTC list itself |
| 0x85 | `ePtcUdsSetCtrlDtcFunction` | enables/disables DTC updates |
| (session) | `ePtcUdsSetSessionSwitchFunc` | notification only |

There is no `0x19` main-handler hook, no `0x14` hook, no raw-PDU intercept, no
user-defined-service slot.

## Options to make the request side honour J2012

### Option 1 — Patch / upgrade the `PtcUds` library

Cleanest path. Add user-callback setters such as:

```c
typedef EUdsResponseCode (*TFpeUdsReadDtcFunction)( ... );
typedef EUdsResponseCode (*TFpeUdsClearDtcFunction)( ... );
extern ERetVal ePtcUdsSetReadDtcFunction(  TUint8 inst, TFpeUdsReadDtcFunction  pf );
extern ERetVal ePtcUdsSetClearDtcFunction( TUint8 inst, TFpeUdsClearDtcFunction pf );
```

The library would invoke them before the stock handler runs; the app builds the
J2012-formatted reply (`DTCFormatIdentifier = 0x00` or `0x04`) from the data already
maintained by `J2012Alarms`. Either the patch lands in MATCH itself, or HYDAC may
already have such a hook on a newer branch — worth asking.

**Pros:** keeps everything inside the existing UDS state machine (session, security,
TP, addressing). Minimum new code.
**Cons:** requires vendor cooperation or a private fork of the library.

### Option 2 — Bypass the library on a parallel CAN ID pair

Register a **separate** request/response pair (different from
`gPtc_tUdsPtcUdsCfg.u16UdsPhyStartAdr = 0x18DA…` and
`u16UdsFuncStartAdr = 0x18DB…`) on a different rcv hwbuf. The `PtcUds` library
never sees those frames. The application:

1. Listens on the dedicated rcv hwbuf (e.g. `CBUS0_HWBUF_RCV1`).
2. Parses the incoming UDS request itself (or via a thin custom stack).
3. Implements **ISO 15765-2** (multi-frame TP: First/Consecutive/Flow Control)
   because `0x19` replies routinely exceed 7 bytes.
4. Replies via `eCoreSndCanSndHwBuf` on a free send hwbuf.

**Pros:** zero library dependency; full control over format byte and subfunctions.
**Cons:** must implement ISO 15765-2 by hand; duplicates a lot of UDS plumbing.

### Option 3 — Block stock UDS DTC handling via the Condition callback

Register `ePtcUdsSetConditionFunction` and return a negative response
(`UDS_NRC_CONDITIONS_NOT_CORRECT = 0x22`) when the requested SID is `0x19` or
`0x14`. The stock library then sends `0x7F 19 22` / `0x7F 14 22`. Pair this with
**Option 2** on a different CAN ID pair — the stock UDS path is silently neutered
for DTC services while the bespoke J2012 channel handles them.

**Pros:** stops the library from emitting the wrong-format reply on the standard ID.
**Cons:** half-solution; still needs Option 2 underneath.

### Option 4 — Repack core error codes so the library emits J2012 bytes

`PtcUds` builds its `0x19` reply from `u32CoreErrCodePack(SPN, FMI, FMIext)` for
each entry in the MATCH error stack. By assigning the J2012 14-bit code and system
letter into `cptCfg->u32ErrNum / u8ErrMode / u8ErrModeExt` (in
`Cfg_PtcUds.c::TErrCfgFea`) such that the packed 32-bit code, when serialised
according to `eDtcFormat = DATA_INTEL`, produces the exact two-byte J2012 encoding
on the wire, the stock library would emit J2012-shaped bytes without modification.

**Pros:** no library changes; one config edit.
**Cons:**
- The library still picks its own `DTCFormatIdentifier` byte (likely `0x01` ISO
  14229-1 or `0x02` J1939, **unverified**); a strict tester will reject the reply.
- Conflates the application's internal SPN/FMI bookkeeping with on-the-wire J2012
  bytes — fragile and confusing for future maintenance.
- Snapshot/extended records (`0x19/0x04`, `0x19/0x06`) may still leak J1939 layout.

### Option 5 — Combined recommendation

Capture a CAN trace first: send `0x19 0x02 0xFF` from a tester and inspect byte 3
of the positive reply (the `DTCFormatIdentifier`):

- If the library already returns **0x00 SAE_J2012** → Option 4 (config-only) is
  viable.
- Otherwise → request **Option 1** from the vendor; fall back to **Option 2 + 3**
  if no patch is available within the project timeline.

## Integration into the MATCH application

Drop the `J2012Dtc/` directory under `C0_C/src/_app/` of your MATCH/TTC2390
workspace, then patch your application's `AppCode.c` (which is HYDAC-generated
and not redistributed here):

```c
// 1) Includes (top of AppCode.c, after the existing #include block)
#include "J2012Dtc/J2012Alarms.h"
#include "J2012Dtc/J2012Datalogger.h"

// 2) Module-scope state
static TJ2012Alarm gtJ2012Alarms;

// 3) Inside vAppRun(), after the existing AVOID_WARRNING() lines
(void)eJ2012AlarmsLogic(    &gtJ2012Alarms );
(void)eJ2012DataloggerLogic( &gtJ2012Alarms );
```

No makefile edit is required — the MATCH build system auto-globs `.c` files
under `C0_C/src/_app/` recursively (same pattern as `DeltaPOCV2`'s `Alarms/` +
`Datalogger/` subdirs).

## Build

Standard MATCH / HCP toolchain. Drop into a licensed workspace and build as
usual.

## Verification

1. Trigger a mapped SPN/FMI via `vBloErrSetInpBit` (or by forcing the underlying
   input).
2. Capture the bus on `CBUS0`. A frame at `J2012_DTC_CAN_ID` should appear with
   the expected J2012 `(system, code, status)` bytes.
3. Clear the error → exactly one cleared-status frame.
4. Trigger an unmapped error → no J2012 frame, but the J1939 UDS path (service
   `0x19`) still reports it.
5. Power cycle → active list is rebuilt from the (persistent) core error stack;
   in-RAM history is reset.
