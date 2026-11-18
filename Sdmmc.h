/**
 * \author Mr.Nobody
 * \file Sdmmc.h
 * \ingroup Sdmmc
 * \brief Sdmmc module private declarations
 *
 * Internal state and helpers of the module, not part of the public interface
 * (Sdmmc_Port.h). Shared between Sdmmc.c and Sdmmc_Reg.c.
 *
 */

#ifndef SDMMC_SDMMC_H
#define SDMMC_SDMMC_H
/* ============================== INCLUDES ================================== */
#include "Sdmmc_Port.h"                     /* Own port file include          */
/* ========================== SYMBOLIC CONSTANTS ============================ */

/** Identification clock, below the 400 kHz limit of the SD / MMC specification */
#define SDMMC_IDENT_CLK_FREQ_HZ               ( 400000u )

/** Default speed clock limit (SD 6.0 / eMMC 5.1, no tuning needed) */
#define SDMMC_DEFAULT_SPEED_CLK_FREQ_HZ        ( 25000000u )

/** High speed clock limit (SD / eMMC high speed, no tuning needed) */
#define SDMMC_HIGH_SPEED_CLK_FREQ_HZ            ( 50000000u )

/** Relative card address (RCA) used during the identification (CMD3 argument, upper 16 bits) */
#define SDMMC_IDENT_RCA                          ( 1u )

/** Number of loop iterations of a bounded wait on a register flag before a timeout is declared */
#define SDMMC_REG_WAIT_LOOP_CNT                   ( 100000u )

/** Number of ACMD41 (SD) / CMD1 (eMMC) polling attempts during the identification */
#define SDMMC_IDENT_BUSY_POLL_CNT                 ( 1000u )

/* ============================== TYPEDEFS ================================== */

/** Transfer direction of a data operation */
typedef enum
{
    SDMMC_XFER_DIR_READ = 0u, /**< Card to host                       */
    SDMMC_XFER_DIR_WRITE,     /**< Host to card                       */
    SDMMC_XFER_DIR_CNT        /**< Number of transfer direction items */
}   sdmmc_XferDir_t;

/** Run-time state of one SDMMC instance */
typedef struct
{
    sdmmc_FunctionState_t Initialized;                     /**< Instance configured by Sdmmc_Init              */
    sdmmc_Config_t        Config;                          /**< Copy of the configuration passed to Sdmmc_Init */
    sdmmc_CardState_t     CardState;                       /**< Current card state                             */
    sdmmc_CardType_t      CardType;                        /**< Type of the identified card                    */
    sdmmc_BlockCnt_t      BlockCnt;                        /**< Capacity in SDMMC_BLOCK_SIZE_BYTE blocks       */
    sdmmc_RelativeAddr_t  RelativeAddr;                    /**< Relative card address (RCA)                    */
    sdmmc_ResponseWord_t  Cid[ SDMMC_CARD_INFO_WORD_CNT ]; /**< Raw CID register                               */
    sdmmc_ResponseWord_t  Csd[ SDMMC_CARD_INFO_WORD_CNT ]; /**< Raw CSD register                               */
    sdmmc_BusWidth_t      BusWidth;                        /**< Bus width currently configured                 */
    sdmmc_SpeedMode_t     SpeedMode;                       /**< Speed mode currently configured                */
    sdmmc_Frequency_Hz_t  ClkFreq;                         /**< Bus clock currently configured (read back)     */
    sdmmc_XferState_t     XferState;                       /**< State of the current (or last) block transfer  */
    sdmmc_XferError_t     XferError;                       /**< Error bit mask of the last failed transfer     */
    sdmmc_XferDir_t       XferDir;                         /**< Direction of the transfer in progress          */
    sdmmc_BlockCnt_t      XferBlockCnt;                    /**< Remaining blocks of the transfer (POLL mode)   */
}   sdmmc_InstanceData_t;

/* ========================= EXPORTED VARIABLES ============================= */
/* ======================== EXPORTED FUNCTIONS ============================== */

sdmmc_RequestState_t    SdmmcPriv_InstanceOfPeriph      ( sdmmc_PeriphId_t periphId,
                                                          sdmmc_InstanceData_t ** const instance );
sdmmc_RequestState_t    SdmmcPriv_ClkDivOfFreq          ( sdmmc_Frequency_Hz_t kernelClk,
                                                          sdmmc_Frequency_Hz_t targetClk,
                                                          uint32_t * const clkDiv );
sdmmc_RequestState_t    SdmmcPriv_SendCommand           ( sdmmc_PeriphId_t periphId,
                                                          const sdmmc_Command_t * const command,
                                                          sdmmc_Response_t * const response );
sdmmc_RequestState_t    SdmmcPriv_SendCommandWaitBusy   ( sdmmc_PeriphId_t periphId,
                                                          const sdmmc_Command_t * const command,
                                                          sdmmc_Response_t * const response );
sdmmc_RequestState_t    SdmmcPriv_WaitCardBusyD0        ( sdmmc_PeriphId_t periphId );
sdmmc_BlockCnt_t        SdmmcPriv_BlockCntOfCsdSdsc     ( const sdmmc_ResponseWord_t csd[ SDMMC_CARD_INFO_WORD_CNT ] );
sdmmc_BlockCnt_t        SdmmcPriv_BlockCntOfCsdSdhc     ( const sdmmc_ResponseWord_t csd[ SDMMC_CARD_INFO_WORD_CNT ] );
sdmmc_RelativeAddr_t    SdmmcPriv_RelativeAddrOfCmd3Resp( sdmmc_FlagState_t isSdCard,
                                                          sdmmc_ResponseWord_t cmd3Resp0 );
sdmmc_CommandArgument_t SdmmcPriv_BlockCmdArgOfBlockNo  ( sdmmc_CardType_t cardType,
                                                          sdmmc_BlockNo_t blockNo );
sdmmc_FlagState_t       SdmmcPriv_IsSdCard              ( sdmmc_RequestState_t cmd8State,
                                                          sdmmc_RequestState_t acmd41ProbeState );

#endif /* SDMMC_SDMMC_H */
