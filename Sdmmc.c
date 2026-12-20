/**
 * \author Mr.Nobody
 * \file Sdmmc.c
 * \ingroup Sdmmc
 * \brief Sdmmc module source file (classic STM32H7 lines, STM32H7R / STM32H7S)
 *
 * Module management and pin configuration of the SDMMC module (AB#1868, the
 * skeleton task). The host layer (power, clock, bus width, raw command, AB#1869),
 * the card layer (SD / eMMC identification, AB#1870) and the block read / write /
 * erase through the internal DMA (AB#1871) are added by the following tasks of
 * the same story (AB#1860), see the README for the current status.
 *
 * Every classic STM32H7 line of this branch has both SDMMC1 and SDMMC2 (see the
 * README, availability table), as have STM32H7R / STM32H7S (Ral family
 * STM32H7RS, built with the same Mcal branch): their kernel clock (PLL2S), IDMA
 * buffer base address register (IDMABASER) and pin alternate functions are
 * selected by preprocessor conditions (AB#2201). No DLYB (delay
 * block) peripheral exists on this family: the sampling tuning of the modes
 * above high speed (SDR50, SDR104, DDR50, HS200) is therefore permanently
 * unavailable, not merely "not yet implemented" as on families that do have a
 * delay block - see the README and Sdmmc_Set_Tuning (AB#1871).
 *
 */
/* ============================== INCLUDES ================================== */
#include "Sdmmc.h"                          /* Own private declarations       */
#include "Sdmmc_Reg.h"                      /* Module Reg component header    */
#include "Stm32.h"                          /* Device registers definition    */
#include "Rcc_Port.h"                       /* RCC Port module definitions    */
#include "Nvic_Port.h"                      /* NVIC Port module definitions   */
#include "Gpio_Port.h"                      /* GPIO Port module definitions   */

/* ========================== PRIVATE DECLARATIONS =========================== */

/** \brief Module version, major number */
#define SDMMC_VERSION_MAJOR    ( 1u )

/** \brief Module version, minor number */
#define SDMMC_VERSION_MINOR    ( 0u )

/** \brief Module version, patch number */
#define SDMMC_VERSION_PATCH    ( 0u )

/** \brief CLKCR WIDBUS field value selecting the 1-bit bus */
#define SDMMC_WIDBUS_1BIT       ( 0u )

/** \brief CLKCR WIDBUS field value selecting the 4-bit bus */
#define SDMMC_WIDBUS_4BIT       ( 1u )

/** \brief CLKCR WIDBUS field value selecting the 8-bit bus */
#define SDMMC_WIDBUS_8BIT       ( 2u )

/** \brief POWER PWRCTRL field value powering the card off */
#define SDMMC_PWRCTRL_OFF       ( 0u )

/** \brief POWER PWRCTRL field value powering the card on */
#define SDMMC_PWRCTRL_ON        ( 3u )

/** \brief Highest value of the CLKCR CLKDIV field */
#define SDMMC_CLKDIV_MAX        ( 0x3FFu )

/** \brief Divisor factor of the CLKCR CLKDIV formula: SDMMC_CK = sdmmc_ker_ck / ( 2 * CLKDIV ) */
#define SDMMC_CLKDIV_FORMULA_FACTOR ( 2u )

/** \brief CLKCR WIDBUS field bit offset */
#define SDMMC_CLKCR_WIDBUS_SHIFT           ( 14u )

/** \brief CMD register WAITRESP field value for SDMMC_RESPONSE_NONE */
#define SDMMC_WAITRESP_NONE      ( 0u )

/** \brief CMD register WAITRESP field value for SDMMC_RESPONSE_SHORT / SHORT_NO_CRC */
#define SDMMC_WAITRESP_SHORT     ( 1u )

/** \brief CMD register WAITRESP field value for SDMMC_RESPONSE_LONG */
#define SDMMC_WAITRESP_LONG      ( 3u )

/** \brief CMD register WAITRESP field bit offset */
#define SDMMC_CMD_WAITRESP_SHIFT  ( 8u )

/** \brief Register value with every bit set (clears / reads a full register) */
#define SDMMC_REG_MASK_ALL                ( 0xFFFFFFFFu )

/** \brief SD / MMC command index: GO_IDLE_STATE */
#define SDMMC_CMD_GO_IDLE_STATE          ( 0u )

/** \brief SD command index: SEND_IF_COND */
#define SDMMC_CMD_SEND_IF_COND           ( 8u )

/** \brief eMMC command index: SEND_OP_COND */
#define SDMMC_CMD_SEND_OP_COND           ( 1u )

/** \brief SD / MMC command index: ALL_SEND_CID */
#define SDMMC_CMD_ALL_SEND_CID           ( 2u )

/** \brief SD command index: SEND_RELATIVE_ADDR */
#define SDMMC_CMD_SEND_RELATIVE_ADDR     ( 3u )

/** \brief SD / MMC command index: SET_BUS_WIDTH prefix (APP_CMD) */
#define SDMMC_CMD_APP_CMD                ( 55u )

/** \brief SD application command index: SD_SEND_OP_COND (ACMD41) */
#define SDMMC_ACMD_SD_SEND_OP_COND       ( 41u )

/** \brief SD application command index: SET_BUS_WIDTH (ACMD6) */
#define SDMMC_ACMD_SET_BUS_WIDTH         ( 6u )

/** \brief ACMD6 argument selecting the 4-bit bus (the only width this version switches to) */
#define SDMMC_ACMD6_ARG_BUS_WIDTH_4      ( 2u )

/** \brief SD / MMC command index: SEND_CSD */
#define SDMMC_CMD_SEND_CSD               ( 9u )

/** \brief SD / MMC command index: SELECT_CARD */
#define SDMMC_CMD_SELECT_CARD            ( 7u )

/** \brief Argument bit of CMD8 / ACMD41 selecting the 2.7..3.6 V voltage window with HCS */
#define SDMMC_ACMD41_ARG_HCS_VOLTAGE      ( 0x40FF8000u )

/** \brief Bit of the ACMD41 / CMD1 response signalling that the card has left the busy state */
#define SDMMC_OCR_BUSY_DONE_BIT           ( 0x80000000u )

/** \brief Argument of the SD v1 ACMD41 probe: voltage window only, no HCS bit (SD v1 has no CCS /
 *         host capacity support concept, the card is always byte addressed standard capacity) */
#define SDMMC_ACMD41_ARG_VOLTAGE_ONLY     ( 0x00FF8000u )

/** \brief CSD field: C_SIZE, byte addressed standard capacity card shift (12 bit READ_BL_LEN typical) */
#define SDMMC_CSD_SDSC_BLOCK_SHIFT        ( 9u )

/** \brief Bit offset of the relative card address (RCA) inside a command argument */
#define SDMMC_ARG_RCA_SHIFT                ( 16u )

/** \brief CSD (SDSC) field: low part of C_SIZE (bits 9:0 of CSD word 1) */
#define SDMMC_CSD_SDSC_CSIZE_LOW_MASK      ( 0x000003FFu )

/** \brief Index of the CSD / CID raw register word 1 (counted from word 0) */
#define SDMMC_CSD_WORD_1                   ( 1u )

/** \brief Index of the CSD / CID raw register word 2 (counted from word 0) */
#define SDMMC_CSD_WORD_2                   ( 2u )

/** \brief CSD (SDSC) field: bit shift joining the low and the high part of C_SIZE */
#define SDMMC_CSD_SDSC_CSIZE_JOIN_SHIFT    ( 2u )

/** \brief CSD (SDSC) field: high part of C_SIZE (bits 31:30 of CSD word 2) */
#define SDMMC_CSD_SDSC_CSIZE_HIGH_MASK     ( 0xC0000000u )

/** \brief CSD (SDSC) field: bit shift extracting the high part of C_SIZE */
#define SDMMC_CSD_SDSC_CSIZE_HIGH_SHIFT    ( 30u )

/** \brief CSD (SDSC) field: C_SIZE_MULT (bits 17:15 of CSD word 2) */
#define SDMMC_CSD_SDSC_CSIZE_MULT_MASK     ( 0x00038000u )

/** \brief CSD (SDSC) field: bit shift of C_SIZE_MULT */
#define SDMMC_CSD_SDSC_CSIZE_MULT_SHIFT    ( 15u )

/** \brief CSD (SDSC) field: READ_BL_LEN (bits 83:80 of the CSD = bits 19:16 of RESP2 / CSD word 1) */
#define SDMMC_CSD_SDSC_READ_BL_LEN_MASK    ( 0x000F0000u )

/** \brief CSD (SDSC) field: bit shift of READ_BL_LEN */
#define SDMMC_CSD_SDSC_READ_BL_LEN_SHIFT   ( 16u )

/** \brief CSD (SDSC) capacity formula fixed exponent added to C_SIZE_MULT (SD physical layer spec) */
#define SDMMC_CSD_SDSC_CSIZE_MULT_OFFSET   ( 2u )

/** \brief CSD (SDHC/SDXC) field: low part of C_SIZE (bits 5:0 of CSD word 1) */
#define SDMMC_CSD_SDHC_CSIZE_LOW_MASK      ( 0x0000003Fu )

/** \brief CSD (SDHC/SDXC) field: bit shift joining the low and the high part of C_SIZE */
#define SDMMC_CSD_SDHC_CSIZE_JOIN_SHIFT    ( 16u )

/** \brief CSD (SDHC/SDXC) field: high part of C_SIZE (bits 31:16 of CSD word 2) */
#define SDMMC_CSD_SDHC_CSIZE_HIGH_MASK     ( 0xFFFF0000u )

/** \brief CSD (SDHC/SDXC) field: bit shift extracting the high part of C_SIZE */
#define SDMMC_CSD_SDHC_CSIZE_HIGH_SHIFT    ( 16u )

/** \brief CSD (SDHC/SDXC) capacity formula unit (SDMMC_BLOCK_SIZE_BYTE blocks per C_SIZE unit) */
#define SDMMC_CSD_SDHC_BLOCK_UNIT          ( 1024u )

/** \brief CMD8 (SEND_IF_COND) argument: voltage supplied (2.7..3.6V) and the check pattern */
#define SDMMC_CMD8_CHECK_PATTERN_ARG       ( 0x000001AAu )

/** \brief OCR bit signalling a high / extended capacity card (CCS) */
#define SDMMC_OCR_CCS_BIT                  ( 0x40000000u )

/** \brief eMMC CMD1 (SEND_OP_COND) argument: voltage window and sector addressing mode */
#define SDMMC_CMD1_ARG_SECTOR_MODE         ( 0x40FF8080u )

/** \brief DCTRL DTMODE field value selecting a block data transfer */
#define SDMMC_DTMODE_BLOCK        ( 0u )

/** \brief DCTRL DBLOCKSIZE field value of SDMMC_BLOCK_SIZE_BYTE (512 = 2^9) */
#define SDMMC_DBLOCKSIZE_512      ( 9u )

/** \brief SD / MMC command index: READ_SINGLE_BLOCK */
#define SDMMC_CMD_READ_SINGLE_BLOCK      ( 17u )

/** \brief SD / MMC command index: READ_MULTIPLE_BLOCK */
#define SDMMC_CMD_READ_MULTIPLE_BLOCK    ( 18u )

/** \brief SD / MMC command index: WRITE_SINGLE_BLOCK */
#define SDMMC_CMD_WRITE_SINGLE_BLOCK     ( 24u )

/** \brief SD / MMC command index: WRITE_MULTIPLE_BLOCK */
#define SDMMC_CMD_WRITE_MULTIPLE_BLOCK   ( 25u )

/** \brief SD / MMC command index: ERASE_GROUP_START */
#define SDMMC_CMD_ERASE_GROUP_START      ( 32u )

/** \brief SD / MMC command index: ERASE_GROUP_END */
#define SDMMC_CMD_ERASE_GROUP_END        ( 33u )

/** \brief SD / MMC command index: ERASE */
#define SDMMC_CMD_ERASE                  ( 38u )

/** \brief SD / MMC command index: STOP_TRANSMISSION */
#define SDMMC_CMD_STOP_TRANSMISSION      ( 12u )

/** \brief SD command index: SWITCH_FUNC (CMD6, switches the card into high speed mode) */
#define SDMMC_CMD_SWITCH_FUNC            ( 6u )

/** \brief CMD6 (SWITCH_FUNC) argument switching the card into function group 1 = High Speed, mode
 *         bit (bit 31) set to "switch" (not "check"), every other function group left unchanged
 *         (0xF, SD Physical Layer Specification, "Switch Function Command") */
#define SDMMC_CMD6_ARG_SD_HIGH_SPEED      ( 0x80FFFFF1u )

/** \brief DLEN register field mask (data length in bytes) */
#define SDMMC_DLEN_MASK                    ( 0x01FFFFFFu )

/** \brief Highest block count a single transfer can request: floor( SDMMC_DLEN_MASK / SDMMC_BLOCK_SIZE_BYTE ),
 *         the 25-bit DLEN field cannot express one more full block (RM0433, "SDMMC data length register") */
#define SDMMC_BLOCK_CNT_MAX                ( 0xFFFFu )

/** \brief IDMACTRL register bit: internal DMA enable (IDMAEN) */
#define SDMMC_IDMA_ENABLE_BIT              ( 0x00000001u )

/** \brief DCTRL DTMODE field bit offset */
#define SDMMC_DCTRL_DTMODE_SHIFT           ( 2u )

/** \brief DCTRL DBLOCKSIZE field bit offset */
#define SDMMC_DCTRL_DBLOCKSIZE_SHIFT       ( 4u )

/** \brief Word alignment (byte count) required of a block transfer buffer */
#define SDMMC_BUF_ALIGN_BYTES              ( 4u )

/* =========================== LOCAL VARIABLES ============================== */

/** \brief Run-time state of every available SDMMC instance, indexed by sdmmc_PeriphId_t */
static sdmmc_InstanceData_t sdmmc_Instance[ SDMMC_PERIPH_CNT ];

/**
 * \brief Kernel clock source RCC peripheral ID of every available SDMMC instance: the reset value of the
 *        SDMMC kernel clock selection, PLL1Q on the classic STM32H7 lines, PLL2S on STM32H7R / STM32H7S
 *        (RCC_CCIPR1.SDMMC12SEL: pll2_s_ck or pll2_t_ck, no PLL1Q SDMMC kernel clock there)
 */
static const rcc_PeriphId_t sdmmc_KernelClkPeriph[ SDMMC_PERIPH_CNT ] =
{
#if defined(RCC_CCIPR1_SDMMC12SEL)
#if defined(SDMMC1)
    RCC_PERIPH_SDMMC1_PLL2S, /**< SDMMC_PERIPH_1 kernel clock */
#endif
#if defined(SDMMC2)
    RCC_PERIPH_SDMMC2_PLL2S, /**< SDMMC_PERIPH_2 kernel clock */
#endif
#else
#if defined(SDMMC1)
    RCC_PERIPH_SDMMC1_PLL1Q, /**< SDMMC_PERIPH_1 kernel clock */
#endif
#if defined(SDMMC2)
    RCC_PERIPH_SDMMC2_PLL1Q, /**< SDMMC_PERIPH_2 kernel clock */
#endif
#endif
};

_Static_assert( ( sizeof( sdmmc_KernelClkPeriph ) / sizeof( rcc_PeriphId_t ) ) == SDMMC_PERIPH_CNT,
                 "Sdmmc: sdmmc_KernelClkPeriph has incorrect size." );

/** \brief Response register of every response word, indexed 0..SDMMC_CARD_INFO_WORD_CNT - 1 */
static const sdmmc_RegId_t sdmmc_RespReg[ SDMMC_CARD_INFO_WORD_CNT ] =
{
    SDMMC_REG_RESP1, /**< Response word 0 */
    SDMMC_REG_RESP2, /**< Response word 1 */
    SDMMC_REG_RESP3, /**< Response word 2 */
    SDMMC_REG_RESP4, /**< Response word 3 */
};

_Static_assert( ( sizeof( sdmmc_RespReg ) / sizeof( sdmmc_RegId_t ) ) == SDMMC_CARD_INFO_WORD_CNT,
                 "Sdmmc: sdmmc_RespReg has incorrect size." );

/** \brief NVIC interrupt line of every available SDMMC instance */
static const nvic_PeriphIrqList_t sdmmc_IrqLine[ SDMMC_PERIPH_CNT ] =
{
#if defined(SDMMC1)
    NVIC_PERIPH_IRQ_SDMMC1, /**< SDMMC_PERIPH_1 interrupt */
#endif
#if defined(SDMMC2)
    NVIC_PERIPH_IRQ_SDMMC2, /**< SDMMC_PERIPH_2 interrupt */
#endif
};

_Static_assert( ( sizeof( sdmmc_IrqLine ) / sizeof( nvic_PeriphIrqList_t ) ) == SDMMC_PERIPH_CNT,
                 "Sdmmc: sdmmc_IrqLine has incorrect size." );

/* ========================== PRIVATE FUNCTIONS ============================== */

/**
 * \brief Configures one GPIO pin as the SDMMC alternate function decoded from an encoded pin value.
 *
 * \param portId [in] : Decoded port.
 * \param pinId  [in] : Decoded pin.
 * \param altFunc[in] : Decoded alternate function.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR when the GPIO module rejects a step.
 */
static sdmmc_RequestState_t SdmmcPriv_InitAltFuncGpio( gpio_PortId_t portId,
                                                       gpio_PinId_t pinId,
                                                       gpio_AltFunction_t altFunc )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    gpio_RequestState_t   gpioState = GPIO_REQUEST_ERROR;
    gpio_Config_t          gpioConfig;

    gpioConfig.PortId         = portId;
    gpioConfig.PinId          = pinId;
    gpioConfig.PinMode        = GPIO_PIN_MODE_ALTERNATE;
    gpioConfig.PinPull        = GPIO_PIN_PULL_UP;
    gpioConfig.PinSpeed       = GPIO_PIN_SPEED_VERY_HIGH;
    gpioConfig.PinOutType     = GPIO_PIN_OUTPUT_PUSHPULL;
    gpioConfig.PinAltFunction = altFunc;
    gpioConfig.PinActiveLevel = GPIO_PIN_LEVEL_HIGH;
    gpioState                 = Gpio_Init( &gpioConfig );

    if( GPIO_REQUEST_OK == gpioState )
    {
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Gpio rejected the configuration, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}

/**
 * \brief Converts a bus width enum item into the CLKCR WIDBUS field value.
 *
 * \param busWidth [in] : Bus width to convert.
 *
 * \return WIDBUS field value, SDMMC_WIDBUS_1BIT for an invalid parameter.
 */
static uint32_t SdmmcPriv_WidBusOfBusWidth( sdmmc_BusWidth_t busWidth )
{
    uint32_t widBus = SDMMC_WIDBUS_1BIT;

    if( SDMMC_BUS_WIDTH_4 == busWidth )
    {
        widBus = SDMMC_WIDBUS_4BIT;
    }
    else if( SDMMC_BUS_WIDTH_8 == busWidth )
    {
        widBus = SDMMC_WIDBUS_8BIT;
    }
    else
    {
        /* SDMMC_BUS_WIDTH_1 or invalid value, 1-bit bus is the safe default */
        widBus = SDMMC_WIDBUS_1BIT;
    }

    return ( widBus );
}


/**
 * \brief Tells whether a speed mode needs the sampling tuning. No DLYB (delay block) peripheral
 *        exists on classic STM32H7 (see the README): every mode above high speed always needs
 *        tuning that this family can never provide.
 *
 * \param speedMode [in] : Speed mode to check.
 *
 * \return SDMMC_FLAG_ACTIVE when the mode needs tuning, SDMMC_FLAG_INACTIVE otherwise.
 */
static sdmmc_FlagState_t SdmmcPriv_SpeedModeNeedsTuning( sdmmc_SpeedMode_t speedMode )
{
    sdmmc_FlagState_t needsTuning = SDMMC_FLAG_INACTIVE;

    if( ( SDMMC_SPEED_MODE_DEFAULT == speedMode ) ||
        ( SDMMC_SPEED_MODE_HIGH    == speedMode )    )
    {
        needsTuning = SDMMC_FLAG_INACTIVE;
    }
    else
    {
        needsTuning = SDMMC_FLAG_ACTIVE;
    }

    return ( needsTuning );
}


/**
 * \brief Waits (bounded) for the end of a raw command (sent / response received or a command error).
 *
 * \param periphId [in]  : Instance identification.
 * \param response [out] : Pointer receiving the four response words, may be SDMMC_NULL_PTR.
 *
 * \return SDMMC_REQUEST_OK when the command completed without a command error, SDMMC_REQUEST_ERROR otherwise.
 */
static sdmmc_RequestState_t SdmmcPriv_WaitCommandEnd( sdmmc_PeriphId_t periphId, sdmmc_Response_t * const response )
{
    sdmmc_RequestState_t retState   = SDMMC_REQUEST_ERROR;
    uint32_t              staValue  = 0u;
    uint32_t               endMask  = ( SDMMC_STA_CMDSENT_Msk | SDMMC_STA_CMDREND_Msk |
                                         SDMMC_STA_CTIMEOUT_Msk | SDMMC_STA_CCRCFAIL_Msk );

    for( uint32_t idx = 0u;
         ( SDMMC_REG_WAIT_LOOP_CNT > idx ) &&
         ( 0u                      == ( staValue & endMask ) ) ;
         idx++ )
    {
        staValue = Sdmmc_Get_RegVal( periphId, SDMMC_REG_STA, endMask );
    }

    if( 0u != ( staValue & ( SDMMC_STA_CMDSENT_Msk | SDMMC_STA_CMDREND_Msk ) ) )
    {
        if( SDMMC_NULL_PTR != response )
        {
            for( uint32_t wordIdx = 0u; ( SDMMC_CARD_INFO_WORD_CNT > wordIdx ) ; wordIdx++ )
            {
                response->Resp[wordIdx] = Sdmmc_Get_RegVal( periphId, sdmmc_RespReg[wordIdx], SDMMC_REG_MASK_ALL );
            }
        }
        else
        {
            /* No response requested, no action required */
        }
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Timeout or CRC error, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    Sdmmc_Set_RegVal( periphId, SDMMC_REG_ICR, SDMMC_REG_MASK_ALL, SDMMC_REG_MASK_ALL );

    return ( retState );
}

/**
 * \brief Sends ACMD55 (APP_CMD, selects the card for the next application command).
 *
 * \param periphId      [in] : Instance identification.
 * \param relativeAddr  [in] : Relative card address, 0 before the card is selected.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
static sdmmc_RequestState_t SdmmcPriv_SendAppCmdPrefix( sdmmc_PeriphId_t periphId, uint16_t relativeAddr )
{
    sdmmc_Command_t appCmd =
    {
        .Index    = SDMMC_CMD_APP_CMD,
        .Argument = ( (uint32_t)relativeAddr << SDMMC_ARG_RCA_SHIFT ),
        .Response = SDMMC_RESPONSE_SHORT_NO_CRC,
    };

    return ( SdmmcPriv_SendCommand( periphId, &appCmd, SDMMC_NULL_PTR ) );
}


/**
 * \brief Computes the block count of a standard capacity SD / MMC card from its CSD register.
 *
 * \param csd [in] : Raw CSD register (four 32-bit words, MSB first as read from RESP1..RESP4).
 *
 * \return Capacity in SDMMC_BLOCK_SIZE_BYTE blocks.
 */
sdmmc_BlockCnt_t SdmmcPriv_BlockCntOfCsdSdsc( const sdmmc_ResponseWord_t csd[ SDMMC_CARD_INFO_WORD_CNT ] )
{
    uint32_t csdWord1   = csd[SDMMC_CSD_WORD_1];
    uint32_t csdWord2   = csd[SDMMC_CSD_WORD_2];
    uint32_t cSize      = ( ( ( csdWord1 & SDMMC_CSD_SDSC_CSIZE_LOW_MASK ) << SDMMC_CSD_SDSC_CSIZE_JOIN_SHIFT ) |
                        ( ( csdWord2 & SDMMC_CSD_SDSC_CSIZE_HIGH_MASK ) >> SDMMC_CSD_SDSC_CSIZE_HIGH_SHIFT ) );
    uint32_t cSizeMult  = ( ( csdWord2 & SDMMC_CSD_SDSC_CSIZE_MULT_MASK ) >> SDMMC_CSD_SDSC_CSIZE_MULT_SHIFT );
    uint32_t readBlLen  = ( ( csdWord1 & SDMMC_CSD_SDSC_READ_BL_LEN_MASK ) >> SDMMC_CSD_SDSC_READ_BL_LEN_SHIFT );
    uint32_t blockCnt   = ( ( cSize + 1u ) << ( cSizeMult + SDMMC_CSD_SDSC_CSIZE_MULT_OFFSET ) );

    /* The capacity in bytes is blockCnt * 2^readBlLen; convert to SDMMC_BLOCK_SIZE_BYTE blocks */
    if( SDMMC_CSD_SDSC_BLOCK_SHIFT <= readBlLen )
    {
        blockCnt = ( blockCnt << ( readBlLen - SDMMC_CSD_SDSC_BLOCK_SHIFT ) );
    }
    else
    {
        blockCnt = ( blockCnt >> ( SDMMC_CSD_SDSC_BLOCK_SHIFT - readBlLen ) );
    }

    return ( blockCnt );
}


/**
 * \brief Computes the block count of a high / extended capacity SD card (CSD version 2.0) from its CSD.
 *
 * \param csd [in] : Raw CSD register (four 32-bit words, MSB first as read from RESP1..RESP4).
 *
 * \return Capacity in SDMMC_BLOCK_SIZE_BYTE blocks.
 */
sdmmc_BlockCnt_t SdmmcPriv_BlockCntOfCsdSdhc( const sdmmc_ResponseWord_t csd[ SDMMC_CARD_INFO_WORD_CNT ] )
{
    uint32_t csdWord1 = csd[SDMMC_CSD_WORD_1];
    uint32_t csdWord2 = csd[SDMMC_CSD_WORD_2];
    uint32_t cSize = ( ( ( csdWord1 & SDMMC_CSD_SDHC_CSIZE_LOW_MASK ) << SDMMC_CSD_SDHC_CSIZE_JOIN_SHIFT ) |
                   ( ( csdWord2 & SDMMC_CSD_SDHC_CSIZE_HIGH_MASK ) >> SDMMC_CSD_SDHC_CSIZE_HIGH_SHIFT ) );

    return ( ( cSize + 1u ) * SDMMC_CSD_SDHC_BLOCK_UNIT );
}


/**
 * \brief Extracts the relative card address (RCA) out of the CMD3 response: a SD card generates its
 *        own RCA (upper 16 bits of the R6 response, SD Physical Layer Specification "SEND_RELATIVE_ADDR"),
 *        an eMMC device accepts the RCA the host assigned in the CMD3 argument (eMMC JESD84-B51,
 *        "SEND_RELATIVE_ADDR"), which this module always sets to SDMMC_IDENT_RCA.
 *
 * \param isSdCard   [in] : SDMMC_FLAG_ACTIVE for a SD card, SDMMC_FLAG_INACTIVE for an eMMC device.
 * \param cmd3Resp0  [in] : Resp[0] word of the CMD3 response.
 *
 * \return Relative card address to use for every following command (CMD7, CMD9, ...).
 */
sdmmc_RelativeAddr_t SdmmcPriv_RelativeAddrOfCmd3Resp( sdmmc_FlagState_t isSdCard, sdmmc_ResponseWord_t cmd3Resp0 )
{
    uint16_t relativeAddr;

    if( SDMMC_FLAG_ACTIVE == isSdCard )
    {
        relativeAddr = (uint16_t)( cmd3Resp0 >> SDMMC_ARG_RCA_SHIFT );
    }
    else
    {
        relativeAddr = (uint16_t)SDMMC_IDENT_RCA;
    }

    return ( relativeAddr );
}


/**
 * \brief Builds the argument of a block read / write / erase command: a byte address for a standard
 *        capacity, byte addressed card (SD v1, SD v2 SDSC), a block number for a block addressed card
 *        (SDHC / SDXC, eMMC with sector addressing - this module always requests sector addressing in
 *        CMD1, see SDMMC_CMD1_ARG_SECTOR_MODE).
 *
 * \param cardType [in] : Type of the identified card.
 * \param blockNo  [in] : Block number (0 based, SDMMC_BLOCK_SIZE_BYTE per block).
 *
 * \return Command argument (byte address or block number, depending on the card type).
 */
sdmmc_CommandArgument_t SdmmcPriv_BlockCmdArgOfBlockNo( sdmmc_CardType_t cardType, sdmmc_BlockNo_t blockNo )
{
    uint32_t cmdArg;

    if( ( SDMMC_CARD_SDHC_SDXC == cardType ) ||
        ( SDMMC_CARD_EMMC      == cardType )    )
    {
        cmdArg = (uint32_t)blockNo;
    }
    else
    {
        /* SD v1, SD v2 SDSC (byte addressed card), or an unknown type: safest is the byte address */
        cmdArg = ( (uint32_t)blockNo * SDMMC_BLOCK_SIZE_BYTE );
    }

    return ( cmdArg );
}


/**
 * \brief Decides whether the card being identified is a SD card (v1 or v2) rather than an eMMC
 *        device: a SD v2+ card answers CMD8 (SEND_IF_COND); a SD v1 card has no CMD8 at all (it
 *        predates the SD Physical Layer Specification version that introduced it) but does answer
 *        CMD55 (APP_CMD) followed by ACMD41 without the HCS bit, which no eMMC device ever does (eMMC
 *        has no application command set at all).
 *
 * \param cmd8State        [in] : Result of the CMD8 (SEND_IF_COND) attempt.
 * \param acmd41ProbeState [in] : Result of the CMD55 + ACMD41 (no HCS) probe attempt.
 *
 * \return SDMMC_FLAG_ACTIVE for a SD card (v1 or v2), SDMMC_FLAG_INACTIVE otherwise (eMMC).
 */
sdmmc_FlagState_t SdmmcPriv_IsSdCard( sdmmc_RequestState_t cmd8State, sdmmc_RequestState_t acmd41ProbeState )
{
    sdmmc_FlagState_t isSdCard;

    if( ( SDMMC_REQUEST_OK == cmd8State ) ||
        ( SDMMC_REQUEST_OK == acmd41ProbeState )  )
    {
        isSdCard = SDMMC_FLAG_ACTIVE;
    }
    else
    {
        isSdCard = SDMMC_FLAG_INACTIVE;
    }

    return ( isSdCard );
}


/**
 * \brief Waits (bounded) for the card to leave the busy state signalled on the D0 line (STA BUSYD0),
 *        the way a R1b response command (CMD7 SELECT_CARD, CMD12 STOP_TRANSMISSION, CMD38 ERASE) and a
 *        block write (programming busy) report that the card is still busy after the command response.
 *
 * \param periphId [in] : Instance identification.
 *
 * \return SDMMC_REQUEST_OK once the card is no longer busy, SDMMC_REQUEST_ERROR on timeout.
 */
sdmmc_RequestState_t SdmmcPriv_WaitCardBusyD0( sdmmc_PeriphId_t periphId )
{
    sdmmc_RequestState_t retState = SDMMC_REQUEST_ERROR;
    uint32_t               busyBit = SDMMC_STA_BUSYD0_Msk;

    for( uint32_t idx = 0u;
         ( SDMMC_REG_WAIT_LOOP_CNT > idx ) &&
         ( 0u                      != busyBit ) ;
         idx++ )
    {
        busyBit = Sdmmc_Get_RegVal( periphId, SDMMC_REG_STA, SDMMC_STA_BUSYD0_Msk );
    }

    if( 0u == busyBit )
    {
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Busy timeout, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Sends a command that answers with a R1b response (busy signalled on D0 after the response:
 *        CMD7 SELECT_CARD, CMD12 STOP_TRANSMISSION, CMD38 ERASE) and waits for the card to leave the
 *        busy state before returning.
 *
 * \param periphId [in]  : Instance identification.
 * \param command  [in]  : Command to send.
 * \param response [out] : Pointer receiving the response, may be SDMMC_NULL_PTR.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise (including a busy timeout).
 */
sdmmc_RequestState_t SdmmcPriv_SendCommandWaitBusy( sdmmc_PeriphId_t periphId,
                                                    const sdmmc_Command_t * const command,
                                                    sdmmc_Response_t * const response )
{
    sdmmc_RequestState_t retState = SdmmcPriv_SendCommand( periphId, command, response );

    if( SDMMC_REQUEST_OK == retState )
    {
        retState = SdmmcPriv_WaitCardBusyD0( periphId );
    }
    else
    {
        /* Command itself failed, no action required */
    }

    return ( retState );
}

/* Internal DMA: classic STM32H7 has the older single / double buffer form of the IDMA
 * (IDMACTRL / IDMABASE0 / IDMABASE1 / IDMABSIZE), not the linked-list extension of newer families
 * (no IDMALAR / IDMABAR register exists in the CMSIS SDMMC_TypeDef of this family - see the
 * README); STM32H7R / STM32H7S have the linked-list form with the one base address register
 * IDMABASER. This version uses the single buffer mode only (IDMABASE0 or IDMABASER,
 * SDMMC_REG_IDMA_BUF_BASE): one contiguous buffer per request, enough for a transfer that fits one
 * IDMABSIZE buffer, the same limitation the STM32H5 reference implementation already applies to its
 * own (linked-list capable) IDMABASER. */

/**
 * \brief Starts a block data transfer on the host (DLEN / DCTRL / IDMA), the command itself is sent
 *        by the caller.
 *
 * \note Cache maintenance around the IDMA buffer (invalidate before a read, clean before a write) is
 *       not done here: this checkout has no Cache module for STM32H7 yet. The application must place
 *       the transfer buffer in a non-cacheable region (or disable the D-cache for it) when the line
 *       has the D-cache enabled - see the README.
 *
 * \param periphId  [in] : Instance identification.
 * \param buffer    [in] : Buffer address (word aligned, checked by the caller).
 * \param blockCnt  [in] : Number of SDMMC_BLOCK_SIZE_BYTE blocks.
 * \param xferDir   [in] : Transfer direction.
 */
static void SdmmcPriv_StartDataXfer( sdmmc_PeriphId_t periphId,
                                     uint32_t buffer,
                                     sdmmc_BlockCnt_t blockCnt,
                                     sdmmc_XferDir_t xferDir )
{
    uint32_t dtDir = 0u;

    if( SDMMC_XFER_DIR_READ == xferDir )
    {
        dtDir = SDMMC_DCTRL_DTDIR_Msk;
    }
    else
    {
        dtDir = 0u;
    }

    Sdmmc_Set_RegVal( periphId, SDMMC_REG_DTIMER, SDMMC_REG_MASK_ALL, SDMMC_REG_MASK_ALL );
    Sdmmc_Set_RegVal( periphId, SDMMC_REG_DLEN, SDMMC_DLEN_MASK, ( blockCnt * SDMMC_BLOCK_SIZE_BYTE ) );
    Sdmmc_Set_RegVal( periphId, SDMMC_REG_IDMA_BUF_BASE, SDMMC_REG_MASK_ALL, buffer );
    Sdmmc_Set_RegVal( periphId, SDMMC_REG_IDMACTRL, SDMMC_IDMA_ENABLE_BIT, SDMMC_IDMA_ENABLE_BIT );
    Sdmmc_Set_RegVal( periphId,
                      SDMMC_REG_DCTRL,
                      ( SDMMC_DCTRL_DTEN_Msk | SDMMC_DCTRL_DTDIR_Msk |
                        SDMMC_DCTRL_DTMODE_Msk | SDMMC_DCTRL_DBLOCKSIZE_Msk ),
                      ( SDMMC_DCTRL_DTEN_Msk | dtDir | ( SDMMC_DTMODE_BLOCK << SDMMC_DCTRL_DTMODE_SHIFT ) |
                        ( SDMMC_DBLOCKSIZE_512 << SDMMC_DCTRL_DBLOCKSIZE_SHIFT ) ) );
}


/**
 * \brief Waits (bounded) for the end of a block data transfer and builds the error bit mask.
 *
 * \param periphId [in] : Instance identification.
 *
 * \return SDMMC_XFER_ERROR_* bit mask, 0 when the transfer ended without error.
 */
static sdmmc_XferError_t SdmmcPriv_WaitDataXferEnd( sdmmc_PeriphId_t periphId )
{
    sdmmc_XferError_t xferError = 0u;
    uint32_t           staValue = 0u;
    uint32_t            endMask = ( SDMMC_STA_DATAEND_Msk | SDMMC_STA_DCRCFAIL_Msk | SDMMC_STA_DTIMEOUT_Msk |
                                     SDMMC_STA_TXUNDERR_Msk | SDMMC_STA_RXOVERR_Msk );

    for( uint32_t idx = 0u;
         ( SDMMC_REG_WAIT_LOOP_CNT > idx ) &&
         ( 0u                      == ( staValue & endMask ) ) ;
         idx++ )
    {
        staValue = Sdmmc_Get_RegVal( periphId, SDMMC_REG_STA, endMask );
    }

    if( 0u != ( staValue & SDMMC_STA_DCRCFAIL_Msk ) )
    {
        xferError |= SDMMC_XFER_ERROR_DATA_CRC;
    }
    else
    {
        /* No action required */
    }
    if( 0u != ( staValue & SDMMC_STA_DTIMEOUT_Msk ) )
    {
        xferError |= SDMMC_XFER_ERROR_DATA_TIMEOUT;
    }
    else
    {
        /* No action required */
    }
    if( 0u != ( staValue & SDMMC_STA_TXUNDERR_Msk ) )
    {
        xferError |= SDMMC_XFER_ERROR_TX_UNDERRUN;
    }
    else
    {
        /* No action required */
    }
    if( 0u != ( staValue & SDMMC_STA_RXOVERR_Msk ) )
    {
        xferError |= SDMMC_XFER_ERROR_RX_OVERRUN;
    }
    else
    {
        /* No action required */
    }
    if( 0u == ( staValue & endMask ) )
    {
        xferError |= SDMMC_XFER_ERROR_IDMA;
    }
    else
    {
        /* No action required */
    }

    Sdmmc_Set_RegVal( periphId, SDMMC_REG_IDMACTRL, SDMMC_IDMA_ENABLE_BIT, 0u );
    Sdmmc_Set_RegVal( periphId, SDMMC_REG_ICR, SDMMC_REG_MASK_ALL, SDMMC_REG_MASK_ALL );

    return ( xferError );
}

/* ========================= EXPORTED FUNCTIONS =============================== */

/**
 * \brief Finds the run-time instance data of a peripheral ID.
 *
 * \param periphId [in]  : Instance identification.
 * \param instance [out] : Pointer receiving the instance data pointer.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR for an invalid periphId.
 */
sdmmc_RequestState_t SdmmcPriv_InstanceOfPeriph( sdmmc_PeriphId_t periphId, sdmmc_InstanceData_t ** const instance )
{
    sdmmc_RequestState_t retState = SDMMC_REQUEST_ERROR;

    if( ( SDMMC_PERIPH_CNT > periphId ) &&
        ( SDMMC_NULL_PTR   != instance )    )
    {
        *instance = &sdmmc_Instance[periphId];
        retState  = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Computes the CLKCR CLKDIV field value for a target bus clock not exceeding targetClk.
 *
 * \param kernelClk [in]  : Kernel clock of the instance (Hz).
 * \param targetClk [in]  : Highest wanted bus clock (Hz).
 * \param clkDiv    [out] : Pointer receiving the CLKDIV field value.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR for an invalid parameter.
 */
sdmmc_RequestState_t SdmmcPriv_ClkDivOfFreq( sdmmc_Frequency_Hz_t kernelClk,
                                             sdmmc_Frequency_Hz_t targetClk,
                                             uint32_t * const clkDiv )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    uint32_t               divRaw  = 0u;

    if( ( 0u          != kernelClk ) &&
        ( 0u          != targetClk ) &&
        ( SDMMC_NULL_PTR != clkDiv )     )
    {
        if( kernelClk <= targetClk )
        {
            divRaw = 0u;
        }
        else
        {
            divRaw = ( ( kernelClk + ( SDMMC_CLKDIV_FORMULA_FACTOR * targetClk ) - 1u ) /
                       ( SDMMC_CLKDIV_FORMULA_FACTOR * targetClk ) );
        }

        if( SDMMC_CLKDIV_MAX < divRaw )
        {
            divRaw = SDMMC_CLKDIV_MAX;
        }
        else
        {
            /* Computed value already fits the field, no action required */
        }

        *clkDiv  = divRaw;
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Sends a raw command and waits (bounded) for its end, used by the host and the card layer.
 *
 * \param periphId [in]  : Instance identification.
 * \param command  [in]  : Command to send.
 * \param response [out] : Pointer receiving the response, may be SDMMC_NULL_PTR.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t SdmmcPriv_SendCommand( sdmmc_PeriphId_t periphId,
                                            const sdmmc_Command_t * const command,
                                            sdmmc_Response_t * const response )
{
    sdmmc_RequestState_t retState   = SDMMC_REQUEST_ERROR;
    uint32_t               waitResp = SDMMC_WAITRESP_NONE;

    if( SDMMC_RESPONSE_NONE == command->Response )
    {
        waitResp = SDMMC_WAITRESP_NONE;
    }
    else if( SDMMC_RESPONSE_LONG == command->Response )
    {
        waitResp = SDMMC_WAITRESP_LONG;
    }
    else
    {
        /* SDMMC_RESPONSE_SHORT or SDMMC_RESPONSE_SHORT_NO_CRC */
        waitResp = SDMMC_WAITRESP_SHORT;
    }

    Sdmmc_Set_RegVal( periphId, SDMMC_REG_ARG, SDMMC_REG_MASK_ALL, command->Argument );
    Sdmmc_Set_RegVal( periphId,
                      SDMMC_REG_CMD,
                      ( SDMMC_CMD_CMDINDEX_Msk | SDMMC_CMD_WAITRESP_Msk | SDMMC_CMD_CPSMEN_Msk ),
                      ( (uint32_t)command->Index | ( waitResp << SDMMC_CMD_WAITRESP_SHIFT ) | SDMMC_CMD_CPSMEN_Msk ) );

    retState = SdmmcPriv_WaitCommandEnd( periphId, response );

    return ( retState );
}


/**
 * \brief Returns the module version.
 *
 * \return Module version.
 */
sdmmc_ModuleVersion_t Sdmmc_Get_ModuleVersion( void )
{
    sdmmc_ModuleVersion_t version =
    {
        .Major = SDMMC_VERSION_MAJOR,
        .Minor = SDMMC_VERSION_MINOR,
        .Patch = SDMMC_VERSION_PATCH,
    };

    return ( version );
}


/**
 * \brief Fills a configuration structure with safe default values (SDMMC_PERIPH_1, POLL mode, 1-bit
 *        bus, default speed, no pins, no callbacks).
 *
 * \param sdmmcConfig [out] : Pointer to the configuration structure.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR for an invalid parameter.
 */
sdmmc_RequestState_t Sdmmc_Get_DefaultConfig( sdmmc_Config_t * const sdmmcConfig )
{
    sdmmc_RequestState_t retState = SDMMC_REQUEST_ERROR;

    if( SDMMC_NULL_PTR != sdmmcConfig )
    {
        sdmmcConfig->PeriphId      = SDMMC_PERIPH_1;
        sdmmcConfig->XferMode      = SDMMC_XFER_MODE_POLL;
        sdmmcConfig->MaxBusWidth   = SDMMC_BUS_WIDTH_1;
        sdmmcConfig->MaxClkFreq    = SDMMC_DEFAULT_SPEED_CLK_FREQ_HZ;
        sdmmcConfig->MaxSpeedMode  = SDMMC_SPEED_MODE_DEFAULT;
        sdmmcConfig->IrqPriority   = 0u;
        sdmmcConfig->ClkPin        = SDMMC_CK_PIN_UNUSED;
        sdmmcConfig->CmdPin        = SDMMC_CMD_PIN_UNUSED;
        for( sdmmc_DataLine_t idx = 0u; SDMMC_DATA_LINE_CNT > idx; idx++ )
        {
            sdmmcConfig->DataPin[idx] = SDMMC_DATA_PIN_UNUSED;
        }
        for( uint32_t idx = 0u; SDMMC_DIR_PIN_ITEM_CNT > idx; idx++ )
        {
            sdmmcConfig->DirPin[idx] = SDMMC_DIR_PIN_UNUSED;
        }
        sdmmcConfig->DetectPort            = GPIO_PORT_CNT;
        sdmmcConfig->DetectPin             = GPIO_PIN_ID_CNT;
        sdmmcConfig->XferCompleteCallback  = SDMMC_NULL_PTR;
        sdmmcConfig->XferErrorCallback     = SDMMC_NULL_PTR;
        sdmmcConfig->CardDetectCallback    = SDMMC_NULL_PTR;
        sdmmcConfig->PowerCallback         = SDMMC_NULL_PTR;
        sdmmcConfig->VoltageSwitchCallback = SDMMC_NULL_PTR;
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Initializes one SDMMC instance: the peripheral clock, the pins, the interrupt priority and
 *        the host registers (identification clock, 1-bit bus). The card is left SDMMC_CARD_ABSENT
 *        (or SDMMC_CARD_PRESENT when a detect pin is wired and reports an inserted card); use
 *        Sdmmc_Set_CardInit (AB#1870) to run the identification.
 *
 * \param sdmmcConfig [in] : Pointer to the configuration structure.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise (the instance is deinitialized).
 */
sdmmc_RequestState_t Sdmmc_Init( const sdmmc_Config_t * const sdmmcConfig )
{
    sdmmc_RequestState_t    retState = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t    *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;
    sdmmc_FlagState_t        initStarted = SDMMC_FLAG_INACTIVE;
    uint32_t                 clkDiv  = 0u;
    rcc_FreqHz_t             kernelClk = 0u;

    if( SDMMC_NULL_PTR != sdmmcConfig )
    {
        instanceState = SdmmcPriv_InstanceOfPeriph( sdmmcConfig->PeriphId, &instance );
    }
    else
    {
        /* Invalid parameter, instanceState stays SDMMC_REQUEST_ERROR */
    }

    if( ( SDMMC_NULL_PTR != sdmmcConfig )                                                           &&
        ( SDMMC_REQUEST_OK == instanceState )                                                       &&
        ( SDMMC_CK_PIN_UNUSED  != sdmmcConfig->ClkPin )                                             &&
        ( SDMMC_CMD_PIN_UNUSED != sdmmcConfig->CmdPin )                                             &&
        ( SDMMC_BUS_WIDTH_CNT  > sdmmcConfig->MaxBusWidth )                                         &&
        ( 0u                   != sdmmcConfig->MaxClkFreq )                                            )
    {
        sdmmc_RequestState_t stepsState = SDMMC_REQUEST_OK;

        instance->Config      = *sdmmcConfig;
        instance->Initialized = SDMMC_FUNCTION_ACTIVE;
        instance->CardState   = SDMMC_CARD_ABSENT;
        instance->CardType    = SDMMC_CARD_UNKNOWN;
        instance->XferState   = SDMMC_XFER_STATE_IDLE;
        instance->XferError   = 0u;
        initStarted            = SDMMC_FLAG_ACTIVE;

        const rcc_PeriphId_t       kernelClkPeriph = sdmmc_KernelClkPeriph[ sdmmcConfig->PeriphId ];
        const rcc_RequestState_t   clkActiveState  = Rcc_Set_PeriphActive( kernelClkPeriph );
        const nvic_RequestState_t  irqPrioState    = Nvic_Set_PeriphIrq_Prio( sdmmc_IrqLine[ sdmmcConfig->PeriphId ],
                                                                              sdmmcConfig->IrqPriority );
        const sdmmc_RequestState_t clkPinState     = Sdmmc_InitClkGpio( sdmmcConfig->ClkPin );
        const sdmmc_RequestState_t cmdPinState     = Sdmmc_InitCmdGpio( sdmmcConfig->CmdPin );

        if( RCC_REQUEST_OK != clkActiveState )
        {
            stepsState = SDMMC_REQUEST_ERROR;
        }
        else
        {
            /* Peripheral clock active, no action required */
        }
        if( NVIC_REQUEST_OK != irqPrioState )
        {
            stepsState = SDMMC_REQUEST_ERROR;
        }
        else
        {
            /* Interrupt priority set, no action required */
        }

        if( SDMMC_REQUEST_OK != clkPinState )
        {
            stepsState = SDMMC_REQUEST_ERROR;
        }
        else
        {
            /* Clock pin configured, no action required */
        }
        if( SDMMC_REQUEST_OK != cmdPinState )
        {
            stepsState = SDMMC_REQUEST_ERROR;
        }
        else
        {
            /* Command pin configured, no action required */
        }
        for( sdmmc_DataLine_t idx = 0u; SDMMC_DATA_LINE_CNT > idx; idx++ )
        {
            if( SDMMC_DATA_PIN_UNUSED != sdmmcConfig->DataPin[idx] )
            {
                const sdmmc_RequestState_t dataPinState = Sdmmc_InitDataGpio( sdmmcConfig->DataPin[idx] );

                if( SDMMC_REQUEST_OK != dataPinState )
                {
                    stepsState = SDMMC_REQUEST_ERROR;
                }
                else
                {
                    /* Data pin configured, no action required */
                }
            }
            else
            {
                /* Data pin not needed at this bus width, no action required */
            }
        }
        for( uint32_t idx = 0u; SDMMC_DIR_PIN_ITEM_CNT > idx; idx++ )
        {
            if( SDMMC_DIR_PIN_UNUSED != sdmmcConfig->DirPin[idx] )
            {
                const sdmmc_RequestState_t dirPinState = Sdmmc_InitDirGpio( sdmmcConfig->DirPin[idx] );

                if( SDMMC_REQUEST_OK != dirPinState )
                {
                    stepsState = SDMMC_REQUEST_ERROR;
                }
                else
                {
                    /* Direction pin configured, no action required */
                }
            }
            else
            {
                /* No voltage-level translator on this board, no action required */
            }
        }

        const rcc_RequestState_t kernelClkState = Rcc_Get_PeriphClk( kernelClkPeriph, &kernelClk );

        if( RCC_REQUEST_OK != kernelClkState )
        {
            /* Kernel clock frequency could not be read */
            stepsState = SDMMC_REQUEST_ERROR;
        }
        else if( 0u == kernelClk )
        {
            /* Kernel clock source not running (eg. PLL stopped, AB#2242) - the instance cannot work without it */
            stepsState = SDMMC_REQUEST_ERROR;
        }
        else
        {
            /* Kernel clock running, no action required */
        }

        retState = stepsState;
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    if( SDMMC_REQUEST_OK == retState )
    {
        uint32_t clkcrValue   = 0u;
        uint32_t powerReadBack = 0u;
        uint32_t clkcrReadBack = 0u;

        (void)SdmmcPriv_ClkDivOfFreq( kernelClk, SDMMC_IDENT_CLK_FREQ_HZ, &clkDiv );
        clkcrValue = ( clkDiv | ( SDMMC_WIDBUS_1BIT << SDMMC_CLKCR_WIDBUS_SHIFT ) );

        Sdmmc_Set_RegVal( sdmmcConfig->PeriphId, SDMMC_REG_POWER, SDMMC_POWER_PWRCTRL_Msk, SDMMC_PWRCTRL_OFF );
        Sdmmc_Set_RegVal( sdmmcConfig->PeriphId,
                          SDMMC_REG_CLKCR,
                          ( SDMMC_CLKCR_CLKDIV_Msk | SDMMC_CLKCR_WIDBUS_Msk ),
                          clkcrValue );

        powerReadBack = Sdmmc_Get_RegVal( sdmmcConfig->PeriphId, SDMMC_REG_POWER, SDMMC_POWER_PWRCTRL_Msk );
        clkcrReadBack = Sdmmc_Get_RegVal( sdmmcConfig->PeriphId,
                                          SDMMC_REG_CLKCR,
                                          ( SDMMC_CLKCR_CLKDIV_Msk | SDMMC_CLKCR_WIDBUS_Msk ) );

        if( ( SDMMC_PWRCTRL_OFF != powerReadBack ) ||
            ( clkcrValue        != clkcrReadBack )     )
        {
            retState = SDMMC_REQUEST_ERROR;
        }
        else
        {
            instance->BusWidth = SDMMC_BUS_WIDTH_1;
            instance->SpeedMode = SDMMC_SPEED_MODE_DEFAULT;
            if( 0u != clkDiv )
            {
                instance->ClkFreq = ( kernelClk / ( SDMMC_CLKDIV_FORMULA_FACTOR * clkDiv ) );
            }
            else
            {
                instance->ClkFreq = kernelClk;
            }

            if( GPIO_PORT_CNT != sdmmcConfig->DetectPort )
            {
                const sdmmc_RequestState_t detectPinState = Sdmmc_InitDetectGpio( sdmmcConfig->DetectPort,
                                                                                  sdmmcConfig->DetectPin );

                if( SDMMC_REQUEST_OK != detectPinState )
                {
                    retState = SDMMC_REQUEST_ERROR;
                }
                else
                {
                    /* Detect pin configured, no action required */
                }
            }
            else
            {
                /* No card detect pin wired, the application reports the insertion, no action required */
            }
        }
    }
    else
    {
        /* Nothing more to do before the instance is initialized, no action required */
    }

    if( ( SDMMC_REQUEST_OK != retState ) &&
        ( SDMMC_FLAG_ACTIVE == initStarted )   )
    {
        /* A step failed after the instance was marked active: roll back cleanly (power off, clock
         * disabled) instead of leaving a half-configured instance reporting SDMMC_REQUEST_ERROR */
        (void)Sdmmc_Deinit( sdmmcConfig->PeriphId );
    }
    else
    {
        /* Nothing to roll back, no action required */
    }

    return ( retState );
}


/**
 * \brief Deinitializes one SDMMC instance: powers the card off and disables the peripheral clock.
 *
 * \param periphId [in] : Instance identification.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR for an invalid or uninitialized instance.
 */
sdmmc_RequestState_t Sdmmc_Deinit( sdmmc_PeriphId_t periphId )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                             )
    {
        Sdmmc_Set_RegVal( periphId, SDMMC_REG_POWER, SDMMC_POWER_PWRCTRL_Msk, SDMMC_PWRCTRL_OFF );
        (void)Rcc_Set_PeriphInactive( sdmmc_KernelClkPeriph[periphId] );
        instance->Initialized = SDMMC_FUNCTION_INACTIVE;
        instance->CardState   = SDMMC_CARD_ABSENT;
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid or uninitialized instance, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Serves the POLL mode transfers. In this version every block transfer is executed
 *        synchronously by Sdmmc_Set_BlockRead / Sdmmc_Set_BlockWrite (AB#1871), so there is nothing
 *        left for Sdmmc_Task to serve; it is kept for the interface compatibility with the other
 *        transfer modes and with the application call site.
 */
void Sdmmc_Task( void )
{
    /* No action required, see the function brief */
    return;
}


/**
 * \brief Switches the card supply on (through the board callback, the module does not drive a
 *        regulator itself) and starts the SDMMC power-up sequence (POWER register).
 *
 * \param periphId [in] : Instance identification.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR for an invalid or uninitialized instance.
 */
sdmmc_RequestState_t Sdmmc_Set_PowerActive( sdmmc_PeriphId_t periphId )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                             )
    {
        if( SDMMC_NULL_PTR != instance->Config.PowerCallback )
        {
            instance->Config.PowerCallback( periphId, SDMMC_FUNCTION_ACTIVE );
        }
        else
        {
            /* The board has no power callback (always-on supply), no action required */
        }
        Sdmmc_Set_RegVal( periphId, SDMMC_REG_POWER, SDMMC_POWER_PWRCTRL_Msk, SDMMC_PWRCTRL_ON );
        instance->CardState = SDMMC_CARD_PRESENT;
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid or uninitialized instance, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Switches the card supply off and stops the SDMMC_CK clock (POWER register).
 *
 * \param periphId [in] : Instance identification.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR for an invalid or uninitialized instance.
 */
sdmmc_RequestState_t Sdmmc_Set_PowerInactive( sdmmc_PeriphId_t periphId )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                             )
    {
        Sdmmc_Set_RegVal( periphId, SDMMC_REG_POWER, SDMMC_POWER_PWRCTRL_Msk, SDMMC_PWRCTRL_OFF );
        if( SDMMC_NULL_PTR != instance->Config.PowerCallback )
        {
            instance->Config.PowerCallback( periphId, SDMMC_FUNCTION_INACTIVE );
        }
        else
        {
            /* The board has no power callback, no action required */
        }
        instance->CardState = SDMMC_CARD_ABSENT;
        instance->CardType  = SDMMC_CARD_UNKNOWN;
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid or uninitialized instance, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Sets the data bus width, bounded by the configured MaxBusWidth.
 *
 * \param periphId  [in] : Instance identification.
 * \param busWidth  [in] : Requested bus width.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Set_BusWidth( sdmmc_PeriphId_t periphId, sdmmc_BusWidth_t busWidth )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                        &&
        ( SDMMC_BUS_WIDTH_CNT   > busWidth )                                      &&
        ( busWidth              <= instance->Config.MaxBusWidth )                    )
    {
        Sdmmc_Set_RegVal( periphId,
                          SDMMC_REG_CLKCR,
                          SDMMC_CLKCR_WIDBUS_Msk,
                          ( SdmmcPriv_WidBusOfBusWidth( busWidth ) << SDMMC_CLKCR_WIDBUS_SHIFT ) );
        instance->BusWidth = busWidth;
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads the data bus width currently configured.
 *
 * \param periphId [in]  : Instance identification.
 * \param busWidth [out] : Pointer receiving the bus width.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Get_BusWidth( sdmmc_PeriphId_t periphId, sdmmc_BusWidth_t * const busWidth )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                        &&
        ( SDMMC_NULL_PTR        != busWidth )                                        )
    {
        *busWidth = instance->BusWidth;
        retState  = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Sets the bus clock, bounded by the configured MaxClkFreq, and reads it back.
 *
 * \param periphId [in] : Instance identification.
 * \param clkFreq  [in] : Requested bus clock (Hz).
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Set_ClkFreq( sdmmc_PeriphId_t periphId, sdmmc_Frequency_Hz_t clkFreq )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;
    rcc_FreqHz_t           kernelClk = 0u;
    uint32_t                clkDiv  = 0u;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );

    rcc_RequestState_t    rccState = RCC_REQUEST_ERROR;
    sdmmc_RequestState_t  divState = SDMMC_REQUEST_ERROR;

    if( ( SDMMC_REQUEST_OK  == instanceState )            &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )    )
    {
        rccState = Rcc_Get_PeriphClk( sdmmc_KernelClkPeriph[periphId], &kernelClk );
        divState = SdmmcPriv_ClkDivOfFreq( kernelClk, clkFreq, &clkDiv );
    }
    else
    {
        /* Invalid or uninitialized instance, rccState / divState stay SDMMC_REQUEST_ERROR */
    }

    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                        &&
        ( 0u                    != clkFreq )                                      &&
        ( clkFreq               <= instance->Config.MaxClkFreq )                  &&
        ( RCC_REQUEST_OK        == rccState )                                     &&
        ( SDMMC_REQUEST_OK      == divState )                                        )
    {
        Sdmmc_Set_RegVal( periphId, SDMMC_REG_CLKCR, SDMMC_CLKCR_CLKDIV_Msk, clkDiv );
        if( 0u != clkDiv )
        {
            instance->ClkFreq = ( kernelClk / ( SDMMC_CLKDIV_FORMULA_FACTOR * clkDiv ) );
        }
        else
        {
            instance->ClkFreq = kernelClk;
        }
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads the bus clock actually achieved by the current CLKDIV setting.
 *
 * \param periphId [in]  : Instance identification.
 * \param clkFreq  [out] : Pointer receiving the clock (Hz).
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Get_ClkFreq( sdmmc_PeriphId_t periphId, sdmmc_Frequency_Hz_t * const clkFreq )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                        &&
        ( SDMMC_NULL_PTR        != clkFreq )                                         )
    {
        *clkFreq = instance->ClkFreq;
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Sets the speed mode. SDMMC_SPEED_MODE_SDR50 / SDR104 / DDR50 / HS200 need the sampling
 *        tuning of a delay block that does not exist on classic STM32H7 (see the README) and are
 *        always rejected; the module stays in the default / high speed modes, per the master README.
 *
 * \param periphId  [in] : Instance identification.
 * \param speedMode [in] : Requested speed mode.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise (including the modes that need
 *         tuning, which this family can never provide).
 */
sdmmc_RequestState_t Sdmmc_Set_SpeedMode( sdmmc_PeriphId_t periphId, sdmmc_SpeedMode_t speedMode )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );
    sdmmc_FlagState_t needsTuning = SdmmcPriv_SpeedModeNeedsTuning( speedMode );

    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                        &&
        ( speedMode             <= instance->Config.MaxSpeedMode )                &&
        ( SDMMC_FLAG_INACTIVE   == needsTuning )                                      )
    {
        if( SDMMC_SPEED_MODE_HIGH == speedMode )
        {
            Sdmmc_Set_RegVal( periphId, SDMMC_REG_CLKCR, SDMMC_CLKCR_BUSSPEED_Msk, SDMMC_CLKCR_BUSSPEED_Msk );
        }
        else
        {
            Sdmmc_Set_RegVal( periphId, SDMMC_REG_CLKCR, SDMMC_CLKCR_BUSSPEED_Msk, 0u );
        }
        instance->SpeedMode = speedMode;
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter or a mode that needs tuning, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads the speed mode currently configured.
 *
 * \param periphId  [in]  : Instance identification.
 * \param speedMode [out] : Pointer receiving the speed mode.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Get_SpeedMode( sdmmc_PeriphId_t periphId, sdmmc_SpeedMode_t * const speedMode )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                        &&
        ( SDMMC_NULL_PTR        != speedMode )                                       )
    {
        *speedMode = instance->SpeedMode;
        retState   = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Runs the sampling tuning procedure of the delay block. Not implemented: classic STM32H7
 *        has no DLYB peripheral at all (see the README), so this family always rejects the request.
 *
 * \param periphId [in] : Instance identification (not used).
 *
 * \return Always SDMMC_REQUEST_ERROR.
 */
sdmmc_RequestState_t Sdmmc_Set_Tuning( sdmmc_PeriphId_t periphId )
{
    (void)periphId;

    return ( SDMMC_REQUEST_ERROR );
}


/**
 * \brief Sends a raw command and waits for its end; the response (if any) is read with
 *        Sdmmc_Get_Response.
 *
 * \param periphId [in] : Instance identification.
 * \param command  [in] : Command to send.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Set_Command( sdmmc_PeriphId_t periphId, const sdmmc_Command_t * const command )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                        &&
        ( SDMMC_NULL_PTR        != command )                                      &&
        ( SDMMC_RESPONSE_CNT    > command->Response )                                )
    {
        retState = SdmmcPriv_SendCommand( periphId, command, SDMMC_NULL_PTR );
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads the response of the last command sent with Sdmmc_Set_Command.
 *
 * \param periphId [in]  : Instance identification.
 * \param response [out] : Pointer receiving the four response words.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Get_Response( sdmmc_PeriphId_t periphId, sdmmc_Response_t * const response )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                        &&
        ( SDMMC_NULL_PTR        != response )                                        )
    {
        for( uint32_t wordIdx = 0u; ( SDMMC_CARD_INFO_WORD_CNT > wordIdx ) ; wordIdx++ )
        {
            response->Resp[wordIdx] = Sdmmc_Get_RegVal( periphId, sdmmc_RespReg[wordIdx], SDMMC_REG_MASK_ALL );
        }
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Runs the SD / eMMC card identification sequence (SD 6.0 / eMMC 5.1): CMD0, CMD8 (SD v2
 *        detection), ACMD41 (SD) or CMD1 (eMMC, tried when CMD8 gets no response), CMD2 (CID), CMD3
 *        (relative address), CMD9 (CSD, capacity), CMD7 (select card) and, for a SD card, ACMD6
 *        (4-bit bus). The fastest speed mode reachable without tuning is selected (default or high
 *        speed, bounded by MaxSpeedMode) - classic STM32H7 has no DLYB, see the README.
 *
 * \param periphId [in] : Instance identification.
 *
 * \return SDMMC_REQUEST_OK when the card ends in SDMMC_CARD_READY, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Set_CardInit( sdmmc_PeriphId_t periphId )
{
    sdmmc_RequestState_t    retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t    *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;
    sdmmc_Response_t         response = { .Resp = { 0u, 0u, 0u, 0u } };
    sdmmc_FlagState_t        isSdCard = SDMMC_FLAG_ACTIVE;
    sdmmc_FlagState_t        opReady  = SDMMC_FLAG_INACTIVE;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                        &&
        ( SDMMC_CARD_ABSENT     != instance->CardState )                              )
    {
        sdmmc_Command_t cmd0 = { .Index = SDMMC_CMD_GO_IDLE_STATE, .Argument = 0u, .Response = SDMMC_RESPONSE_NONE };
        (void)SdmmcPriv_SendCommand( periphId, &cmd0, SDMMC_NULL_PTR );

        sdmmc_Command_t cmd8 = { .Index = SDMMC_CMD_SEND_IF_COND, .Argument = SDMMC_CMD8_CHECK_PATTERN_ARG,
                                  .Response = SDMMC_RESPONSE_SHORT };
        sdmmc_RequestState_t cmd8State = SdmmcPriv_SendCommand( periphId, &cmd8, &response );
        sdmmc_FlagState_t     isSdV2   = SDMMC_FLAG_INACTIVE;

        if( SDMMC_REQUEST_OK == cmd8State )
        {
            isSdV2 = SDMMC_FLAG_ACTIVE;
        }
        else
        {
            /* No CMD8 answer: SD v1, eMMC or no card, isSdV2 stays inactive */
        }

        /* SD v1 has no CMD8 at all (SD Physical Layer spec 1.xx predates it); probe with ACMD41
         * without the HCS bit instead of assuming "no CMD8 answer" means "not a SD card" (eMMC has no
         * APP_CMD prefix at all, so a card that answers CMD55 is some SD card, v1 or v2) */
        sdmmc_RequestState_t appCmdProbeState = SdmmcPriv_SendAppCmdPrefix( periphId, 0u );
        sdmmc_RequestState_t acmd41ProbeState = SDMMC_REQUEST_ERROR;

        if( SDMMC_REQUEST_OK == appCmdProbeState )
        {
            sdmmc_Command_t acmd41Probe = { .Index = SDMMC_ACMD_SD_SEND_OP_COND,
                                             .Argument = SDMMC_ACMD41_ARG_VOLTAGE_ONLY,
                                             .Response = SDMMC_RESPONSE_SHORT_NO_CRC };
            acmd41ProbeState = SdmmcPriv_SendCommand( periphId, &acmd41Probe, &response );
        }
        else
        {
            /* The card did not even answer CMD55 (APP_CMD), it has no SD application command set */
        }

        isSdCard = SdmmcPriv_IsSdCard( cmd8State, acmd41ProbeState );

        if( SDMMC_FLAG_ACTIVE == isSdCard )
        {
            sdmmc_CommandArgument_t acmd41Arg = SDMMC_ACMD41_ARG_VOLTAGE_ONLY;

            if( SDMMC_FLAG_ACTIVE == isSdV2 )
            {
                acmd41Arg = SDMMC_ACMD41_ARG_HCS_VOLTAGE;
            }
            else
            {
                /* SD v1: no HCS bit */
            }

            for( uint32_t idx = 0u;
                 ( SDMMC_IDENT_BUSY_POLL_CNT > idx ) &&
                 ( SDMMC_FLAG_INACTIVE   == opReady ) ;
                 idx++ )
            {
                sdmmc_Command_t acmd41 = { .Index = SDMMC_ACMD_SD_SEND_OP_COND,
                                            .Argument = acmd41Arg,
                                            .Response = SDMMC_RESPONSE_SHORT_NO_CRC };
                sdmmc_RequestState_t acmd41State = SDMMC_REQUEST_ERROR;

                (void)SdmmcPriv_SendAppCmdPrefix( periphId, 0u );
                acmd41State = SdmmcPriv_SendCommand( periphId, &acmd41, &response );
                if( ( SDMMC_REQUEST_OK == acmd41State ) &&
                    ( 0u != ( response.Resp[0] & SDMMC_OCR_BUSY_DONE_BIT ) )                           )
                {
                    opReady = SDMMC_FLAG_ACTIVE;
                    if( SDMMC_FLAG_INACTIVE == isSdV2 )
                    {
                        /* SD v1 has no CCS / high capacity concept, always byte addressed SDSC */
                        instance->CardType = SDMMC_CARD_SD_V1;
                    }
                    else if( 0u != ( response.Resp[0] & SDMMC_OCR_CCS_BIT ) )
                    {
                        instance->CardType = SDMMC_CARD_SDHC_SDXC;
                    }
                    else
                    {
                        instance->CardType = SDMMC_CARD_SD_V2;
                    }
                }
                else
                {
                    /* Card still busy, retry (bounded by SDMMC_IDENT_BUSY_POLL_CNT) */
                }
            }
        }
        else
        {
            for( uint32_t idx = 0u;
                 ( SDMMC_IDENT_BUSY_POLL_CNT > idx ) &&
                 ( SDMMC_FLAG_INACTIVE   == opReady ) ;
                 idx++ )
            {
                sdmmc_Command_t cmd1 = { .Index = SDMMC_CMD_SEND_OP_COND, .Argument = SDMMC_CMD1_ARG_SECTOR_MODE,
                                          .Response = SDMMC_RESPONSE_SHORT_NO_CRC };
                sdmmc_RequestState_t cmd1State = SdmmcPriv_SendCommand( periphId, &cmd1, &response );

                if( ( SDMMC_REQUEST_OK == cmd1State ) &&
                    ( 0u != ( response.Resp[0] & SDMMC_OCR_BUSY_DONE_BIT ) )                        )
                {
                    opReady = SDMMC_FLAG_ACTIVE;
                    instance->CardType = SDMMC_CARD_EMMC;
                }
                else
                {
                    /* Card still busy, retry (bounded by SDMMC_IDENT_BUSY_POLL_CNT) */
                }
            }
        }

        if( SDMMC_FLAG_ACTIVE == opReady )
        {
            sdmmc_Command_t cmd2 = { .Index = SDMMC_CMD_ALL_SEND_CID, .Argument = 0u,
                                      .Response = SDMMC_RESPONSE_LONG };
            (void)SdmmcPriv_SendCommand( periphId, &cmd2, &response );
            for( uint32_t wordIdx = 0u; ( SDMMC_CARD_INFO_WORD_CNT > wordIdx ) ; wordIdx++ )
            {
                instance->Cid[wordIdx] = response.Resp[wordIdx];
            }

            sdmmc_Command_t cmd3 = { .Index    = SDMMC_CMD_SEND_RELATIVE_ADDR,
                                     .Argument = 0u,
                                     .Response = SDMMC_RESPONSE_SHORT_NO_CRC };

            if( SDMMC_FLAG_ACTIVE == isSdCard )
            {
                /* A SD card generates its own RCA, the argument stays 0 */
            }
            else
            {
                cmd3.Argument = ( (sdmmc_CommandArgument_t)SDMMC_IDENT_RCA << SDMMC_ARG_RCA_SHIFT );
            }
            (void)SdmmcPriv_SendCommand( periphId, &cmd3, &response );
            /* A SD card generates its own RCA (R6 response, upper 16 bits of Resp[0]); an eMMC device
             * uses the RCA the host assigned in the CMD3 argument above (SDMMC_IDENT_RCA) */
            instance->RelativeAddr = SdmmcPriv_RelativeAddrOfCmd3Resp( isSdCard, response.Resp[0] );

            sdmmc_Command_t cmd9 = { .Index = SDMMC_CMD_SEND_CSD,
                                      .Argument = ( (uint32_t)instance->RelativeAddr << SDMMC_ARG_RCA_SHIFT ),
                                      .Response = SDMMC_RESPONSE_LONG };
            (void)SdmmcPriv_SendCommand( periphId, &cmd9, &response );
            for( uint32_t wordIdx = 0u; ( SDMMC_CARD_INFO_WORD_CNT > wordIdx ) ; wordIdx++ )
            {
                instance->Csd[wordIdx] = response.Resp[wordIdx];
            }

            if( SDMMC_CARD_SDHC_SDXC == instance->CardType )
            {
                instance->BlockCnt = SdmmcPriv_BlockCntOfCsdSdhc( instance->Csd );
            }
            else
            {
                instance->BlockCnt = SdmmcPriv_BlockCntOfCsdSdsc( instance->Csd );
            }

            sdmmc_Command_t cmd7 = { .Index = SDMMC_CMD_SELECT_CARD,
                                      .Argument = ( (uint32_t)instance->RelativeAddr << SDMMC_ARG_RCA_SHIFT ),
                                      .Response = SDMMC_RESPONSE_SHORT };
            (void)SdmmcPriv_SendCommandWaitBusy( periphId, &cmd7, &response );

            if( ( SDMMC_FLAG_ACTIVE     == isSdCard )                              &&
                ( SDMMC_BUS_WIDTH_4     <= instance->Config.MaxBusWidth )              )
            {
                (void)SdmmcPriv_SendAppCmdPrefix( periphId, instance->RelativeAddr );
                sdmmc_Command_t acmd6 = { .Index = SDMMC_ACMD_SET_BUS_WIDTH, .Argument = SDMMC_ACMD6_ARG_BUS_WIDTH_4,
                                           .Response = SDMMC_RESPONSE_SHORT_NO_CRC };
                (void)SdmmcPriv_SendCommand( periphId, &acmd6, &response );
                (void)Sdmmc_Set_BusWidth( periphId, SDMMC_BUS_WIDTH_4 );
            }
            else
            {
                /* eMMC wide bus switch needs CMD6 SWITCH (EXT_CSD), not part of this version */
            }

            /* The card must agree to high speed (CMD6 SWITCH_FUNC) before the host clock is ever
             * raised above the default speed limit (25 MHz) - raising it unconditionally could run
             * the card out of its guaranteed timing. eMMC CMD6 (SWITCH, EXT_CSD) is not implemented in
             * this version (see the bus width branch above), so eMMC never leaves default speed here. */
            sdmmc_FlagState_t highSpeedAgreed = SDMMC_FLAG_INACTIVE;

            if( ( SDMMC_FLAG_ACTIVE        == isSdCard )                               &&
                ( SDMMC_SPEED_MODE_DEFAULT < instance->Config.MaxSpeedMode )               )
            {
                sdmmc_Command_t      cmd6      = { .Index    = SDMMC_CMD_SWITCH_FUNC,
                                                   .Argument = SDMMC_CMD6_ARG_SD_HIGH_SPEED,
                                                   .Response = SDMMC_RESPONSE_SHORT };
                sdmmc_RequestState_t cmd6State = SdmmcPriv_SendCommand( periphId, &cmd6, SDMMC_NULL_PTR );

                if( SDMMC_REQUEST_OK == cmd6State )
                {
                    highSpeedAgreed = SDMMC_FLAG_ACTIVE;
                }
                else
                {
                    /* The card did not accept the switch, stay at default speed */
                }
            }
            else
            {
                /* eMMC, or the application never asked for more than default speed */
            }

            sdmmc_Frequency_Hz_t targetClk = instance->Config.MaxClkFreq;
            if( ( SDMMC_FLAG_ACTIVE          != highSpeedAgreed )               &&
                ( SDMMC_DEFAULT_SPEED_CLK_FREQ_HZ < targetClk )                    )
            {
                targetClk = SDMMC_DEFAULT_SPEED_CLK_FREQ_HZ;
            }
            else
            {
                /* High speed was agreed, or the target clock already fits the default speed limit */
            }

            (void)Sdmmc_Set_ClkFreq( periphId, targetClk );
            if( SDMMC_FLAG_ACTIVE == highSpeedAgreed )
            {
                (void)Sdmmc_Set_SpeedMode( periphId, SDMMC_SPEED_MODE_HIGH );
            }
            else
            {
                /* Default speed only, no action required */
            }

            instance->CardState = SDMMC_CARD_READY;
            retState = SDMMC_REQUEST_OK;
        }
        else
        {
            instance->CardState = SDMMC_CARD_ERROR;
            retState = SDMMC_REQUEST_ERROR;
        }
    }
    else
    {
        /* Invalid or uninitialized instance, or no card present, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads the card state.
 *
 * \param periphId  [in]  : Instance identification.
 * \param cardState [out] : Pointer receiving the card state.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Get_CardState( sdmmc_PeriphId_t periphId, sdmmc_CardState_t * const cardState )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                        &&
        ( SDMMC_NULL_PTR        != cardState )                                       )
    {
        *cardState = instance->CardState;
        retState   = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads the identification and capacity information of the card in the SDMMC_CARD_READY state.
 *
 * \param periphId [in]  : Instance identification.
 * \param cardInfo [out] : Pointer receiving the card information.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise (including a card not READY).
 */
sdmmc_RequestState_t Sdmmc_Get_CardInfo( sdmmc_PeriphId_t periphId, sdmmc_CardInfo_t * const cardInfo )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                        &&
        ( SDMMC_CARD_READY      == instance->CardState )                          &&
        ( SDMMC_NULL_PTR        != cardInfo )                                        )
    {
        cardInfo->CardType      = instance->CardType;
        cardInfo->BlockCnt      = instance->BlockCnt;
        cardInfo->RelativeAddr  = instance->RelativeAddr;
        cardInfo->BusWidth      = instance->BusWidth;
        cardInfo->SpeedMode     = instance->SpeedMode;
        cardInfo->WriteProtected = SDMMC_FLAG_INACTIVE;
        for( uint32_t wordIdx = 0u; ( SDMMC_CARD_INFO_WORD_CNT > wordIdx ) ; wordIdx++ )
        {
            cardInfo->Cid[wordIdx] = instance->Cid[wordIdx];
            cardInfo->Csd[wordIdx] = instance->Csd[wordIdx];
        }
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter or card not ready, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads blockCnt blocks starting at startBlock into buffer, through the internal DMA (IDMA)
 *        of the SDMMC. Executes synchronously in this version (see Sdmmc_Task); buffer must be word
 *        aligned and, when the line has the D-cache enabled, in a non-cacheable region (no Cache
 *        module exists for STM32H7 in this checkout, see SdmmcPriv_StartDataXfer).
 *
 * \param periphId   [in]  : Instance identification.
 * \param startBlock [in]  : First block to read.
 * \param blockCnt   [in]  : Number of blocks to read.
 * \param buffer     [out] : Destination buffer, SDMMC_BLOCK_SIZE_BYTE * blockCnt bytes, word aligned.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Set_BlockRead( sdmmc_PeriphId_t periphId,
                                          sdmmc_BlockNo_t startBlock,
                                          sdmmc_BlockCnt_t blockCnt,
                                          sdmmc_Data_t * const buffer )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;
    uint32_t                bufAddr = (uint32_t)buffer;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_CARD_READY      == instance->CardState )                          &&
        ( SDMMC_NULL_PTR        != buffer )                                       &&
        ( 0u                    != blockCnt )                                     &&
        ( SDMMC_BLOCK_CNT_MAX   >= blockCnt )                                     &&
        ( 0u                    == ( bufAddr % SDMMC_BUF_ALIGN_BYTES ) )                             &&
        ( ( startBlock + blockCnt ) <= instance->BlockCnt )                           )
    {
        instance->XferState = SDMMC_XFER_STATE_BUSY;
        instance->XferDir   = SDMMC_XFER_DIR_READ;

        sdmmc_FlagState_t isMultiBlock = SDMMC_FLAG_INACTIVE;
        uint8_t readCmdIndex = SDMMC_CMD_READ_MULTIPLE_BLOCK;
        if( 1u == blockCnt )
        {
            readCmdIndex = SDMMC_CMD_READ_SINGLE_BLOCK;
        }
        else
        {
            isMultiBlock = SDMMC_FLAG_ACTIVE;
        }

        SdmmcPriv_StartDataXfer( periphId, bufAddr, blockCnt, SDMMC_XFER_DIR_READ );

        sdmmc_Command_t cmdRead =
        {
            .Index    = readCmdIndex,
            .Argument = SdmmcPriv_BlockCmdArgOfBlockNo( instance->CardType, startBlock ),
            .Response = SDMMC_RESPONSE_SHORT,
        };
        (void)SdmmcPriv_SendCommand( periphId, &cmdRead, SDMMC_NULL_PTR );

        instance->XferError = SdmmcPriv_WaitDataXferEnd( periphId );

        if( SDMMC_FLAG_ACTIVE == isMultiBlock )
        {
            /* A multiple block transfer never ends by itself, CMD12 is mandatory (SD / eMMC spec,
             * "STOP_TRANSMISSION") regardless of the data error above, to bring the card back to the
             * transfer state */
            sdmmc_Command_t      cmd12      = { .Index    = SDMMC_CMD_STOP_TRANSMISSION,
                                                .Argument = 0u,
                                                .Response = SDMMC_RESPONSE_SHORT };
            sdmmc_RequestState_t cmd12State = SdmmcPriv_SendCommandWaitBusy( periphId, &cmd12, SDMMC_NULL_PTR );

            if( SDMMC_REQUEST_OK != cmd12State )
            {
                instance->XferError |= SDMMC_XFER_ERROR_CMD_TIMEOUT;
            }
            else
            {
                /* Stop acknowledged, no action required */
            }
        }
        else
        {
            /* Single block read needs no stop command */
        }

        if( 0u == instance->XferError )
        {
            instance->XferState = SDMMC_XFER_STATE_IDLE;
            if( SDMMC_NULL_PTR != instance->Config.XferCompleteCallback )
            {
                instance->Config.XferCompleteCallback( periphId );
            }
            else
            {
                /* No callback configured, no action required */
            }
            retState = SDMMC_REQUEST_OK;
        }
        else
        {
            instance->XferState = SDMMC_XFER_STATE_ERROR;
            if( SDMMC_NULL_PTR != instance->Config.XferErrorCallback )
            {
                instance->Config.XferErrorCallback( periphId, instance->XferError );
            }
            else
            {
                /* No callback configured, no action required */
            }
            retState = SDMMC_REQUEST_ERROR;
        }
    }
    else
    {
        /* Invalid parameter or card not ready, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Writes blockCnt blocks starting at startBlock from buffer, through the internal DMA (IDMA)
 *        of the SDMMC, then waits for the card to leave the busy state (the data are in the card
 *        when this function returns SDMMC_REQUEST_OK). Executes synchronously in this version (see
 *        Sdmmc_Task); buffer must be word aligned and, when the line has the D-cache enabled, in a
 *        non-cacheable region (no Cache module exists for STM32H7 in this checkout, see
 *        SdmmcPriv_StartDataXfer).
 *
 * \param periphId   [in] : Instance identification.
 * \param startBlock [in] : First block to write.
 * \param blockCnt   [in] : Number of blocks to write.
 * \param buffer     [in] : Source buffer, SDMMC_BLOCK_SIZE_BYTE * blockCnt bytes, word aligned.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Set_BlockWrite( sdmmc_PeriphId_t periphId,
                                           sdmmc_BlockNo_t startBlock,
                                           sdmmc_BlockCnt_t blockCnt,
                                           const sdmmc_Data_t * const buffer )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;
    uint32_t                bufAddr = (uint32_t)buffer;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_CARD_READY      == instance->CardState )                          &&
        ( SDMMC_NULL_PTR        != buffer )                                       &&
        ( 0u                    != blockCnt )                                     &&
        ( SDMMC_BLOCK_CNT_MAX   >= blockCnt )                                     &&
        ( 0u                    == ( bufAddr % SDMMC_BUF_ALIGN_BYTES ) )                             &&
        ( ( startBlock + blockCnt ) <= instance->BlockCnt )                           )
    {
        instance->XferState = SDMMC_XFER_STATE_BUSY;
        instance->XferDir   = SDMMC_XFER_DIR_WRITE;

        sdmmc_FlagState_t isMultiBlock = SDMMC_FLAG_INACTIVE;
        uint8_t writeCmdIndex = SDMMC_CMD_WRITE_MULTIPLE_BLOCK;
        if( 1u == blockCnt )
        {
            writeCmdIndex = SDMMC_CMD_WRITE_SINGLE_BLOCK;
        }
        else
        {
            isMultiBlock = SDMMC_FLAG_ACTIVE;
        }

        sdmmc_Command_t cmdWrite =
        {
            .Index    = writeCmdIndex,
            .Argument = SdmmcPriv_BlockCmdArgOfBlockNo( instance->CardType, startBlock ),
            .Response = SDMMC_RESPONSE_SHORT,
        };
        (void)SdmmcPriv_SendCommand( periphId, &cmdWrite, SDMMC_NULL_PTR );
        SdmmcPriv_StartDataXfer( periphId, bufAddr, blockCnt, SDMMC_XFER_DIR_WRITE );

        instance->XferError = SdmmcPriv_WaitDataXferEnd( periphId );

        if( SDMMC_FLAG_ACTIVE == isMultiBlock )
        {
            /* Mandatory CMD12 after a multiple block write (SD / eMMC spec, "STOP_TRANSMISSION"),
             * also waits for the card to leave the busy (programming) state */
            sdmmc_Command_t      cmd12      = { .Index    = SDMMC_CMD_STOP_TRANSMISSION,
                                                .Argument = 0u,
                                                .Response = SDMMC_RESPONSE_SHORT };
            sdmmc_RequestState_t cmd12State = SdmmcPriv_SendCommandWaitBusy( periphId, &cmd12, SDMMC_NULL_PTR );

            if( SDMMC_REQUEST_OK != cmd12State )
            {
                instance->XferError |= SDMMC_XFER_ERROR_CMD_TIMEOUT;
            }
            else
            {
                /* Stop acknowledged, card no longer busy, no action required */
            }
        }
        else
        {
            /* Single block write: no CMD12 is sent, but the card still needs to finish programming
             * (D0 busy) before the data are guaranteed to be in the card, per this function's brief */
            sdmmc_RequestState_t busyState = SdmmcPriv_WaitCardBusyD0( periphId );

            if( SDMMC_REQUEST_OK != busyState )
            {
                instance->XferError |= SDMMC_XFER_ERROR_CMD_TIMEOUT;
            }
            else
            {
                /* Card no longer busy, no action required */
            }
        }

        if( 0u == instance->XferError )
        {
            instance->XferState = SDMMC_XFER_STATE_IDLE;
            if( SDMMC_NULL_PTR != instance->Config.XferCompleteCallback )
            {
                instance->Config.XferCompleteCallback( periphId );
            }
            else
            {
                /* No callback configured, no action required */
            }
            retState = SDMMC_REQUEST_OK;
        }
        else
        {
            instance->XferState = SDMMC_XFER_STATE_ERROR;
            if( SDMMC_NULL_PTR != instance->Config.XferErrorCallback )
            {
                instance->Config.XferErrorCallback( periphId, instance->XferError );
            }
            else
            {
                /* No callback configured, no action required */
            }
            retState = SDMMC_REQUEST_ERROR;
        }
    }
    else
    {
        /* Invalid parameter or card not ready, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Erases the block range [startBlock, endBlock] (CMD32 / CMD33 / CMD38).
 *
 * \param periphId   [in] : Instance identification.
 * \param startBlock [in] : First block of the range.
 * \param endBlock   [in] : Last block of the range (inclusive).
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Set_BlockErase( sdmmc_PeriphId_t periphId,
                                           sdmmc_BlockNo_t startBlock,
                                           sdmmc_BlockNo_t endBlock )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_CARD_READY      == instance->CardState )                          &&
        ( startBlock            <= endBlock )                                     &&
        ( endBlock               < instance->BlockCnt )                              )
    {
        sdmmc_Command_t cmd32 = { .Index = SDMMC_CMD_ERASE_GROUP_START,
                                   .Argument = SdmmcPriv_BlockCmdArgOfBlockNo( instance->CardType, startBlock ),
                                   .Response = SDMMC_RESPONSE_SHORT };
        sdmmc_Command_t cmd33 = { .Index = SDMMC_CMD_ERASE_GROUP_END,
                                   .Argument = SdmmcPriv_BlockCmdArgOfBlockNo( instance->CardType, endBlock ),
                                   .Response = SDMMC_RESPONSE_SHORT };
        sdmmc_Command_t cmd38 = { .Index = SDMMC_CMD_ERASE, .Argument = 0u, .Response = SDMMC_RESPONSE_SHORT };
        sdmmc_RequestState_t cmd32State = SdmmcPriv_SendCommand( periphId, &cmd32, SDMMC_NULL_PTR );
        sdmmc_RequestState_t cmd33State = SDMMC_REQUEST_ERROR;
        sdmmc_RequestState_t cmd38State = SDMMC_REQUEST_ERROR;

        if( SDMMC_REQUEST_OK == cmd32State )
        {
            cmd33State = SdmmcPriv_SendCommand( periphId, &cmd33, SDMMC_NULL_PTR );
        }
        else
        {
            /* cmd32 failed, cmd33State stays SDMMC_REQUEST_ERROR */
        }
        if( SDMMC_REQUEST_OK == cmd33State )
        {
            /* CMD38 (ERASE) answers with a R1b response: the card is busy erasing until D0 is
             * released */
            cmd38State = SdmmcPriv_SendCommandWaitBusy( periphId, &cmd38, SDMMC_NULL_PTR );
        }
        else
        {
            /* cmd33 failed, cmd38State stays SDMMC_REQUEST_ERROR */
        }

        if( SDMMC_REQUEST_OK == cmd38State )
        {
            retState = SDMMC_REQUEST_OK;
        }
        else
        {
            retState = SDMMC_REQUEST_ERROR;
        }
    }
    else
    {
        /* Invalid parameter or card not ready, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Stops a multi-block transfer in progress (CMD12) and brings the card back to the transfer
 *        state.
 *
 * \param periphId [in] : Instance identification.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Set_XferStop( sdmmc_PeriphId_t periphId )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_CARD_READY      == instance->CardState )                              )
    {
        sdmmc_Command_t cmd12 = { .Index = SDMMC_CMD_STOP_TRANSMISSION, .Argument = 0u,
                                   .Response = SDMMC_RESPONSE_SHORT };
        (void)SdmmcPriv_SendCommandWaitBusy( periphId, &cmd12, SDMMC_NULL_PTR );
        Sdmmc_Set_RegVal( periphId, SDMMC_REG_IDMACTRL, SDMMC_IDMA_ENABLE_BIT, 0u );
        instance->XferState = SDMMC_XFER_STATE_IDLE;
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid or uninitialized instance, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads the state of the current (or last) block transfer.
 *
 * \param periphId  [in]  : Instance identification.
 * \param xferState [out] : Pointer receiving the state.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Get_XferState( sdmmc_PeriphId_t periphId, sdmmc_XferState_t * const xferState )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                        &&
        ( SDMMC_NULL_PTR        != xferState )                                       )
    {
        *xferState = instance->XferState;
        retState   = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads the error bit mask of the last failed block transfer.
 *
 * \param periphId  [in]  : Instance identification.
 * \param xferError [out] : Pointer receiving the bit mask.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Get_XferError( sdmmc_PeriphId_t periphId, sdmmc_XferError_t * const xferError )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );


    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                        &&
        ( SDMMC_NULL_PTR        != xferError )                                       )
    {
        *xferError = instance->XferError;
        retState   = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Sets the NVIC priority of the instance interrupt.
 *
 * \param periphId    [in] : Instance identification.
 * \param irqPriority [in] : Requested priority.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Set_IrqPriority( sdmmc_PeriphId_t periphId, sdmmc_IrqPrio_t irqPriority )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );

    nvic_RequestState_t nvicState = NVIC_REQUEST_ERROR;

    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )    )
    {
        nvicState = Nvic_Set_PeriphIrq_Prio( sdmmc_IrqLine[periphId], irqPriority );
    }
    else
    {
        /* Invalid parameter or uninitialized instance, nvicState stays NVIC_REQUEST_ERROR */
    }

    if( NVIC_REQUEST_OK == nvicState )
    {
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter or uninitialized instance, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Reads the NVIC priority of the instance interrupt.
 *
 * \param periphId    [in]  : Instance identification.
 * \param irqPriority [out] : Pointer receiving the priority.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_Get_IrqPriority( sdmmc_PeriphId_t periphId, sdmmc_IrqPrio_t * const irqPriority )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    sdmmc_InstanceData_t  *instance = SDMMC_NULL_PTR;
    sdmmc_RequestState_t    instanceState = SDMMC_REQUEST_ERROR;

    instanceState = SdmmcPriv_InstanceOfPeriph( periphId, &instance );

    nvic_RequestState_t nvicState = NVIC_REQUEST_ERROR;

    if( ( SDMMC_REQUEST_OK  == instanceState ) &&
        ( SDMMC_FUNCTION_ACTIVE == instance->Initialized )                        &&
        ( SDMMC_NULL_PTR        != irqPriority )                                     )
    {
        nvicState = Nvic_Get_PeriphIrq_Prio( sdmmc_IrqLine[periphId], irqPriority );
    }
    else
    {
        /* Invalid parameter or uninitialized instance, nvicState stays NVIC_REQUEST_ERROR */
    }

    if( NVIC_REQUEST_OK == nvicState )
    {
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Invalid parameter or uninitialized instance, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Configures the SDMMC_CK pin decoded from an encoded pin value (alternate function).
 *
 * \param clkPin [in] : Encoded pin value (sdmmc_ClkPin_t item).
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_InitClkGpio( sdmmc_ClkPin_t clkPin )
{
    sdmmc_RequestState_t retState = SDMMC_REQUEST_ERROR;

    if( SDMMC_CK_PIN_UNUSED != clkPin )
    {
        retState = SdmmcPriv_InitAltFuncGpio( (gpio_PortId_t)SDMMC_BIT_MASK_DECODE_PORT( clkPin ),
                                               (gpio_PinId_t)SDMMC_BIT_MASK_DECODE_PIN( clkPin ),
                                               (gpio_AltFunction_t)SDMMC_BIT_MASK_DECODE_AF( clkPin ) );
    }
    else
    {
        /* Unused pin, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Configures the SDMMC_CMD pin decoded from an encoded pin value (alternate function).
 *
 * \param cmdPin [in] : Encoded pin value (sdmmc_CmdPin_t item).
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_InitCmdGpio( sdmmc_CmdPin_t cmdPin )
{
    sdmmc_RequestState_t retState = SDMMC_REQUEST_ERROR;

    if( SDMMC_CMD_PIN_UNUSED != cmdPin )
    {
        retState = SdmmcPriv_InitAltFuncGpio( (gpio_PortId_t)SDMMC_BIT_MASK_DECODE_PORT( cmdPin ),
                                               (gpio_PinId_t)SDMMC_BIT_MASK_DECODE_PIN( cmdPin ),
                                               (gpio_AltFunction_t)SDMMC_BIT_MASK_DECODE_AF( cmdPin ) );
    }
    else
    {
        /* Unused pin, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Configures one data (D0..D7) pin decoded from an encoded pin value (alternate function).
 *
 * \param dataPin [in] : Encoded pin value (sdmmc_DataPin_t item).
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_InitDataGpio( sdmmc_DataPin_t dataPin )
{
    sdmmc_RequestState_t retState = SDMMC_REQUEST_ERROR;

    if( SDMMC_DATA_PIN_UNUSED != dataPin )
    {
        retState = SdmmcPriv_InitAltFuncGpio( (gpio_PortId_t)SDMMC_BIT_MASK_DECODE_PORT( dataPin ),
                                               (gpio_PinId_t)SDMMC_BIT_MASK_DECODE_PIN( dataPin ),
                                               (gpio_AltFunction_t)SDMMC_BIT_MASK_DECODE_AF( dataPin ) );
    }
    else
    {
        /* Unused pin, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Configures one direction (voltage-level translator) pin decoded from an encoded pin value
 *        (alternate function), a board option.
 *
 * \param dirPin [in] : Encoded pin value (sdmmc_DirPin_t item).
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise (including SDMMC_DIR_PIN_UNUSED,
 *         which is not an error of the board, most boards have no voltage-level translator).
 */
sdmmc_RequestState_t Sdmmc_InitDirGpio( sdmmc_DirPin_t dirPin )
{
    sdmmc_RequestState_t retState = SDMMC_REQUEST_ERROR;

    if( SDMMC_DIR_PIN_UNUSED != dirPin )
    {
        retState = SdmmcPriv_InitAltFuncGpio( (gpio_PortId_t)SDMMC_BIT_MASK_DECODE_PORT( dirPin ),
                                               (gpio_PinId_t)SDMMC_BIT_MASK_DECODE_PIN( dirPin ),
                                               (gpio_AltFunction_t)SDMMC_BIT_MASK_DECODE_AF( dirPin ) );
    }
    else
    {
        /* No voltage-level translator on this board, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}


/**
 * \brief Configures the card detect pin as a plain GPIO input with a pull-up (no SDMMC alternate
 *        function exists for it, see the module README).
 *
 * \param detectPort [in] : Port of the pin.
 * \param detectPin  [in] : Pin identification.
 *
 * \return SDMMC_REQUEST_OK on success, SDMMC_REQUEST_ERROR otherwise.
 */
sdmmc_RequestState_t Sdmmc_InitDetectGpio( gpio_PortId_t detectPort, gpio_PinId_t detectPin )
{
    sdmmc_RequestState_t retState  = SDMMC_REQUEST_ERROR;
    gpio_RequestState_t   gpioState = GPIO_REQUEST_ERROR;
    gpio_Config_t          gpioConfig;

    gpioConfig.PortId         = detectPort;
    gpioConfig.PinId          = detectPin;
    gpioConfig.PinMode        = GPIO_PIN_MODE_INPUT;
    gpioConfig.PinPull        = GPIO_PIN_PULL_UP;
    gpioConfig.PinSpeed       = GPIO_PIN_SPEED_LOW;
    gpioConfig.PinOutType     = GPIO_PIN_OUTPUT_PUSHPULL;
    gpioConfig.PinAltFunction = GPIO_ALT_FUNC_0;
    gpioConfig.PinActiveLevel = GPIO_PIN_LEVEL_LOW;
    gpioState                 = Gpio_Init( &gpioConfig );

    if( GPIO_REQUEST_OK == gpioState )
    {
        retState = SDMMC_REQUEST_OK;
    }
    else
    {
        /* Gpio rejected the configuration, no action required */
        retState = SDMMC_REQUEST_ERROR;
    }

    return ( retState );
}

