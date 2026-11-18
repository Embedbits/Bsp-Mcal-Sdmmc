/**
 * \author Mr.Nobody
 * \defgroup Sdmmc Sdmmc
 * \brief Sdmmc module
 */

/**
 * \author Mr.Nobody
 * \file Sdmmc_Types.h
 * \ingroup Sdmmc
 * \brief Sdmmc module global types definition
 *
 * This file contains the types definitions used across the module and are
 * available for other modules through the Port file. Every classic STM32H7
 * line in scope of this branch has both SDMMC1 and SDMMC2 (see the module
 * README, availability table), as have STM32H7R / STM32H7S (AB#2201).
 *
 */

#ifndef SDMMC_SDMMC_TYPES_H
#define SDMMC_SDMMC_TYPES_H
/* ============================== INCLUDES ================================== */
#include "stdint.h"                         /* Module types definition        */
#include "Gpio_Port.h"                      /* GPIO Port module definitions   */
#include "Nvic_Port.h"                      /* NVIC Port module definitions   */
/* ========================== SYMBOLIC CONSTANTS ============================ */

/** Null pointer definition */
#define SDMMC_NULL_PTR                        ( ( void* ) 0u )

/** Block size of the module (byte), fixed for the first version (see README) */
#define SDMMC_BLOCK_SIZE_BYTE                  ( 512u )

/** Word count of the CID / CSD / raw response register arrays */
#define SDMMC_CARD_INFO_WORD_CNT                ( 4u )

/** Peripheral identification bit offset in an encoded pin value */
#define SDMMC_BIT_MASK_PERIPH_BIT_OFFSET       ( 15u )

/** Port identification bit offset in an encoded pin value */
#define SDMMC_BIT_MASK_PORT_BIT_OFFSET         ( 10u )

/** Pin identification bit offset in an encoded pin value */
#define SDMMC_BIT_MASK_PIN_BIT_OFFSET          ( 5u )

/** Alternate function identification bit offset in an encoded pin value */
#define SDMMC_BIT_MASK_AF_BIT_OFFSET           ( 0u )

/** Data line / direction kind identification bit offset in an encoded pin value */
#define SDMMC_BIT_MASK_LINE_BIT_OFFSET         ( 20u )

/** Number of data lines of the bus (D0..D7), size of the data pin array of \ref sdmmc_Config_t */
#define SDMMC_DATA_LINE_CNT                     ( 8u )

/** Number of direction (voltage-level translator) pin items (CDIR / D0DIR / D123DIR) */
#define SDMMC_DIR_PIN_ITEM_CNT                  ( 3u )

/** Transfer error bit mask: command response CRC check failed */
#define SDMMC_XFER_ERROR_CMD_CRC                ( 0x00000001u )

/** Transfer error bit mask: command response timeout */
#define SDMMC_XFER_ERROR_CMD_TIMEOUT            ( 0x00000002u )

/** Transfer error bit mask: data block CRC check failed */
#define SDMMC_XFER_ERROR_DATA_CRC               ( 0x00000004u )

/** Transfer error bit mask: data timeout */
#define SDMMC_XFER_ERROR_DATA_TIMEOUT           ( 0x00000008u )

/** Transfer error bit mask: transmit FIFO underrun */
#define SDMMC_XFER_ERROR_TX_UNDERRUN             ( 0x00000010u )

/** Transfer error bit mask: receive FIFO overrun */
#define SDMMC_XFER_ERROR_RX_OVERRUN               ( 0x00000020u )

/** Transfer error bit mask: card status reports an error after a block operation */
#define SDMMC_XFER_ERROR_CARD_STATUS              ( 0x00000040u )

/** Transfer error bit mask: IDMA transfer error */
#define SDMMC_XFER_ERROR_IDMA                     ( 0x00000080u )

/* ========================== EXPORTED MACROS =============================== */

/** Encode an instance-level (clock / command) pin configuration into a single bit-mask */
#define SDMMC_PIN_BIT_MASK_ENCODE( PERIPH_ID, PORT_ID, PIN_ID, AF_ID ) \
            ( ( (uint32_t)(PERIPH_ID) << SDMMC_BIT_MASK_PERIPH_BIT_OFFSET ) | \
              ( (uint32_t)(PORT_ID)   << SDMMC_BIT_MASK_PORT_BIT_OFFSET   ) | \
              ( (uint32_t)(PIN_ID)    << SDMMC_BIT_MASK_PIN_BIT_OFFSET    ) | \
              ( (uint32_t)(AF_ID)     << SDMMC_BIT_MASK_AF_BIT_OFFSET     )   )

/** Encode a data line pin configuration (line number D0..D7 plus the instance) into a single bit-mask */
#define SDMMC_DATA_PIN_BIT_MASK_ENCODE( LINE_NO, PERIPH_ID, PORT_ID, PIN_ID, AF_ID ) \
            ( ( (uint32_t)(LINE_NO)   << SDMMC_BIT_MASK_LINE_BIT_OFFSET   ) | \
              ( (uint32_t)(PERIPH_ID) << SDMMC_BIT_MASK_PERIPH_BIT_OFFSET ) | \
              ( (uint32_t)(PORT_ID)   << SDMMC_BIT_MASK_PORT_BIT_OFFSET   ) | \
              ( (uint32_t)(PIN_ID)    << SDMMC_BIT_MASK_PIN_BIT_OFFSET    ) | \
              ( (uint32_t)(AF_ID)     << SDMMC_BIT_MASK_AF_BIT_OFFSET     )   )

/** Encode a direction pin configuration (kind CDIR/D0DIR/D123DIR plus the instance) into a single bit-mask */
#define SDMMC_DIR_PIN_BIT_MASK_ENCODE( KIND_ID, PERIPH_ID, PORT_ID, PIN_ID, AF_ID ) \
            ( ( (uint32_t)(KIND_ID)   << SDMMC_BIT_MASK_LINE_BIT_OFFSET   ) | \
              ( (uint32_t)(PERIPH_ID) << SDMMC_BIT_MASK_PERIPH_BIT_OFFSET ) | \
              ( (uint32_t)(PORT_ID)   << SDMMC_BIT_MASK_PORT_BIT_OFFSET   ) | \
              ( (uint32_t)(PIN_ID)    << SDMMC_BIT_MASK_PIN_BIT_OFFSET    ) | \
              ( (uint32_t)(AF_ID)     << SDMMC_BIT_MASK_AF_BIT_OFFSET     )   )

/** Extract the peripheral identification from an encoded pin value */
#define SDMMC_BIT_MASK_DECODE_PERIPH( CODED_VAL ) \
            ( ( (uint32_t)(CODED_VAL) >> SDMMC_BIT_MASK_PERIPH_BIT_OFFSET ) & 0x1Fu )

/** Extract the port identification from an encoded pin value */
#define SDMMC_BIT_MASK_DECODE_PORT( CODED_VAL ) \
            ( ( (uint32_t)(CODED_VAL) >> SDMMC_BIT_MASK_PORT_BIT_OFFSET ) & 0x1Fu )

/** Extract the pin identification from an encoded pin value */
#define SDMMC_BIT_MASK_DECODE_PIN( CODED_VAL ) \
            ( ( (uint32_t)(CODED_VAL) >> SDMMC_BIT_MASK_PIN_BIT_OFFSET ) & 0x1Fu )

/** Extract the alternate function identification from an encoded pin value */
#define SDMMC_BIT_MASK_DECODE_AF( CODED_VAL ) \
            ( ( (uint32_t)(CODED_VAL) >> SDMMC_BIT_MASK_AF_BIT_OFFSET ) & 0x1Fu )

/* ============================== TYPEDEFS ================================== */

/** Major version number of the module */
typedef uint8_t sdmmc_MajorVersion_t;

/** Minor version number of the module */
typedef uint8_t sdmmc_MinorVersion_t;

/** Patch version number of the module */
typedef uint8_t sdmmc_PatchVersion_t;

/** Module version */
typedef struct
{
    sdmmc_MajorVersion_t Major; /**< Major version number */
    sdmmc_MinorVersion_t Minor; /**< Minor version number */
    sdmmc_PatchVersion_t Patch; /**< Patch version number */
}   sdmmc_ModuleVersion_t;

/** Result of a module request */
typedef enum
{
    SDMMC_REQUEST_OK = 0u, /**< The request succeeded                                           */
    SDMMC_REQUEST_ERROR    /**< The request failed (bad parameter, bad state, hardware timeout) */
}   sdmmc_RequestState_t;

/** Generic active / inactive function state of the module */
typedef enum
{
    SDMMC_FUNCTION_INACTIVE = 0u, /**< The function is inactive */
    SDMMC_FUNCTION_ACTIVE         /**< The function is active   */
}   sdmmc_FunctionState_t;

/** Generic active / inactive flag state of the module */
typedef enum
{
    SDMMC_FLAG_INACTIVE = 0u, /**< The flag is not set */
    SDMMC_FLAG_ACTIVE         /**< The flag is set     */
}   sdmmc_FlagState_t;

/** List of the SDMMC instances of the device line */
typedef enum
{
#if defined(SDMMC1)
    SDMMC_PERIPH_1 = 0u, /**< SDMMC1 instance                              */
#endif
#if defined(SDMMC2)
    SDMMC_PERIPH_2,      /**< SDMMC2 instance                              */
#endif
    SDMMC_PERIPH_CNT     /**< Number of SDMMC instances of the device line */
}   sdmmc_PeriphId_t;

/* ========================= PIN ENUMERATIONS, EARLY ========================= */
/* Sdmmc_Pins.h uses SDMMC_PERIPH_1 / SDMMC_PERIPH_2 / SDMMC_PERIPH_CNT, defined just above, and
 * its items (sdmmc_ClkPin_t, sdmmc_CmdPin_t, sdmmc_DataPin_t, sdmmc_DirPin_t) are used by
 * sdmmc_Config_t below, so it is included here rather than at the end of this file. */
#include "Sdmmc_Pins.h"                     /* Generated pin enumerations     */

/** Bus width of the card data path */
typedef enum
{
    SDMMC_BUS_WIDTH_1 = 0u, /**< 1-bit data bus (DAT0 only)             */
    SDMMC_BUS_WIDTH_4,      /**< 4-bit data bus (DAT0..DAT3)            */
    SDMMC_BUS_WIDTH_8,      /**< 8-bit data bus (DAT0..DAT7, eMMC only) */
    SDMMC_BUS_WIDTH_CNT     /**< Number of bus width items              */
}   sdmmc_BusWidth_t;

/** Speed mode of the bus (README: the sampling tuning modes need the delay block, which does not
 *  exist on classic STM32H7 - see Sdmmc_Set_SpeedMode / Sdmmc_Set_Tuning) */
typedef enum
{
    SDMMC_SPEED_MODE_DEFAULT = 0u, /**< Default speed, up to 25 MHz, no tuning needed                    */
    SDMMC_SPEED_MODE_HIGH,         /**< High speed / eMMC high speed, up to 50 MHz, no tuning needed     */
    SDMMC_SPEED_MODE_SDR50,        /**< UHS-I SDR50, needs the sampling tuning (no DLYB on this family)  */
    SDMMC_SPEED_MODE_SDR104,       /**< UHS-I SDR104, needs the sampling tuning (no DLYB on this family) */
    SDMMC_SPEED_MODE_DDR50,        /**< UHS-I DDR50 / eMMC DDR52, needs the sampling tuning (no DLYB)    */
    SDMMC_SPEED_MODE_HS200,        /**< eMMC HS200, needs the sampling tuning (no DLYB on this family)   */
    SDMMC_SPEED_MODE_CNT           /**< Number of speed mode items                                       */
}   sdmmc_SpeedMode_t;

/** Transfer mode of a block request */
typedef enum
{
    SDMMC_XFER_MODE_POLL = 0u, /**< Served by Sdmmc_Task, no DMA, no interrupt data path      */
    SDMMC_XFER_MODE_ISR,       /**< Served by the peripheral interrupt, no DMA                */
    SDMMC_XFER_MODE_DMA,       /**< Served by the internal DMA (IDMA) of the SDMMC peripheral */
    SDMMC_XFER_MODE_CNT        /**< Number of transfer mode items                             */
}   sdmmc_XferMode_t;

/** Response type expected after a command */
typedef enum
{
    SDMMC_RESPONSE_NONE = 0u,    /**< No response expected                      */
    SDMMC_RESPONSE_SHORT,        /**< 48-bit response, CRC checked              */
    SDMMC_RESPONSE_SHORT_NO_CRC, /**< 48-bit response, CRC not checked (R3, R4) */
    SDMMC_RESPONSE_LONG,         /**< 136-bit response (R2, CID / CSD)          */
    SDMMC_RESPONSE_CNT           /**< Number of response type items             */
}   sdmmc_ResponseType_t;

/** Type of the identified card */
typedef enum
{
    SDMMC_CARD_UNKNOWN = 0u, /**< No card identified yet                                          */
    SDMMC_CARD_SD_V1,        /**< SD card, physical layer version 1.xx (no CMD8)                  */
    SDMMC_CARD_SD_V2,        /**< SD standard capacity card, physical layer version 2.00 or later */
    SDMMC_CARD_SDHC_SDXC,    /**< SD high / extended capacity card (block addressed)              */
    SDMMC_CARD_MMC,          /**< MultiMediaCard (legacy, byte addressed)                         */
    SDMMC_CARD_EMMC,         /**< eMMC device (block addressed)                                   */
    SDMMC_CARD_SDIO,         /**< SDIO device (no memory identification, raw command only)        */
    SDMMC_CARD_CNT           /**< Number of card type items                                       */
}   sdmmc_CardType_t;

/** Insertion / identification state of the card */
typedef enum
{
    SDMMC_CARD_ABSENT = 0u, /**< No card detected                                         */
    SDMMC_CARD_PRESENT,     /**< Card detected, not yet identified                        */
    SDMMC_CARD_READY,       /**< Card identified and in the data transfer state           */
    SDMMC_CARD_ERROR,       /**< Card identification or a transfer failed, re-init needed */
    SDMMC_CARD_STATE_CNT    /**< Number of card state items                               */
}   sdmmc_CardState_t;

/** State of the current (or last) block transfer */
typedef enum
{
    SDMMC_XFER_STATE_IDLE = 0u, /**< No transfer in progress                                         */
    SDMMC_XFER_STATE_BUSY,      /**< A transfer (or the write busy wait) is in progress              */
    SDMMC_XFER_STATE_ERROR,     /**< The last transfer ended with an error (see Sdmmc_Get_XferError) */
    SDMMC_XFER_STATE_CNT        /**< Number of transfer state items                                  */
}   sdmmc_XferState_t;

/** Transfer error bit mask type (SDMMC_XFER_ERROR_* bits) */
typedef uint32_t sdmmc_XferError_t;

/** Block index type (0 based, one block is SDMMC_BLOCK_SIZE_BYTE) */
typedef uint32_t sdmmc_BlockNo_t;

/** Block count type */
typedef uint32_t sdmmc_BlockCnt_t;

/** Raw data buffer element type */
typedef uint8_t sdmmc_Data_t;

/** Data line number of the bus (0 = D0 .. 7 = D7), index of the data pin array of \ref sdmmc_Config_t */
typedef uint32_t sdmmc_DataLine_t;

/** Clock frequency type (Hz) */
typedef uint32_t sdmmc_Frequency_Hz_t;

/** Interrupt priority type of the instance (forwarded to Nvic) */
typedef nvic_IrqPrio_t sdmmc_IrqPrio_t;

/** Command index of a raw command (0..63) */
typedef uint8_t sdmmc_CommandIndex_t;

/** Argument of a raw command */
typedef uint32_t sdmmc_CommandArgument_t;

/** One 32-bit word of a command response or of a card register (CID / CSD) */
typedef uint32_t sdmmc_ResponseWord_t;

/** Relative card address (RCA) */
typedef uint16_t sdmmc_RelativeAddr_t;

/** Raw command descriptor for \ref Sdmmc_Set_Command */
typedef struct
{
    sdmmc_CommandIndex_t    Index;    /**< Command index (0..63)  */
    sdmmc_CommandArgument_t Argument; /**< Command argument       */
    sdmmc_ResponseType_t    Response; /**< Expected response type */
}   sdmmc_Command_t;

/** Raw command response (valid fields depend on the response type of the command sent) */
typedef struct
{
    sdmmc_ResponseWord_t Resp[ SDMMC_CARD_INFO_WORD_CNT ]; /**< R1/R3/R4/R5/R6 use Resp[0], R2 (CID/CSD) all four */
}   sdmmc_Response_t;

/** Identification and capacity information of the card in the \ref SDMMC_CARD_READY state */
typedef struct
{
    sdmmc_CardType_t     CardType;                        /**< Type of the identified card                        */
    sdmmc_BlockCnt_t     BlockCnt;                        /**< Number of SDMMC_BLOCK_SIZE_BYTE blocks of the card */
    sdmmc_RelativeAddr_t RelativeAddr;                    /**< Relative card address (RCA) of the identification  */
    sdmmc_BusWidth_t     BusWidth;                        /**< Bus width currently in use                         */
    sdmmc_SpeedMode_t    SpeedMode;                       /**< Speed mode currently in use                        */
    sdmmc_FlagState_t    WriteProtected;                  /**< Write-protect switch state (SD only)               */
    sdmmc_ResponseWord_t Cid[ SDMMC_CARD_INFO_WORD_CNT ]; /**< Raw Card Identification register (CID)             */
    sdmmc_ResponseWord_t Csd[ SDMMC_CARD_INFO_WORD_CNT ]; /**< Raw Card Specific Data register (CSD)              */
}   sdmmc_CardInfo_t;

/** Callback reporting the end of a block transfer (read / write) without error */
typedef void ( *sdmmc_XferCompleteCallback_t )( sdmmc_PeriphId_t periphId );

/** Callback reporting the error of a block transfer (bit mask, see SDMMC_XFER_ERROR_*) */
typedef void ( *sdmmc_XferErrorCallback_t )( sdmmc_PeriphId_t periphId, sdmmc_XferError_t xferError );

/** Callback reporting a card insertion / removal (from the card detect pin, if configured) */
typedef void ( *sdmmc_CardDetectCallback_t )( sdmmc_PeriphId_t periphId, sdmmc_FlagState_t cardPresent );

/** Callback switching the card supply (the board, not the module, drives the regulator) */
typedef void ( *sdmmc_PowerCallback_t )( sdmmc_PeriphId_t periphId, sdmmc_FunctionState_t supplyState );

/** Callback switching the signalling voltage to 1.8 V (the board, not the module, drives the switch) */
typedef void ( *sdmmc_VoltageSwitchCallback_t )( sdmmc_PeriphId_t periphId );

/** Configuration structure of one SDMMC instance, see Sdmmc_Init / Sdmmc_Get_DefaultConfig */
typedef struct
{
    sdmmc_PeriphId_t              PeriphId;                         /**< Instance to configure                       */
    sdmmc_XferMode_t              XferMode;                         /**< Data path serving mode                      */
    sdmmc_BusWidth_t              MaxBusWidth;                      /**< Highest bus width the board wiring allows   */
    sdmmc_Frequency_Hz_t          MaxClkFreq;                       /**< Highest bus clock of the board / card       */
    sdmmc_SpeedMode_t             MaxSpeedMode;                     /**< Highest speed mode of Sdmmc_Set_CardInit    */
    sdmmc_IrqPrio_t               IrqPriority;                      /**< NVIC priority of the instance interrupt     */
    sdmmc_ClkPin_t                ClkPin;                           /**< SDMMC_CK pin                                */
    sdmmc_CmdPin_t                CmdPin;                           /**< SDMMC_CMD pin                               */
    sdmmc_DataPin_t               DataPin[ SDMMC_DATA_LINE_CNT ];   /**< D0..D7 pins, unused above MaxBusWidth       */
    sdmmc_DirPin_t                DirPin[ SDMMC_DIR_PIN_ITEM_CNT ]; /**< CDIR / D0DIR / D123DIR pins, optional       */
    gpio_PortId_t                 DetectPort;                       /**< Card detect pin port (plain GPIO)           */
    gpio_PinId_t                  DetectPin;                        /**< Card detect pin (plain GPIO)                */
    sdmmc_XferCompleteCallback_t  XferCompleteCallback;             /**< Transfer complete notification, optional    */
    sdmmc_XferErrorCallback_t     XferErrorCallback;                /**< Transfer error notification, optional       */
    sdmmc_CardDetectCallback_t    CardDetectCallback;               /**< Card insert / remove notification, optional */
    sdmmc_PowerCallback_t         PowerCallback;                    /**< Card supply switch request, optional        */
    sdmmc_VoltageSwitchCallback_t VoltageSwitchCallback;            /**< 1.8 V signalling switch request, optional   */
}   sdmmc_Config_t;

#endif /* SDMMC_SDMMC_TYPES_H */
