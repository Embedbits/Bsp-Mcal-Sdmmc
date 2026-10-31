/**
 * \author Mr.Nobody
 * \file Sdmmc_Port.h
 * \ingroup Sdmmc
 * \brief Sdmmc module public interface header file
 *
 * This file contains the public interface of the module, identical for all
 * supported families. Include this file to use the module from an application
 * or from another module. Every function is documented at its definition in
 * Sdmmc.c (on STM32H503, which has no SDMMC peripheral, every function returns an error).
 *
 */

#ifndef SDMMC_SDMMC_PORT_H
#define SDMMC_SDMMC_PORT_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================= INCLUDES =================================== */
#include "Sdmmc_Types.h"                    /* Module types definition        */
/* ============================= TYPEDEFS =================================== */
/* ========================= SYMBOLIC CONSTANTS ============================= */
/* ========================= EXPORTED MACROS ================================ */
/* ========================= EXPORTED VARIABLES ============================= */
/* ======================== EXPORTED FUNCTIONS ============================== */

/* --------------------------- Module management ----------------------------- */

sdmmc_ModuleVersion_t   Sdmmc_Get_ModuleVersion    ( void );

sdmmc_RequestState_t    Sdmmc_Init                 ( const sdmmc_Config_t * const sdmmcConfig );
sdmmc_RequestState_t    Sdmmc_Deinit                ( sdmmc_PeriphId_t periphId );
void                    Sdmmc_Task                  ( void );

sdmmc_RequestState_t    Sdmmc_Get_DefaultConfig    ( sdmmc_Config_t * const sdmmcConfig );

/* ------------------------------- Host layer --------------------------------- */

sdmmc_RequestState_t    Sdmmc_Set_PowerActive       ( sdmmc_PeriphId_t periphId );
sdmmc_RequestState_t    Sdmmc_Set_PowerInactive     ( sdmmc_PeriphId_t periphId );

sdmmc_RequestState_t    Sdmmc_Set_BusWidth          ( sdmmc_PeriphId_t periphId, sdmmc_BusWidth_t busWidth );
sdmmc_RequestState_t    Sdmmc_Get_BusWidth          ( sdmmc_PeriphId_t periphId, sdmmc_BusWidth_t * const busWidth );

sdmmc_RequestState_t    Sdmmc_Set_ClkFreq           ( sdmmc_PeriphId_t periphId, sdmmc_Frequency_Hz_t clkFreq );
sdmmc_RequestState_t    Sdmmc_Get_ClkFreq           ( sdmmc_PeriphId_t periphId, sdmmc_Frequency_Hz_t * const clkFreq );

sdmmc_RequestState_t    Sdmmc_Set_SpeedMode         ( sdmmc_PeriphId_t periphId, sdmmc_SpeedMode_t speedMode );
sdmmc_RequestState_t    Sdmmc_Get_SpeedMode         ( sdmmc_PeriphId_t periphId, sdmmc_SpeedMode_t * const speedMode );

sdmmc_RequestState_t    Sdmmc_Set_Tuning            ( sdmmc_PeriphId_t periphId );

/* ------------------------------- Raw command -------------------------------- */

sdmmc_RequestState_t    Sdmmc_Set_Command           ( sdmmc_PeriphId_t periphId,
                                                       const sdmmc_Command_t * const command );
sdmmc_RequestState_t    Sdmmc_Get_Response           ( sdmmc_PeriphId_t periphId, sdmmc_Response_t * const response );

/* -------------------------------- Card layer -------------------------------- */

sdmmc_RequestState_t    Sdmmc_Set_CardInit          ( sdmmc_PeriphId_t periphId );
sdmmc_RequestState_t    Sdmmc_Get_CardState         ( sdmmc_PeriphId_t periphId, sdmmc_CardState_t * const cardState );
sdmmc_RequestState_t    Sdmmc_Get_CardInfo          ( sdmmc_PeriphId_t periphId, sdmmc_CardInfo_t * const cardInfo );

/* ------------------------------ Block transfers ------------------------------ */

sdmmc_RequestState_t    Sdmmc_Set_BlockRead         ( sdmmc_PeriphId_t periphId,
                                                      sdmmc_BlockNo_t startBlock,
                                                      sdmmc_BlockCnt_t blockCnt,
                                                      sdmmc_Data_t * const buffer );
sdmmc_RequestState_t    Sdmmc_Set_BlockWrite        ( sdmmc_PeriphId_t periphId,
                                                      sdmmc_BlockNo_t startBlock,
                                                      sdmmc_BlockCnt_t blockCnt,
                                                      const sdmmc_Data_t * const buffer );
sdmmc_RequestState_t    Sdmmc_Set_BlockErase        ( sdmmc_PeriphId_t periphId,
                                                      sdmmc_BlockNo_t startBlock,
                                                      sdmmc_BlockNo_t endBlock );
sdmmc_RequestState_t    Sdmmc_Set_XferStop          ( sdmmc_PeriphId_t periphId );
sdmmc_RequestState_t    Sdmmc_Get_XferState         ( sdmmc_PeriphId_t periphId, sdmmc_XferState_t * const xferState );
sdmmc_RequestState_t    Sdmmc_Get_XferError         ( sdmmc_PeriphId_t periphId, sdmmc_XferError_t * const xferError );

/* -------------------------------- Interrupts -------------------------------- */

sdmmc_RequestState_t    Sdmmc_Set_IrqPriority       ( sdmmc_PeriphId_t periphId, sdmmc_IrqPrio_t irqPriority );
sdmmc_RequestState_t    Sdmmc_Get_IrqPriority       ( sdmmc_PeriphId_t periphId, sdmmc_IrqPrio_t * const irqPriority );

/* ------------------------------------ Pins ----------------------------------- */

sdmmc_RequestState_t    Sdmmc_InitClkGpio           ( sdmmc_ClkPin_t clkPin );
sdmmc_RequestState_t    Sdmmc_InitCmdGpio           ( sdmmc_CmdPin_t cmdPin );
sdmmc_RequestState_t    Sdmmc_InitDataGpio          ( sdmmc_DataPin_t dataPin );
sdmmc_RequestState_t    Sdmmc_InitDirGpio           ( sdmmc_DirPin_t dirPin );
sdmmc_RequestState_t    Sdmmc_InitDetectGpio        ( gpio_PortId_t detectPort, gpio_PinId_t detectPin );

#ifdef __cplusplus
}
#endif

#endif /* SDMMC_SDMMC_PORT_H */
